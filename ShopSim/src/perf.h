// ShopSim - шаг 5.20: уровни нагрузки. Одна таблица на всю игру: сколько и как далеко рисовать.
// Значения ставит main.cpp (applyGfx) из настройки «Качество» и из того, телефон это или ПК.
#pragma once

namespace perf {

struct Tier {
    float detailFar = 420.0f;      // мелкие детали мира (балконы, столбы, заборчики): дальше не рисуются
    float detailShadow = 170.0f;   // и не отбрасывают тень
    float peopleFar = 240.0f;      // люди
    float peopleShadow = 90.0f;    // тени людей
    float lotFar = 260.0f;         // интерьеры магазинов, видные с улицы
    float itemFar = 300.0f;        // предметы и машины (крупные)
    float itemSmallFar = 110.0f;   // мелкие предметы
    float modelShadowK = 1.0f;     // множитель дальности теней моделей
    float shadowExtent = 150.0f;   // половина стороны карты теней при прогулке, м
    int shaderQ = 2;               // 0 - дешёвый шейдер (1 выборка тени, без мелкого шума), 1 - средний, 2 - полный
    float buildingFar = 520.0f;    // шаг 5.20: дома-модели: дальше - упрощённая коробка
    float viewFar = 1e9f;          // дальность обзора при прогулке: дальше мир растворяется в дымке и не рисуется
};
inline Tier T;
inline float viewFarNow = 1e9f;    // дальность обзора в этом кадре (с дрона и на плане - без ограничения)

// level: 0 низкое, 1 среднее, 2 высокое; mobile - телефон (там всё ещё скромнее)
inline void set(int level, bool mobile) {
    Tier t;
    if (level <= 0) {
        t.detailFar = mobile ? 85.0f : 130.0f; t.detailShadow = 0.0f; t.peopleFar = mobile ? 60.0f : 90.0f; t.peopleShadow = 0.0f;
        t.lotFar = mobile ? 45.0f : 70.0f; t.itemFar = mobile ? 110.0f : 150.0f; t.itemSmallFar = mobile ? 30.0f : 45.0f;
        t.modelShadowK = 0.4f; t.shadowExtent = 70.0f; t.shaderQ = 0; t.buildingFar = mobile ? 160.0f : 220.0f; t.viewFar = mobile ? 430.0f : 750.0f;
    } else if (level == 1) {
        t.detailFar = mobile ? 150.0f : 240.0f; t.detailShadow = mobile ? 45.0f : 90.0f; t.peopleFar = mobile ? 100.0f : 150.0f; t.peopleShadow = mobile ? 30.0f : 55.0f;
        t.lotFar = mobile ? 80.0f : 140.0f; t.itemFar = mobile ? 170.0f : 220.0f; t.itemSmallFar = mobile ? 50.0f : 75.0f;
        t.modelShadowK = mobile ? 0.5f : 0.7f; t.shadowExtent = mobile ? 80.0f : 110.0f; t.shaderQ = mobile ? 0 : 1; t.buildingFar = mobile ? 260.0f : 360.0f; if (mobile) t.viewFar = 650.0f;
    } else if (mobile) {
        t.detailFar = 260.0f; t.detailShadow = 90.0f; t.peopleFar = 160.0f; t.peopleShadow = 60.0f; t.lotFar = 150.0f;
        t.itemFar = 240.0f; t.itemSmallFar = 80.0f; t.modelShadowK = 0.75f; t.shadowExtent = 120.0f; t.shaderQ = 1; t.buildingFar = 400.0f; t.viewFar = 950.0f;
    }
    T = t;
}

}
