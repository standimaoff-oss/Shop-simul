// ShopSim - 3D-модели (формат .ssm, готовит tools/make_models.py) и их отрисовка копиями (instancing)
#pragma once
#include "render.h"
#include <string>
#include <vector>

struct City;

namespace mdl {

// загрузка всех моделей из assets/models. instShader / instDepth - шейдеры с атрибутом instanceTransform
extern int maxTex;       // шаг 5.34: предел размера текстур моделей (0 - без предела); задать до init
bool init(const std::string& dir, Shader instShader, Shader instDepth);
bool has(const char* name);
void setVisible(const char* name, bool on);    // шаг 5.33: спрятать или показать все копии модели
// поставить копию модели; scale - множитель размера
void add(const char* name, float x, float z, float ang, float scale, float yscale = 1.0f);
void addAt(const char* name, float x, float y, float z, float ang, float scale, float yscale = 1.0f);
bool addFar(const char* name, float x, float y, float z, float ang);      // шаг 5.67: крупная модель города (Чунцин): грузится по имени, видна на всю дальность      // шаг 5.33: на высоте y
void limitFar(const char* name, float dist);     // шаг 5.71: модель, добавленную addFar, рисовать только ближе dist (квадраты дорог Чунцина)
// шаг 5.20: секция дома-модели bld_<levels>.ssm: (x, z) - подъезд на фасаде, ang - направление наружу, растяжение в глубину и в длину
void addBuilding(int levels, int variant, float x, float z, float ang, float sDepth, float sLen);
// после расстановки: строит плоские "дальние" заменители деревьев (импосторы)
void finalize();
// основной проход: рядом - полные модели, дальше - импосторы. Перед вызовом шейдер уже настроен.
extern float wearK; extern bool wearFlat;      // шаг 5.64: следы времени на моделях (сила; земля ровная - низ забрызган)
void setDirt(int id, float k);                 // машина: насколько грязная (0..1); меньше нуля - колесо
extern int treeQ;           // шаг 5.47: 0 - обычные деревья, 1 - ULTRA: полные модели и упрощённые кроны видны в несколько раз дальше
extern int impSize;         // сторона одного вида в картинке дальнего дерева (256 на телефоне, 512 на компьютере)
void draw(Vector3 cam, const Frustum& fr, float detail);
// проход теней
void drawShadow(Vector3 focus, float extent, Vector3 cam);
// шаг 5.9: трава "крестиками" (две скрещённые пластины с текстурой пучка) на газонах вокруг камеры
void grassInit(const City& city);
extern bool (*grassSkip)(float x, float z);     // шаг 5.62: где пучки травы не растут (площадка под машину, гараж)
void drawGrass(Vector3 cam, const Frustum& fr, float detail, float amount, Vector3 tint);
// шаг 5.33: карта газонов другой местности (острова, Берлин, Пекин): клетка 1 м, начало (x0, z0); kind 1 - тропики
void grassZoneMap(float x0, float z0, int w, int h, int kind, std::vector<unsigned char> cells);
void grassZoneMapH(float x0, float z0, int w, int h, int kind, std::vector<unsigned char> cells, std::vector<float> ys);   // шаг 5.50: с высотой земли
int grassZoneCount(float x, float z);
extern int statTufts, statPlants;
long trianglesLastFrame();
extern int statFull, statMid, statImp;          // сколько деревьев и кустов нарисовано в кадре: полных, упрощённых, плоских
int count();

// --- предметы в помещении игрока (этап 3): модели подгружаются по первому обращению, копии задаются каждый кадр
int  item(const char* name);                    // номер модели предмета или -1
void dynBegin();                                // начать список копий на кадр
void dynAdd(int id, const Matrix& m);
void dynAddOut(int id, const Matrix& m, int dirtB = 1);     // dirtB (шаг 5.65): 0 чистая, 1 обычная, 2 грязная машина;        // то же, но на улице: под солнцем и с тенью (грузовик доставки, коробки в кузове)
void setShadowProxy(int id, int proxy);         // шаг 5.8: чья сетка идёт в карту теней вместо своей (-1 = своя, -2 = без тени)
void dynGhost(int id, const Matrix& m, Color tint, float k);    // "призрак" в редакторе: модель, подкрашенная цветом
void drawDyn(Vector3 cam, const Frustum& fr, float detail);   // рисуется с освещением интерьера; мелочь издалека - упрощённая
Texture2D thumbReady(int id);                   // готовая картинка или пустая текстура (можно звать во время рисования)
Texture2D thumb(int id);                        // картинка для каталога (создаётся один раз; вызывать вне рисования кадра)

}  // namespace mdl
