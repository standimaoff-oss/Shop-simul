// ShopSim - общее между модулями: динамические меши, параметры вида, текст интерфейса
#pragma once
#include "raylib.h"
#include "raymath.h"
#include "geo.h"
#include <vector>

// флаги материалов (идут в шейдер как mode)
enum { F_ALPHA = 1, F_UNLIT = 2, F_MACRO = 4, F_FOLIAGE = 8, F_WINDOWS = 16, F_TWOSIDED = 32, F_NOSHADOW = 64, F_SIGN = 128,
       F_ADD = 256, F_CLAMP = 512, F_INTERIOR = 1024, F_BLEND = 2048, F_FALL = 16384 };

struct ViewParams {
    Matrix view, proj;
    Vector3 camPos;
    bool fog = true;
    bool shadows = true;
    Vector3 shadowFocus{0, 0, 0};   // центр области теней
    float shadowExtent = 170;       // половина стороны области теней, м
};

struct Frustum { Vector4 p[6]; };

// меш, который можно пересоздавать на ходу (интерьер помещения, вывески игрока)
// layer: 0 обычный, 1 потолок (скрывается в редакторе), 2 прозрачное стекло
struct DynChunk { int layer, mat; Mesh mesh; };
void rUpload(MeshBuilder& mb, std::vector<DynChunk>& out);
void rFree(std::vector<DynChunk>& v);

// текст (шрифт с кириллицей)
void uiText(const char* s, float x, float y, float size, Color c, bool bold = false, bool shadow = true);
void uiTextC(const char* s, float x, float y, float size, Color c, bool bold = false);
Vector2 uiMeasure(const char* s, float size, bool bold = false);
// "1 250 000"
const char* fmtMoney(long long v);
