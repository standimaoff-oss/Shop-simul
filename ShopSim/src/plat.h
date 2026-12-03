// ShopSim — отличия платформ: чтение и запись файлов (на Android ресурсы лежат внутри APK),
// единый ввод для мыши и сенсорного экрана.
#pragma once
#include "raylib.h"
#include <functional>
#include <string>
#include <vector>

// ---- шейдеры: на ПК - OpenGL 3.3, на телефоне - OpenGL ES 3.0. Текст шейдеров общий, отличается только заголовок.
#if defined(SHOPSIM_GLES)
#define SHOPSIM_GLSL_VS "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
#define SHOPSIM_GLSL_FS "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
#else
#define SHOPSIM_GLSL_VS "#version 330\n"
#define SHOPSIM_GLSL_FS "#version 330\n"
#endif

namespace plat {

bool isAndroid();

// ---- файлы
// На Android чтение идёт сначала из APK (папка assets), потом из личной папки приложения;
// запись - всегда в личную папку приложения. На ПК - обычные файлы.
bool readText(const std::string& path, std::string& out);
bool readBytes(const std::string& path, std::vector<unsigned char>& out);
bool exists(const std::string& path);
bool writeText(const std::string& path, const std::string& text);

// ---- ввод
extern bool touch;              // сенсорное управление (телефон или ключ --touch)
extern bool panMode;            // редактор: один палец двигает вид, а не строит

struct Touch { int id; Vector2 p; };

void beginFrame();                              // раз в кадр, до чтения ввода
const std::vector<Touch>& touches();            // пальцы на экране (на ПК с --touch: левая кнопка мыши)
const std::vector<Vector2>& presses();          // новые нажатия за кадр (палец коснулся / щёлкнула мышь)
bool pressedIn(Rectangle r);                    // было ли новое нажатие внутри прямоугольника

// "главный указатель": мышь или один палец. Два пальца = правая кнопка мыши (тянуть - двигать или
// вращать вид) плюс щипок (масштаб); левая кнопка на это время отпускается без срабатывания.
Vector2 pos();
Vector2 delta();
bool pressed();
bool down();
bool released();
bool rpressed();
bool rdown();
bool rreleased();
bool mdown();
float wheel();
float pinch();                  // во сколько раз раздвинули пальцы за кадр (1 - не трогали)
bool back();                    // Esc или системная кнопка "назад"

void setPauseHook(void (*fn)());        // вызвать при сворачивании приложения (Android)

// ---- журнал: предупреждения и сведения о видеокарте запоминаются, игра показывает их в окне диагностики
void installLog(bool verbose);                      // вызвать до InitWindow; verbose - печатать и сообщения уровня INFO
const std::vector<std::string>& logWarnings();      // предупреждения и ошибки raylib (не больше 40)
bool logProblem();                                  // среди них есть ошибки шейдеров, текстур или буферов кадра
const std::string& logInfo(int i);                  // 0 видеокарта, 1 версия OpenGL, 2 версия GLSL, 3 экран (Android)

// ---- долгая загрузка: tick() зовут из длинных циклов, чтобы экран загрузки перерисовывался
void setTick(std::function<void()> fn);
void tick();

}  // namespace plat
