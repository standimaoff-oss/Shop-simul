// ShopSim, шаг 5.58: ввод строки. Клавиатура на экране (русская, латинская, цифры) - для телефона и для мыши,
// плюс обычная клавиатура ПК (буквы приходят через GetCharPressed, Backspace стирает, Enter завершает).
#pragma once
#include "raylib.h"
#include "plat.h"
#include "render.h"
#include <cmath>
#include <string>

namespace textin {

inline void popUtf8(std::string& s) { while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty()) s.pop_back(); }
inline void addCp(std::string& s, int c, size_t maxBytes) {
    char b[5] = {0, 0, 0, 0, 0};
    if (c < 0x80) b[0] = (char)c;
    else if (c < 0x800) { b[0] = (char)(0xC0 | (c >> 6)); b[1] = (char)(0x80 | (c & 63)); }
    else if (c < 0x10000) { b[0] = (char)(0xE0 | (c >> 12)); b[1] = (char)(0x80 | ((c >> 6) & 63)); b[2] = (char)(0x80 | (c & 63)); }
    else return;
    const std::string ch(b);
    if (s.size() + ch.size() <= maxBytes) s += ch;
}
// буквы, которые есть в шрифте игры: латиница, кириллица, цифры и немного знаков
inline bool allowed(int c) { return (c >= 32 && c < 127) || (c >= 0x410 && c <= 0x44F) || c == 0x401 || c == 0x451; }

// клавиши ПК: true - нажат Enter (ввод закончен)
inline bool keys(std::string& s, size_t maxBytes) {
    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) if (allowed(c) && !(c == ' ' && (s.empty() || s.back() == ' '))) addCp(s, c, maxBytes);
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) popUtf8(s);
    return IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
}

struct Kb { int lang = 0; bool up = true; };

// клавиатура на экране в прямоугольнике r (высота ~ 6 рядов). dark - тёмная тема (меню), иначе светлая (телефон).
// Возвращает true, когда нажато «Готово».
inline bool panel(Kb& kb, std::string& s, size_t maxBytes, Rectangle r, bool dark) {
    static const char* RU[3] = {"ЙЦУКЕНГШЩЗХ", "ФЫВАПРОЛДЖЭ", "ЯЧСМИТЬБЮЁЪ"}, *RUL[3] = {"йцукенгшщзх", "фывапролджэ", "ячсмитьбюёъ"};
    static const char* EN[3] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"}, *ENL[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    const float rh = r.height / 6.0f, g = std::max(1.0f, rh * 0.06f), fs = rh * 0.46f;
    const Color key = dark ? Color{46, 54, 68, 240} : WHITE, ink = dark ? Color{238, 242, 246, 255} : Color{30, 36, 46, 255};
    float y = r.y;
    auto row = [&](const char* t, int cols) {
        const float cw = r.width / cols; int i = 0;
        for (const char* p = t; *p; i++) {
            const int n = ((unsigned char)*p & 0xE0) == 0xC0 ? 2 : ((unsigned char)*p & 0xF0) == 0xE0 ? 3 : 1;
            const std::string ch(p, (size_t)n); p += n;
            const Rectangle b = {r.x + cw * i + g, y + g, cw - 2 * g, rh - 2 * g};
            DrawRectangleRounded(b, 0.25f, 4, key);
            uiTextC(ch.c_str(), b.x + b.width * 0.5f, b.y + b.height * 0.5f, fs, ink, true);
            if (plat::pressedIn(b) && s.size() + ch.size() <= maxBytes) s += ch;
        }
        y += rh;
    };
    row("1234567890", 10);
    for (int i = 0; i < 3; i++) row(kb.lang == 0 ? (kb.up ? RU[i] : RUL[i]) : (kb.up ? EN[i] : ENL[i]), kb.lang == 0 ? 11 : 10);
    auto btn = [&](int i, int n, const char* t, Color c) {
        const float bw = r.width / n; const Rectangle b = {r.x + bw * i + g, y + g, bw - 2 * g, rh - 2 * g};
        DrawRectangleRounded(b, 0.25f, 4, c);
        uiTextC(t, b.x + b.width * 0.5f, b.y + b.height * 0.5f, fs * 0.86f, WHITE, true);
        return plat::pressedIn(b);
    };
    if (btn(0, 4, kb.lang == 0 ? "ABC" : "АБВ", {70, 110, 170, 255})) kb.lang ^= 1;
    if (btn(1, 4, kb.up ? "а" : "А", {70, 110, 170, 255})) kb.up = !kb.up;
    if (btn(2, 4, "пробел", {120, 126, 140, 255})) { if (!s.empty() && s.back() != ' ' && s.size() < maxBytes) s += ' '; }
    if (btn(3, 4, "стереть", {170, 80, 70, 255})) popUtf8(s);
    y += rh;
    return btn(0, 1, "Готово", {40, 150, 108, 255});
}

// название клавиши для настроек («Кнопка голосового чата: V»)
inline const char* keyName(int k) {
    static char buf[16];
    if ((k >= KEY_A && k <= KEY_Z) || (k >= KEY_ZERO && k <= KEY_NINE)) { buf[0] = (char)k; buf[1] = 0; return buf; }
    if (k >= KEY_F1 && k <= KEY_F12) { snprintf(buf, sizeof buf, "F%d", k - KEY_F1 + 1); return buf; }
    switch (k) {
    case KEY_SPACE: return "Пробел"; case KEY_TAB: return "Tab"; case KEY_CAPS_LOCK: return "Caps Lock";
    case KEY_LEFT_SHIFT: return "левый Shift"; case KEY_RIGHT_SHIFT: return "правый Shift";
    case KEY_LEFT_CONTROL: return "левый Ctrl"; case KEY_RIGHT_CONTROL: return "правый Ctrl";
    case KEY_LEFT_ALT: return "левый Alt"; case KEY_RIGHT_ALT: return "правый Alt";
    case KEY_GRAVE: return "` (Ё)"; case KEY_BACKSLASH: return "\\"; case KEY_COMMA: return ","; case KEY_PERIOD: return ".";
    case KEY_SLASH: return "/"; case KEY_SEMICOLON: return ";"; case KEY_APOSTROPHE: return "'"; case KEY_MINUS: return "-"; case KEY_EQUAL: return "=";
    case KEY_LEFT_BRACKET: return "["; case KEY_RIGHT_BRACKET: return "]"; case KEY_INSERT: return "Insert"; case KEY_DELETE: return "Delete";
    case KEY_HOME: return "Home"; case KEY_END: return "End"; case KEY_PAGE_UP: return "Page Up"; case KEY_PAGE_DOWN: return "Page Down";
    default: break;
    }
    snprintf(buf, sizeof buf, "клавиша %d", k); return buf;
}

}  // namespace textin
