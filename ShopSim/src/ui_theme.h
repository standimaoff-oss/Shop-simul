// ShopSim - шаг 5.40: единый стиль интерфейса. Все кнопки, окна, карточки и плашки игры рисуются отсюда:
// один радиус углов, тонкая светлая кромка, мягкая тень под кнопкой, общая палитра.
#pragma once
#include <algorithm>
#include <cmath>
#include "raylib.h"
#include "render.h"
#include "plat.h"

namespace ui {
const Color C_BG = {21, 26, 37, 255}, C_BG2 = {27, 33, 46, 255}, C_CARD = {37, 45, 61, 255}, C_CARD_ON = {32, 66, 58, 255};
const Color C_DIM = {164, 176, 194, 255}, C_GOOD = {130, 232, 150, 255}, C_WARN = {255, 202, 122, 255}, C_BAD = {255, 132, 120, 255};
const Color C_BLUE = {42, 112, 200, 255}, C_GREEN = {40, 146, 88, 255}, C_NEUTRAL = {60, 70, 90, 255}, C_DARK = {26, 34, 50, 235}, C_RED = {178, 62, 56, 255};

inline float rad(Rectangle r, float px) { const float m = std::min(r.width, r.height); return m <= 0 ? 0.0f : std::clamp(2.0f * px / m, 0.0f, 1.0f); }
inline Color lighten(Color c, int d) {
    return {(unsigned char)std::clamp(c.r + d, 0, 255), (unsigned char)std::clamp(c.g + d, 0, 255), (unsigned char)std::clamp(c.b + d, 0, 255), c.a};
}
inline float corner(Rectangle r) { return std::clamp(std::min(r.width, r.height) * 0.26f, 3.0f, 9.0f); }

// лицо кнопки: тень, заливка, светлая кромка сверху, тонкий контур
inline void face(Rectangle r, Color base, bool hot = false, bool enabled = true) {
    if (r.width <= 1 || r.height <= 1) return;
    const float px = corner(r), ro = rad(r, px);
    Color c = enabled ? base : Color{46, 52, 64, (unsigned char)std::max<int>(base.a, 200)};
    if (hot && enabled) c = lighten(c, 24);
    if (enabled && c.a >= 200 && r.height >= 22) DrawRectangleRounded({r.x, r.y + 2.5f, r.width, r.height}, ro, 6, {0, 0, 0, 80});
    DrawRectangleRounded(r, ro, 6, c);
    if (enabled && r.height >= 18) {
        DrawRectangleRec({r.x + px, r.y + 1.0f, r.width - 2 * px, 1.0f}, {255, 255, 255, (unsigned char)(hot ? 90 : 52)});
        DrawRectangleRec({r.x + px, r.y + r.height - 2.0f, r.width - 2 * px, 1.0f}, {0, 0, 0, 46});
    }
    DrawRectangleRoundedLinesEx({r.x + 0.5f, r.y + 0.5f, r.width - 1, r.height - 1}, ro, 6, 1.0f, {255, 255, 255, (unsigned char)(!enabled ? 16 : hot ? 120 : 40)});
}
inline bool btn(Rectangle r, const char* label, Color base, float fs = 15, bool enabled = true) {
    const bool hot = enabled && !plat::touch && CheckCollisionPointRec(GetMousePosition(), r);
    face(r, base, hot, enabled);
    uiTextC(label, r.x + r.width / 2, r.y + r.height / 2, fs, enabled ? WHITE : Color{140, 148, 162, 255}, true);
    if (!enabled) return false;
    if (plat::touch) return plat::pressedIn({r.x - 3, r.y - 5, r.width + 6, r.height + 10});
    return plat::pressedIn(r);
}
// карточка-строка в списках
inline void card(Rectangle r, Color c) {
    if (r.width <= 1 || r.height <= 1) return;
    const float ro = rad(r, std::clamp(std::min(r.width, r.height) * 0.2f, 3.0f, 10.0f));
    DrawRectangleRounded(r, ro, 6, c);
    DrawRectangleRoundedLinesEx({r.x + 0.5f, r.y + 0.5f, r.width - 1, r.height - 1}, ro, 6, 1.0f, {255, 255, 255, (unsigned char)(c.a >= 200 ? 26 : 34)});
}
// полупрозрачная плашка поверх игры (подсказки, счётчики)
inline void pill(Rectangle r, Color c) {
    if (r.width <= 1 || r.height <= 1) return;
    const float ro = rad(r, std::min(r.height * 0.5f, 12.0f));
    DrawRectangleRounded(r, ro, 8, {8, 12, 20, (unsigned char)std::clamp(c.a + 30, 0, 255)});
    DrawRectangleRoundedLinesEx({r.x + 0.5f, r.y + 0.5f, r.width - 1, r.height - 1}, ro, 8, 1.0f, {255, 255, 255, 44});
}
// окно программы: тень, корпус, цветная шапка с заголовком
inline void windowK(Rectangle r, const char* title, const char* right, Color accent, float k, float rightPad) {
    const float th = 42 * k;
    for (int i = 3; i >= 1; i--) {
        Rectangle s = {r.x - 5.0f * i * k, r.y - 5.0f * i * k + 8 * k, r.width + 10.0f * i * k, r.height + 10.0f * i * k};
        DrawRectangleRounded(s, rad(s, (12 + 5 * i) * k), 8, {0, 0, 0, 26});
    }
    DrawRectangleRounded(r, rad(r, 12 * k), 8, C_BG);
    Rectangle t = {r.x, r.y, r.width, th};
    DrawRectangleRounded(t, rad(t, 12 * k), 8, accent);
    DrawRectangleRec({r.x, r.y + th * 0.5f, r.width, th * 0.5f}, accent);
    DrawRectangleGradientV((int)r.x, (int)r.y + (int)(th * 0.35f), (int)r.width, (int)(th * 0.65f) + 1, {0, 0, 0, 0}, {0, 0, 0, 70});
    DrawRectangleRec({r.x + 12 * k, r.y + 1, r.width - 24 * k, 1}, {255, 255, 255, 70});
    DrawRectangleRec({r.x, r.y + th, r.width, 1}, {255, 255, 255, 34});
    DrawRectangleRoundedLinesEx({r.x + 0.5f, r.y + 0.5f, r.width - 1, r.height - 1}, rad(r, 12 * k), 8, 1.5f, {255, 255, 255, 46});
    if (title) uiText(title, r.x + 16 * k, r.y + th / 2 - 11 * k, 20 * k, WHITE, true);
    if (right) uiText(right, r.x + r.width - rightPad - uiMeasure(right, 14 * k).x, r.y + th / 2 - 8 * k, 14 * k, {226, 236, 246, 255});
}
inline void window(Rectangle r, const char* title, const char* right, Color accent) { windowK(r, title, right, accent, 1.0f, 136.0f); }
inline void progress(Rectangle r, float k, Color c) {
    DrawRectangleRounded(r, 1.0f, 6, {12, 16, 24, 255});
    k = std::clamp(k, 0.0f, 1.0f);
    if (k > 0.01f) DrawRectangleRounded({r.x + 2, r.y + 2, std::max(r.height - 4, (r.width - 4) * k), r.height - 4}, 1.0f, 6, c);
    DrawRectangleRoundedLinesEx({r.x + 0.5f, r.y + 0.5f, r.width - 1, r.height - 1}, 1.0f, 6, 1.0f, {255, 255, 255, 36});
}
// боковая панель редактора: тёмный градиент и светлая кромка
inline void sidePanel(float w, float h) {
    DrawRectangleGradientV(0, 0, (int)w, (int)h, {20, 26, 38, 242}, {12, 16, 24, 242});
    DrawRectangleGradientH((int)w, 0, 10, (int)h, {0, 0, 0, 70}, {0, 0, 0, 0});
    DrawRectangle((int)w - 1, 0, 1, (int)h, {255, 255, 255, 40});
}
}
