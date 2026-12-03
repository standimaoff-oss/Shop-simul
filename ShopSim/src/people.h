// ShopSim - люди: модели со скелетом (формат .ssk, готовит tools/make_people.py), анимация по запечённым кадрам
#pragma once
#include "render.h"
#include <string>
#include <vector>

namespace ppl {

enum { CLIP_IDLE = 0, CLIP_WALK = 1, CLIP_TAKE = 2, CLIP_WAVE = 3, CLIP_SIT = 4 };

// один человек в кадре
struct Inst {
    Vector3 pos{0, 0, 0};
    float ang = 0;              // куда смотрит: угол от оси +z к оси +x, рад
    int sex = 0;                // 0 мужчина, 1 женщина
    unsigned look = 1;          // зерно внешности: части тела, цвета одежды, кожи и волос, рост
    int clip = 0, clip2 = 0;    // анимация и та, в которую она переходит
    float t = 0, t2 = 0;        // время в каждой, с
    float blend = 0;            // 0 = только clip, 1 = только clip2
    bool bag = false;           // пакет с покупками в руке
    int basket = 0;             // корзина покупателя в левой руке: 0 нет, 1 пустая, 2 с товаром
    bool old = false;           // пожилой человек: седые волосы, неяркая одежда, у женщин платок
    bool inside = false;        // в помещении (свет от ламп) или на улице (солнце и тень)
    int carry = 0;              // шаг 5.43: 1 - несёт коробку перед собой на согнутых руках (грузчик, работник зала)
    unsigned av = 0, av2 = 0;   // шаг 5.57: внешность, собранная в редакторе (игрок сети); 0 - всё по зерну look. Раскладка битов - см. avPack
    int prop = 0;               // шаг 5.16: 1 гитара, 2 гармонь (уличный музыкант); шаг 5.19: 3 дворник (жилет)
                                // шаг 5.27: форма - 4 синяя (авиакомпания, банк), 5 чёрная (охрана), 6 белая (буфет); шаг 5.59: 7 полиция
};

// skin / depth - шейдеры со скелетом (VS_SKIN, VS_DEPTH_SKIN в main.cpp)
// шаг 5.57: внешность по выбору игрока. kind: 0 одежда (верх), 1 обувь, 2 голова, 3 брюки
struct Avatar { int sex = 0, part[4] = {0, 0, 0, 0}, skin = 0, hair = 0, top = 0, top2 = 1, leg = 0, shoe = 0, height = 3, hat = 0; };
const int AV_SKIN = 6, AV_HAIR = 8, AV_TOP = 16, AV_LEG = 7, AV_SHOE = 6, AV_HEIGHT = 8, AV_HAT = 6;
void avPack(const Avatar& a, unsigned& av, unsigned& av2);
Avatar avUnpack(unsigned av, unsigned av2);
int partCount(int sex, int kind);
const char* partName(int sex, int kind, int i);      // имя набора: "Casual", "Suit", ...
void avColor(int what, int i, float rgb[3]);         // what: 0 кожа, 1 волосы, 2 верх, 3 брюки, 4 обувь
bool init(const std::string& dir, Shader skin, Shader depth, Texture2D white);
bool ready();
// шаг 5.16: одежда по погоде. tempC - температура воздуха, rain - сила дождя 0..1: в холод куртки, шапки и шарфы,
// в дождь у многих зонты, у некоторых дождевики.
void setClimate(float tempC, float rain);
float clipLen(int sex, int clip);
bool clipLoops(int sex, int clip);
float walkSpeed(int sex);       // скорость, при которой ноги в анимации ходьбы не скользят, м/с
// основной проход: рисует тех, у кого inside == insideGroup. Общие параметры шейдера и mode задаёт вызывающий.
void draw(const std::vector<Inst>& v, Vector3 cam, const Frustum& fr, bool insideGroup);
// проход теней (только те, кто на улице)
void drawShadow(const std::vector<Inst>& v, Vector3 focus, float extent);
int drawnLastFrame();

}  // namespace ppl
