// ShopSim - шаг 5.9: телефон и подработка (расклейка объявлений, курьер, листовки, уборка).
// Заказы появляются в телефоне каждый игровой день; одновременно можно выполнять один.
#pragma once
#include "raylib.h"
#include <string>
#include <vector>

struct City;
class Shop;

namespace jobs {

struct In {
    Vector3 player{0, 0, 0};
    float yaw = 0, dt = 0;
    bool walk = false;      // игрок идёт пешком по улице (не в магазине, не в автобусе, не в редакторе)
    bool touch = false;
    int SW = 0, SH = 0;
};

// шаг 5.57: игра по сети в телефоне (приложение «Сеть»): перевод денег другому игроку, имя и внешность.
// Сеть живёт в main.cpp: он заполняет on, peers, status и забирает заявки (payTo / payAmt, dirty).
struct NetPeer { unsigned id = 0; std::string name; };
struct NetState {
    bool on = false;
    std::vector<NetPeer> peers;
    std::string status;                    // чем кончился последний перевод
    std::string nick; unsigned av = 0, av2 = 0;      // своё имя и внешность
    bool dirty = false;                    // игрок что-то изменил в профиле: сохранить настройки, сменить имя в сети
    unsigned payTo = 0; long long payAmt = 0;        // заявка на перевод
    bool preview = false;                  // открыт редактор внешности: показать себя перед игроком
    int sentCount = 0;                     // сколько переводов отправлено (для автотеста)
};
NetState& net();
void init(const City* city);
bool open();
void setOpen(bool on);
void openApp(int app);                                  // шаг 5.16: 0 главный экран, 1 подработка, 2 авто, 3 недвижимость (+10*вкладка, +100*(карточка+1))
bool wantPhoto(Vector3& eye, Vector3& at, int& key);    // до рисования кадра: нужен снимок объекта для объявления
void setPhoto(int key, RenderTexture2D rt);
bool appTest(Shop& shop);                                // ключ --apptest
// шаг 5.58: камера телефона. camMode - открыт видоискатель (телефон убран, игрок ходит и смотрит как обычно);
// camWant - нажат спуск: main.cpp до рисования интерфейса забирает кадр с экрана и отдаёт его camTake
bool camMode();
void camClose();
bool camWant();
void camShoot();
void camTake(Image im);
float camFov(float base);                               // угол обзора с учётом приближения, градусы
int photoCount();
void prepPhoto();                                       // перед сбором моделей кадра: поставить машину, которую будем снимать
Rectangle phoneBtn(int SW, int SH, float rightX);       // маленькая кнопка телефона рядом с меню
bool uiHit(Vector2 p, int SW, int SH);                  // точка занята телефоном или кнопкой действия
bool active();
bool atTarget();                                          // игрок стоит у точки заказа (действие занято заказом)
void update(Shop& shop, const In& in);
void drawWorld(const Matrix& viewProj, Vector3 cam, int SW, int SH);            // метки целей поверх сцены
void drawMini(float x0, float y0, float size, float R, Vector3 center);         // точки на миникарте
void drawUI(Shop& shop, const In& in);                                          // телефон, строка задания, кнопка действия
std::string save();
void load(const std::string& s);
bool selfTest(Shop& shop);
void debugTake(Shop& shop, int idx, Vector3& player, float& yaw);     // ключ --jobtake n: взять заказ n и встать у первой точки                              // ключ --jobtest: взять заказ и выполнить его без игрока

}
