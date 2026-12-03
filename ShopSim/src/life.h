// ShopSim - шаг 5.16: уличная жизнь - музыканты (поздняя весна и лето) и собаки на поводках
#pragma once
#include "people.h"
#include "render.h"
#include <string>
#include <vector>
struct City;
class Shop;
namespace life {
struct In {
    Vector3 player{0, 0, 0};
    float dt = 0, hour = 12, time = 0;
    float yaw = 0;              // куда смотрит игрок (для стороны, с которой слышна музыка)
    float yearDay = 194;        // день года 0..360
    int day = 0;                // номер игрового дня
    float rain = 0, snow = 0;
    float ground = 0, leaf = 0; // шаг 5.19: снежный покров 0..1 и осень (листопад) 0..1 - работа дворников
    bool walk = false, act = false, touch = false;
    int SW = 0, SH = 0;
};
void init(const City* city, const std::string& assets = "assets/");
// peds - прохожие этого кадра (улица); к списку добавляются музыканты
void update(Shop& shop, const In& in, std::vector<ppl::Inst>& people);
void collect(std::vector<const std::vector<DynChunk>*>& dyn);      // собаки, поводки, чехлы и шляпы с мелочью
Rectangle actBtn();                                                // кнопка «дать денег» (пусто, если музыканта рядом нет)
void drawUI(const In& in);
void debug(int kind, Vector3 player, float yaw);                   // --life n: 1 музыкант перед игроком, 2 собака с хозяином
std::string info();
}
