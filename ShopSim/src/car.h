// ShopSim - шаг 5.16: машина игрока. Покупается в телефоне (приложение «Авто»), стоит там, где её продали;
// сесть за руль - E рядом с машиной, W/S газ и задний ход, A/D руль, пробел - тормоз.
#pragma once
#include <string>
#include "raylib.h"
#include "traffic.h"
#include "cabin.h"

struct City;
struct Shop;

namespace own {

struct In {
    float dt = 0, moveF = 0, moveR = 0;
    bool walk = false, act = false, brake = false, touch = false, dark = false;
    int SW = 0, SH = 0;
};
struct Car { std::string model, title; int type = -1, parked = -1; float x = 0, z = 0, ang = 0; long long price = 0; };

void init(const City* city, Shop* shop, bool newGame);
int count();
const Car& car(int i);
bool driving();
int current();                                           // шаг 5.56: номер машины, в которой едет игрок (-1 - пешком)
float speedMs();
bool owns(int parked);
const char* title(const std::string& model);            // название для объявления
long long price(const traffic::SaleCar& c);             // цена с учётом «пробега»
int year(const traffic::SaleCar& c);
int mileage(const traffic::SaleCar& c);
bool buy(const traffic::SaleCar& c);                     // деньги списываются внутри
bool sell(int i);
// за рулём: двигает машину, ставит камеру (player, yaw). Возвращает true, если действие (E) потрачено на машину
bool update(const In& in, Vector3& player, float& yaw);
void submit(bool dark);
void drawUI(const In& in);
void drawMini(float x0, float y0, float size, float R, Vector3 center);
Rectangle actBtn();
float speedKmh();
bool carPos(float& x, float& z);                         // где машина, в которой едет игрок
std::string info();
void setFirstPerson(bool on);                            // шаг 5.36: вид из салона (руль, панель) или камера сзади
bool cabinState(cabin::State& out);                      // салон машины, в которой сидит игрок (false - не за рулём или вид сзади)
bool debugGive(Vector3 near);                            // автотест: ближайшая машина со стоянки становится машиной игрока
bool debugDrive(int i, Vector3& player, float& yaw);     // автотест и снимки: сесть в машину i

}
