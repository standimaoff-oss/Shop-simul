// ShopSim - общее для shop.cpp и shop_items.cpp
#pragma once
#include "shop.h"
#include <algorithm>
#include <cmath>

static const float FY = 0.03f;                 // уровень чистого пола над землёй
static const Vector3 UPV = {0, 1, 0};
static const float PANEL_W = 300;              // ширина левой панели редактора
static const float TAB_Y = 116;                // вкладки "Стены / Предметы"
static inline Color rgb(int r, int g, int b, int a = 255) { return {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

// шаг 5.3: чего не хватает товару, которому нужно особое оборудование
static inline const char* needWhy(int need) {
    return need == 1 ? "Нужна холодильная горка или мясная витрина" : need == 2 ? "Нужен морозильный ларь" : need == 3 ? "Нужна витрина с замком"
         : need == 4 ? "Свежую выпечку кладут на хлебную витрину" : need == 6 ? "Горячую выпечку кладут в тепловую витрину" : "Одежду на плечиках вешают на вешало";
}

static inline float segDist(P2 p, P2 a, P2 b, float* tOut = nullptr) {
    float dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    float t = l2 > 1e-9f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
    t = std::clamp(t, 0.0f, 1.0f);
    if (tOut) *tOut = t;
    return std::hypot(a.x + dx * t - p.x, a.y + dy * t - p.y);
}

#include "ui_theme.h"
static inline void quadLines(Vector2 a, Vector2 b, Vector2 c, Vector2 d, float th, Color col) {
    DrawLineEx(a, b, th, col); DrawLineEx(b, c, th, col); DrawLineEx(c, d, th, col); DrawLineEx(d, a, th, col);
}

// шаг 5.5: отделка помещений
struct PaintInfo { const char* name; unsigned char r, g, b; };
struct FloorInfo { const char* name; int mat; float scale; int price; };      // цена за м2
struct BaseInfo { const char* name; unsigned char r, g, b; int price; };       // цена за метр стены
extern const PaintInfo PAINTS[12];
extern const FloorInfo FLOORS[8];
extern const BaseInfo BASES[4];
static const int PAINT_PRICE = 160;            // руб. за м2 стены
struct StaffInfo { const char* name; const char* what; int wage; int lvl; };
extern const StaffInfo STAFF[9];
