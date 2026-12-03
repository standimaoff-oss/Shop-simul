// ShopSim, шаг 5.58: раскладка картинки assets/textures/signs58.jpg (материал M_SIGN58), её рисует tools/make_sea.py: signs()
#pragma once
namespace s58 {
struct UV { float u0, v0, u1, v1; };
static const UV RENT = {0.0f, 0.0f, 1.0f, 0.15625f};                    // «ПРОКАТ · ЛОДКИ · ЯХТЫ · ПОДЛОДКИ»
static const UV PRICES = {0.0f, 0.15625f, 0.5f, 0.3125f};               // цены морского проката
static const UV HELI = {0.5f, 0.15625f, 1.0f, 0.3125f};                 // «HELI · ALPIN»
static const UV PAD = {0.0f, 0.3125f, 0.5f, 0.8125f};                   // вертолётная площадка
static const UV TOURS = {0.5f, 0.3125f, 1.0f, 0.5625f};                 // доска с турами
static const UV TRAIL[4] = {{0.5f, 0.5625f, 1.0f, 0.625f}, {0.5f, 0.625f, 1.0f, 0.6875f}, {0.5f, 0.6875f, 1.0f, 0.75f}, {0.5f, 0.75f, 1.0f, 0.8125f}};
static const UV PEAK_HIKE = {0.0f, 0.8125f, 0.375f, 1.0f};              // «ROTHORN 2 350 m»
static const UV PEAK_SKI = {0.375f, 0.8125f, 0.75f, 1.0f};              // «WEISSHORN Piste 1»
static const UV SOCK = {0.75f, 0.8125f, 1.0f, 1.0f};                    // полосы ветроуказателя
}
