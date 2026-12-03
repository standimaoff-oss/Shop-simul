// Шаг 5.8: погода, времена года и плавная смена времени суток.
// Здесь только расчёты (без графики): по игровым часам и дню получается положение солнца, цвета неба и света,
// облачность, дождь, снег, туман, гроза, сырость земли, снежный покров, цвет листвы.
#pragma once
#include "raylib.h"
#include <string>

namespace env {

// шаг 5.42: добавлены морось, ливень, метель, дымка и грибной дождь (дождь при солнце - с радугой)
enum Kind { CLEAR = 0, CLOUDY, OVERCAST, RAIN, STORM, FOG, SNOW, DRIZZLE, DOWNPOUR, BLIZZARD, HAZE, SUNSHOWER, KIND_COUNT };

struct Sky {
    Vector3 lightDir{0, 1, 0};       // направление НА источник света (солнце или луна)
    Vector3 sunDir{0, 1, 0};         // где солнце на небе (для диска), может быть под горизонтом
    Vector3 sunCol{1, 1, 1}, skyCol{0, 0, 0}, gndCol{0, 0, 0}, zenith{0, 0, 0}, horizon{0, 0, 0}, cloudCol{1, 1, 1};
    float fogDensity = 0.0007f, night = 0, emissiveK = 1, exposure = 1, disk = 0.45f, elev = 45;
    // шаг 5.42: заря. glow - тёплое зарево у горизонта со стороны солнца (им же подсвечены облака снизу);
    // anti/antiK - розовая полоса на противоположной стороне неба в сумерках; rainbow - радуга 0..1
    Vector3 glow{0, 0, 0}, anti{0, 0, 0};
    Vector3 trueSun{0, 1, 0};        // где на самом деле солнце (sunDir ночью показывает на луну)
    float antiK = 0, rainbow = 0;
};

struct State {
    // календарь
    int startSeason = 0;             // с какого времени года началась игра: 0 лето, 1 осень, 2 зима, 3 весна
    float yearDay = 194;             // день года 0..360 (12 месяцев по 30 дней)
    int month = 6, dom = 15;         // месяц 0..11 и число
    int season = 0;                  // текущее время года (0 лето, 1 осень, 2 зима, 3 весна)
    float tempC = 20;
    // погода
    int kind = CLEAR;
    float left = 180;                // сколько игровых минут ещё продержится
    float cloud = 0.15f, rain = 0, snowfall = 0, fog = 0, wind = 0.2f;
    float wet = 0;                   // сырость земли 0..1 (лужи после ~0.55)
    float snow = 0;                  // снежный покров 0..1
    float flash = 0;                 // вспышка молнии 0..1
    float boltAz = 0, boltSeed = 0;  // где на небе молния
    // листва и трава
    float leafAutumn = 0, leafFall = 0, leafFresh = 0;
    Vector3 grass{1, 1, 1};
    // свет
    Sky sky;
    const char* part = "День";       // Утро / День / Вечер / Ночь
    unsigned seed = 12345u;
    int forced = -1;                 // погода закреплена (ключ --weather)
    int sunset = 0;                  // шаг 5.42: какая сегодня заря (0..5), утром и вечером разная
    float air = 0.5f;                // шаг 5.42: воздух дня: 0 - прозрачный (глубокое синее небо), 1 - с дымкой (белёсое небо, мягкий свет)
};

extern State S;
float localTemp();                                          // шаг 5.47: температура там, где сейчас игрок (город, горы, острова)
extern bool alpine;                                         // шаг 5.45: игрок в Швейцарии - широта Альп; шаг 5.47: погода и времена года как везде, но холоднее
extern bool tropic;                                         // шаг 5.28: игрок на островах - свет считается для юга; шаг 5.47: погода общая, но снега нет - вместо него дождь

void reset(int startSeason, unsigned seed);                 // новая игра
// day - игровой день (с 1), clockMin - минуты от полуночи, dtReal - секунды кадра, fixedTime: -1 по часам, 0 день, 1 вечер, 2 ночь
void update(float dtReal, int day, float clockMin, int fixedTime);
void force(int kind);                                       // закрепить погоду (-1 - отпустить)
void forceSunset(int n);                                    // шаг 5.42: закрепить вид зари 0..5 (-1 - по дню); ключ --sunset
const char* sunsetName(int n);
void setSnow(float s);
std::string save();                                         // строка для файла сохранения
void load(const std::string& line);
const char* kindName(int kind);
const char* seasonName(int season);
const char* monthName(int month);                           // в родительном падеже: "июля"
std::string dateText();                                     // "15 июля · +21°"
float flowK();                                              // как погода влияет на число прохожих-покупателей (0.7..1.05)

}
