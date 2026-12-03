// ShopSim, шаг 5.13: объёмный снег. Карта снега на весь район: в одном канале - сколько снега ложится в этом месте
// (целина, тротуар, проезжая часть, отвал у обочины, намёт у стены), в другом - что с ним сделали (расчистили лопатой
// или отвалом, насыпали кучу). По этой карте шейдер поднимает сетку снега вокруг игрока и освещает её.
#pragma once
#include "raylib.h"
#include "city.h"
#include <functional>
#include <string>
#include <vector>

namespace snow {

const float DEPTH = 0.42f;      // глубина снега в целине при полном покрове (значение карты 1.0), м
const float PILE = 1.0f;        // высота самой большой кучи, м

// cell - размер клетки карты в метрах (0.5 на ПК, 1.0 на телефоне)
void init(const City& city, float cell);
// шаг 5.34: кварталы вдали от Самары (Берлин, Пекин) получают свои карты снега
// cls: 0 магистраль, 1 улица, 2 проезд (проезжая часть: тонкий слой, колеи, валы), 3 тротуар или дорожка (утоптано), 4 грунтовая
struct ZRoad { std::vector<V2> pts; float w = 3; int cls = 1, lanes = 2; bool oneway = false, bridge = false; };
typedef std::vector<std::vector<V2>> ZPoly;       // контур и дыры, мировые координаты
struct Zone {
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0, cell = 1.0f;
    std::vector<ZRoad> roads;
    std::vector<ZPoly> blds, flat, bare;          // дома; площади и стоянки (утоптано); вода (снега нет)
    std::function<bool(float, float)> water;      // ещё вода: проверка точки
    std::vector<Vector3> doors;                   // расчищено у входа: x, радиус, z
    std::function<float(float, float)> height;    // шаг 5.54: высота земли (горы): сетка снега ложится по склону
};
void addZone(const Zone& z);
void select(float x, float z);  // какую карту показывать: ту, где камера
bool covered(float x, float z); // есть ли здесь карта снега
bool ready();
Texture2D tex();
Texture2D hgtTex();             // шаг 5.54: высота земли под снегом (id = 0 - земля плоская, y = 0)
void rect(float out[4]);        // x0, z0, 1 / ширина, 1 / глубина (в мире)
float cell();

// игровые минуты с прошлого кадра, снегопад 0..1, покров 0..1: расчищенное понемногу заметает
// (в снегопад - за несколько часов, без него - примерно за игровые сутки: ветер и колёса)
void update(float gameMin, float snowfall, float cover);
void flush();                   // отправить изменения в видеопамять (раз в кадр)

// отвал снегоуборщика: полоса от left влево до right вправо от точки p (f - куда едет), back..fwd вдоль хода; bank - насыпать вал справа
void plowStrip(float px, float pz, float fx, float fz, float back, float fwd, float left, float right, bool bank);
// дорога, расчищенная без машины (далеко от игрока): отрезок a-b шириной w, с валами по обеим сторонам
void plowLine(V2 a, V2 b, float w, bool bank);
// лопата: убрать снег в круге r, насыпать кучу в точке (tx, tz). Возвращает объём убранного, м3
float dig(float x, float z, float r, float tx, float tz, float cover, bool record = true);      // record = false: работа дворника, в сохранение не пишется
float scoop(float x, float z, float r, float cover);                 // шаг 5.36: зачерпнуть снег (возвращает объём)
void toss(float x, float z, float r, float tx, float tz, float vol);  // шаг 5.36: бросить зачерпнутое в точку (tx, tz)
float depthAt(float x, float z, float cover);       // глубина снега в точке, м
// шаг 5.54: колёса и днище машины приминают снег: в полосе (середина x, z; yaw - куда едет; половина ширины; длина)
// снег выше maxH оседает до maxH - сугроб, вал от отвала или куча разминаются, а не пропускают машину сквозь себя
bool press(float x, float z, float yaw, float halfW, float len, float maxH, float cover);
void resetDyn();                // новая игра: ничего не расчищено

std::string save();             // работа лопатой (список) для файла сохранения
void load(const std::string& text);

}  // namespace snow
