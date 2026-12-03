// ShopSim, шаг 5.54: частные дома на продажу. На каждой карте (Самара, Берлин, Пекин, Швейцария) по два дома, которые
// можно купить - у двери или в приложении «Недвижимость» на телефоне. В своём доме можно спать (с 20:00 до 7:00).
// Виллы на островах живут отдельно (island.cpp). Дома выбираются из зданий, которые уже стоят на карте.
#pragma once
#include "raylib.h"
#include "city.h"
#include <string>

struct Shop;

namespace homes {

struct Home {
    int zone = 0;                    // 0 Самара, 1 Берлин, 2 Пекин, 3 Швейцария
    float x = 0, z = 0, y = 0;       // точка у двери (мир) и высота земли
    float nx = 0, nz = 1;            // наружу от стены
    float cx = 0, cz = 0;            // середина дома
    float area = 0; int levels = 1;
    long long price = 0;
    std::string title, addr, sub;
    // шаг 5.55: дом изнутри. Прямоугольник комнат вписан в контур дома: (ix, iz) - середина его передней стороны
    // (на линии стены с дверью), iw - ширина вдоль стены, id - глубина. tier: 0 простой, 1 хороший, 2 богатый.
    float ix = 0, iz = 0, iw = 9, id = 6; int tier = 0;
    float ba0 = -5, ba1 = 5, bn0 = -8, bn1 = 0;      // шаг 5.57: габариты всего контура дома в осях «вдоль стены с дверью / наружу» от середины этой стены
    float fy = -1e9f;                // верх цоколя (шале на склоне): пол комнат не ниже него
};

void init(const City& city, bool (*busy)(float x, float z));      // выбрать дома (после загрузки всех карт); busy - место занято другой дверью (подъезд)
int count();
const Home& get(int i);
bool owned(int i);
bool buy(Shop& shop, int i);
void grant(int i);                   // шаг 5.55: дом куплен изнутри (деньги уже списаны)
void update(Shop& shop, Vector3 player, bool walk, bool act);
const std::string& prompt();
std::string save();
void load(const std::string& text);
void reset();                        // новая игра
// шаг 5.60: двор дома (homes_yard.inc). Варианты k: 0-2 забор трёх видов, 3 цветы, 4 стол, 5 мангал, 6 место для машины
int yardOptions();
bool garagePoint(int home, float& dx, float& dz, float& ix, float& iz);     // шаг 5.62: для снимков (--homeyard +256 / +512)
const char* yardName(int k);
const char* yardSub(int k);
int yardPrice(int k);
bool yardHas(int home, int k);
bool yardCan(int home, int k);                       // перед домом есть место (у двух домов из восьми его может не быть)
std::string yardBuy(Shop& shop, int home, int k);    // текст для подсказки
bool yardBlocked(float x, float z, float r);         // забор, стол, мангал, столбы навеса
void yardSet(int home, unsigned bits);              // для снимков: дом куплен, двор обустроен (биты: 1-3 забор, 4 цветы, 8 стол, 16 мангал, 32 машина)
void submit(Vector3 cam);                            // нарисовать дворы купленных домов
bool yardTest(Shop& shop);                           // YARDTEST
bool selfTest(Shop& shop);           // HOMETEST: на каждой карте не меньше двух домов, к двери можно подойти, покупка и сон работают

}  // namespace homes
