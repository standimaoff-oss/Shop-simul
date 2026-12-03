// ShopSim - шаг 5.36: вид от первого лица в транспорте. Салон (панель, руль, стойки, двери, сиденья, верхняя палуба
// автобуса) строится один раз под размеры машины и рисуется поверх уже готового кадра - поэтому капли дождя, которые
// накладываются на кадр до него, видны только в проёмах стёкол.
#pragma once
#include "raylib.h"

namespace cabin {

enum Kind { CAR = 0, DECK = 1, OPEN = 2, JET = 3 };     // JET - шаг 5.37: салон авиалайнера, место у окна слева

struct State {
    int kind = CAR;
    float pitch = 0;                          // JET: тангаж, рад (нос вверх - плюс)
    float x = 0, y = 0, z = 0, ang = 0;       // точка машины на земле и курс (как у модели: MatrixRotateY(ang))
    float hw = 0.9f, hl = 2.2f, h = 1.45f;    // полуширина, полудлина, высота крыши
    float z0k = 0.03f;                        // где сидит водитель: доля полудлины вперёд от центра
    float rear = 1.75f;                       // сколько салона за спиной водителя, м
    float steer = 0, speed = 0, vmax = 30;    // руль -1..1, скорость м/с
    float side = 1.0f;                        // шаг 5.56: CAR - 1 место водителя (слева), -1 место пассажира справа
    float wiper = 0;                          // дворники 0..1
    float ex = 0, ey = 0, ez = 0;             // OPEN: место глаз в осях машины (x - влево)
    float wheelY = 0, wheelZ = 0, wheelR = 0.17f;     // OPEN: где руль (0 - руля не рисовать)
    Color body{196, 200, 206, 255};
    Color seat{44, 62, 118, 255};
};

Vector3 eyeLocal(const State& s);             // глаза в осях машины (x - влево, z - вперёд)
Vector3 eye(const State& s);                  // глаза в мире
// light: 1 днём, 0 ночью; sceneProj - проекция кадра (из неё берутся угол и пропорции)
void draw(const State& s, Matrix view, Matrix sceneProj, float light, float timeSec);

}
