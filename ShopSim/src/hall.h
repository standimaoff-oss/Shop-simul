// ShopSim - шаг 5.10: подъезды жилых домов изнутри (тамбур, лестница, площадки, двери квартир, лифт)
#pragma once
#include "raylib.h"
#include "render.h"
#include <vector>
#include <string>

struct City;
class Shop;
namespace ppl { struct Inst; }

namespace hall {

void init(const City* city);
int count();
int entranceCount();                                        // шаг 5.19: подъезды для дворников
bool entranceSpot(int idx, float& x, float& z, float& ox, float& oz);     // дверь и точка перед ней
int nearEntrance(Vector3 player, float radius = 2.3f);     // подъезд, у двери которого стоит игрок (или -1)
bool inside();
int entrance();                                             // шаг 5.56: номер подъезда или дома, где игрок (-1 - на улице)
bool liftMoving();                                          // шаг 5.18: кабина едет, а игрок в ней (звук лифта)
int floors();                                               // этажей в подъезде, где сейчас игрок
void enter(int idx, Vector3& player, float& yaw, float& pitch);
void leave(Vector3& player, float& yaw);
void move(Vector3& player, float wantX, float wantZ);       // шаг игрока в мировых координатах, со стенами и ступенями
// act - нажато действие (E или кнопка); возвращает true, если игрок вышел на улицу
bool update(float dt, Vector3& player, float& yaw, bool act, float wheel, int SW, int SH, bool touch);
void collect(std::vector<const std::vector<DynChunk>*>& dyn);
void drawUI(const Matrix& viewProj, Vector3 cam, int SW, int SH, bool touch);
Rectangle actRect();                                        // кнопка действия (сенсорный экран и мышь)
bool uiHit(Vector2 p);
void placeAtFloor(int k, Vector3& player, float& yaw);      // отладка: встать на площадку этажа k
bool selfTest(int every);                                   // --halltest: пройти подъезды по лестнице и на лифте

// ---- шаг 5.15: своя квартира (обстановка, отделка, покупка)
struct HomeIn { Vector3 player; float yaw = 0, pitch = 0, dt = 0, wheel = 0; bool act = false, click = false, rclick = false, locked = false, touch = false; int SW = 1280, SH = 720; };
void homeInit(Shop* shop, bool newGame);                    // после загрузки магазина: своя квартира и её сохранение
bool homeUpdate(const HomeIn& in);                          // true - открыт каталог (нужен свободный курсор)
bool homeUi();                                              // каталог открыт
bool homeBusy();                                            // каталог или перестановка предмета
bool homeEsc();                                             // Esc: закрыть каталог или отменить перестановку
void homeFlush();                                           // записать сохранение квартир
void submitItems();                                         // предметы квартиры - в список моделей кадра
int homeEntrance();                                         // подъезд, где квартира игрока (-1 - нет)
bool homePos(Vector3& door);                                // место перед этим подъездом
std::string entranceNote(int idx);                          // приписка к кнопке входа: "ваша квартира ..."
bool homeDebug(const std::string& cmd, Vector3& player, float& yaw);
// ---- шаг 5.43: свет в квартире - лампы и окна по комнатам
void guestsCollect(std::vector<ppl::Inst>& out);             // шаг 5.63: гости в открытом жилье - в список людей кадра
int guestsCount();
bool houseStairTest();                                      // шаг 5.62, STAIRTEST: во всех домах можно подняться на второй этаж и спуститься в подвал
bool houseCut(float& cutY, float hole[4]);                  // шаг 5.62: вырез мира для дома с лестницей (см. hall.cpp)
bool houseSelfTest();                                       // шаг 5.55, HOUSETEST: во всех домах можно пройти по комнатам, мебель стоит без пересечений
bool houseEntrance(int idx);                                // шаг 5.55: это дверь частного дома (homes), а не подъезда
struct RoomLights { int n = 0; float lamp[16][4] = {}, col[16][4] = {}, box[6][4] = {}, o[4] = {}, u[4] = {}; };
void roomLights(RoomLights& out, float night, float timeSec);
// шаг 5.57: игра по сети - своё жильё текстом (k = 0, 1, ...; false - больше нет), чужое жильё, уход игрока
bool netHomeText(int k, int& ent, std::string& out);
bool netHomeApply(int ent, unsigned owner, const std::string& name, const std::string& text);
void netHomeDrop(unsigned owner, int only = -1);
int netHomeCount();
bool roomPoint(float x, float y, float z);                  // шаг 5.56: точка внутри комнат открытой квартиры или дома
// ---- шаг 5.16: квартиры в приложении «Недвижимость»
struct FlatOffer { int ent = -1, apt = 0, floor = 1, levels = 1, building = -1; long long price = 0; float ox = 0, oz = 0, nx = 0, nz = 1; bool owned = false, lift = false; };
int flatOffers(std::vector<FlatOffer>& out);                // по одной квартире на подъезд
bool flatBuy(int ent);                                      // купить (деньги проверены и списаны внутри)
//                                   // --halltest: пройти подъезды по лестнице и на лифте

}
