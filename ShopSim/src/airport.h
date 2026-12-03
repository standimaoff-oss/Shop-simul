// ShopSim, шаг 5.27: аэропорт. Общие размеры (их используют и сетка здания - airport.inc, и проходимость - airport.cpp,
// и люди в зале) плюс «жизнь» аэропорта: рейсовый самолёт, работники, пассажиры.
//
// Оси участка: d - от края улицы вглубь (к лётному полю), a - вдоль улицы (вправо, если смотреть с улицы на вокзал).
//   d  0..10   тротуар и привокзальная площадь     d 10..36  аэровокзал: общий зал 10,4..26,6, перегородка, зал ожидания 27..35,6
//   d 36..118  перрон со стоянками                 a 110..   рулёжная дорожка и взлётная полоса (ось d = 94)
#pragma once
#include "city.h"
#include "people.h"
#include <string>
#include <vector>

class Shop;

namespace air {

// ---- здание
const float HW = 40.0f;                 // половина длины вокзала
const float DF = 10.0f, DB = 36.0f;     // фасад и задняя (перронная) стена
const float WT = 0.4f;                  // толщина наружных стен
const float DP = 26.8f;                 // ось перегородки между общим залом и залом ожидания (толщина 0,4)
const float WALL_H = 7.4f, CEIL = 6.6f, FLOOR = 0.06f;
const float IN_A = HW - WT, IN_D0 = DF + WT, IN_D1 = DB - WT, P0 = DP - 0.2f, P1 = DP + 0.2f;
const float DOOR_A = 16.0f, DOOR_HW = 1.5f;        // входы: a = -16 и a = +16
const float SEC_A0 = 0.0f, SEC_A1 = 1.4f;          // проход через рамку досмотра
const float ARR_A0 = -9.0f, ARR_A1 = -7.0f;        // дверь «выход в город» из зала ожидания
// ---- лётное поле
const float AP_A = 110.0f;              // перрон: a от -110 до 110
const float AP_D = 118.0f;              // дальний край поля
const float FENCE_A = 116.0f, FENCE_D = 34.0f, COR_D0 = 54.0f, BACK_D = 124.0f;    // ограждение
const float RW_D = 94.0f;               // ось рулёжки и полосы
const float RW_A0 = 360.0f, RW_A1 = 1560.0f, RW_HW = 22.5f, TW_HW = 10.0f;
const float GATE_A[3] = {-30.0f, 0.0f, 30.0f};     // выходы на посадку и стоянки напротив них
const float NOSE_D = 45.5f;             // где стоит нос самолёта
// ---- общий зал
const int   NDESK = 5;
const float DESK_A[NDESK] = {-27.0f, -23.5f, -20.0f, -16.5f, -13.0f};
const bool  DESK_OPEN[NDESK] = {true, false, true, false, false};      // стойки 2-5 - международные рейсы игрока (острова, Швейцария, Берлин, Чунцин)
const float DESK_D = 22.4f;             // передняя кромка стоек регистрации
const float AISLE = 17.5f;              // главный проход общего зала
const float SEC_A = 0.7f;               // ось рамки досмотра
// ---- зал ожидания
const float COR = 28.0f, MID = 31.05f, GLA = 33.9f;           // проходы: у перегородки, между рядами кресел, у стекла
const float VA[5] = {-27.0f, -16.5f, -3.0f, 16.5f, 27.0f};    // поперечные проходы
const float ROW_D[4] = {29.35f, 30.05f, 32.05f, 32.75f};
const float ROW_FACE[4] = {-1, 1, -1, 1};                     // куда смотрят сидящие: -1 к улице, +1 к перрону
const float CLUSTER_A[4] = {-22.0f, -11.0f, 11.0f, 22.0f};    // середины блоков кресел (12 мест в ряд, 7,2 м)
const int   ROW_N = 12;
const float SEAT_W = 0.6f;

struct Box { float a0, d0, a1, d1; };
const std::vector<Box>& solids();       // мебель и стойки в залах: сквозь них не пройти
bool hallWalk(float a, float d);        // точка зала, по которой можно ходить (в местных осях)

// ---- жизнь
struct In {
    Vector3 player{0, 0, 0};
    float dt = 0, hour = 12, time = 0;
    bool walk = false;                  // игрок идёт пешком по улице или по вокзалу
    bool act = false;                   // нажата «E» или кнопка на экране
};
void update(const City& city, Shop& shop, const In& in);
void collect(const City& city, std::vector<ppl::Inst>& out, Vector3 cam);
void submit(const City& city, Vector3 cam);                // самолёты и багаж (после mdl::dynBegin)
float jetSound(const City& city, Vector3 listener, float& pitch);     // громкость гула 0..1
const std::string& prompt();                               // подпись кнопки действия («E — ...»), пусто - действия нет
std::string info();
void debugPhase(float t);                                  // отладка: время цикла рейса, с
bool selfTest(const City& city);                           // автотест (--airtest)

}  // namespace air
