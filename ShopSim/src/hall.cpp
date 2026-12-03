// ShopSim - шаг 5.10: подъезды жилых домов изнутри.
// Подъезд строится на лету, когда игрок входит в дверь: тамбур, марши с промежуточными площадками и окнами,
// этажные площадки с четырьмя дверями квартир, в домах от шести этажей - лифт. Снаружи дом остаётся цельным,
// поэтому внутри рисуется только сам подъезд.
#include "hall.h"
#include "homes.h"
#include "swiss.h"
#include "city.h"
#include "env.h"
#include "plat.h"
#include "ui_theme.h"
#include "shop.h"
#include "models.h"
#include "people.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace hall {

namespace {

const float ZM = 1.25f;         // глубина промежуточной площадки (от фасада)
const float RUN = 2.43f;        // длина марша в плане
const float ZL = ZM + RUN;      // начало этажной площадки
const float ZB = ZL + 2.9f;     // дальняя стена площадки
const float HW = 1.6f;          // полуширина лестничной клетки
const float LW = 3.3f;          // полуширина площадки
const float H = 3.0f;           // высота этажа (как у этажа снаружи: в окна видна настоящая улица)
const float Y1 = 0.6f;          // пол первого этажа над землёй (высота цоколя дома)
const float HC = 2.6f;          // потолок верхнего этажа
const float SLAB = 0.2f;
const float EYE = 1.7f;
const int NSTEP = 9;
const float LX0 = 2.05f, LX1 = 2.95f;      // проём лифта на стене z = ZL
const float CX0 = 1.85f, CX1 = 3.15f, CZ0 = ZL - 1.5f, CZ1 = ZL - 0.10f;     // кабина

struct Ent { float x, z, ang; float ox, oz; int building; int levels; int ordinal; int seed; };
std::vector<Ent> gEnts;
const City* gCity = nullptr;

struct Zone { float x0, x1, z0, z1, ya, yb; int kind, floor; };      // kind: 0 обычная, 1 кабина, 2 проём лифта
struct Door { float x, z, y; int apt; };
struct Mark { float x, y, z; std::string text; int kind; };          // 0 номер квартиры, 1 номер этажа

int gCur = -1;
Frame gF;
int gN = 1;
bool gLift = false;
std::vector<Zone> gZones;
std::vector<Door> gDoors;
std::vector<Mark> gMarks;
std::vector<DynChunk> gMesh, gDoorMesh;
float gFeet = 0;                // высота пола под игроком
int gOpenFloor = 0, gOpenApt = 0;   // этаж и номер квартиры с открытой дверью (её можно осмотреть)
bool gFlatSeen = false;
bool gRoomWindow = true;        // шаг 5.43: у комнаты открытой квартиры есть окно наружу
float gBuiltLum = 1;            // яркость неба за окнами на момент постройки: заметно изменилась - строим заново
const float AX = LW + 0.12f;        // начало открытой квартиры по x (за стеной площадки)
// лифт
enum { L_IDLE, L_OPENING, L_OPEN, L_CLOSING, L_MOVING };
int gCabin = 1, gPhase = L_IDLE, gTarget = 1, gFrom = 1, gSel = 1;
float gDoor = 0, gTimer = 0, gMoveT = 0, gLastDoor = -1;
int gLastCabin = -1;
bool gRiding = false;
// что под рукой
int gHint = 0;                  // 0 ничего, 1 выход, 2 дверь квартиры, 3 вызвать лифт, 4 в кабине
int gHintDoor = -1;
Rectangle gAct = {0, 0, 0, 0};
std::vector<Rectangle> gFloorBtn;
std::string gToast; float gToastT = 0;
unsigned gKnock = 0;

float floorY(int k) { return Y1 + (k - 1) * H; }
float midY(int k) { return floorY(k) + H * 0.5f; }

void toLocal(Vector3 p, float& lx, float& lz) {
    float dx = p.x - gF.o.x, dz = p.z - gF.o.z;
    lx = dx * gF.r.x + dz * gF.r.z;
    lz = dx * gF.f.x + dz * gF.f.z;
}
Vector3 toWorld(float lx, float y, float lz) { return gF.at(lz, y, lx); }

float zoneY(const Zone& q, float z) {
    float t = q.z1 > q.z0 ? std::clamp((z - q.z0) / (q.z1 - q.z0), 0.0f, 1.0f) : 0.0f;
    return q.ya + (q.yb - q.ya) * t;
}

bool findFloor(float x, float z, float curY, float& outY, int* kind = nullptr, int* fl = nullptr) {
    float best = 0.5f; bool ok = false;
    for (const Zone& q : gZones) {
        if (x < q.x0 || x > q.x1 || z < q.z0 || z > q.z1) continue;
        if (q.kind == 2 && !(gDoor > 0.7f && gCabin == q.floor)) continue;
        float y = zoneY(q, z), d = std::fabs(y - curY);
        if (d < best) { best = d; outY = y; ok = true; if (kind) *kind = q.kind; if (fl) *fl = q.floor; }
    }
    return ok;
}

#include "home.inc"
#include "house.inc"

// ------------------------------------------------------------------ геометрия
void build(const Ent& e) {
    rFree(gMesh); rFree(gDoorMesh);
    gZones.clear(); gDoors.clear(); gMarks.clear();
    gN = std::clamp(e.levels, 1, 30);
    gLift = gN >= 6;
    gF = Frame(e.x, e.z, e.ang + PI);
    const bool house = gCur >= HB;                  // шаг 5.55: частный дом - без подъезда, сразу комнаты
    if (house) {
        houseSetup(gCur - HB);
        float base = std::max(homes::get(gCur - HB).y, homes::get(gCur - HB).fy);
        if (gHL.zone == 3) {                        // шале стоит на склоне: пол - по самой высокой точке земли под комнатами, иначе склон выходит из пола
            const Frame T(e.x, e.z, e.ang + PI);
            for (float lx = -gHL.hw - 0.3f; lx <= gHL.hw + 2.61f; lx += 0.5f)
                for (float lz = 0.0f; lz <= gHL.D + 0.31f; lz += 0.5f) { const Vector3 w = T.at(lz, 0, lx); base = std::max(base, sw::height(w.x - sw::SX, w.z - sw::SZ)); }
        }
        gF = Frame(e.x, e.z, e.ang + PI, 1, base + 0.12f - Y1);
        HROOMS = gHL.rooms; FLAT_CH = gHL.ch; gKeep = gHL.keep; gSolids = gHL.solids;
    } else { HROOMS = FLAT_ROOMS; FLAT_CH = 2.5f; gKeep.assign(FLAT_DOORS, FLAT_DOORS + 5); gSolids.clear(); }
    const Frame& F = gF;
    MeshBuilder mb;
    RNG rng((unsigned)e.seed * 977u + 13u);
    static const Color PAINTS[] = {{92, 142, 112, 255}, {98, 138, 168, 255}, {176, 156, 108, 255}, {128, 150, 134, 255}, {150, 164, 178, 255}};
    const Color paint = PAINTS[(unsigned)e.seed % 5];
    const Color white = {226, 224, 214, 255}, stripe = {70, 78, 74, 255};
    const Color cFloor = {235, 228, 218, 255}, cStep = {255, 250, 242, 255}, cCeil = {232, 230, 224, 255};
    const float top = floorY(gN) + HC;
    gOpenFloor = gN >= 2 ? 2 + (int)((unsigned)e.seed % (unsigned)std::min(gN - 1, 8)) : 1;
    gOpenApt = e.ordinal * gN * 4 + (gOpenFloor - 1) * 4 + 4;
    gFlatSeen = false;
    Vector3 skyV = env::S.sky.skyCol;
    float lum = std::clamp((skyV.x + skyV.y + skyV.z) / 3.0f * 1.5f, 0.06f, 1.0f);
    gBuiltLum = lum;
    (void)lum;

    auto P = [&](float x, float y, float z) { return F.at(z, y, x); };
    auto N3 = [&](float nx, float ny, float nz) { return F.dir(nz, ny, nx); };
    auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1, float uv = 1.5f) { mb.box(F, z0, y0, x0, z1, y1, x1, uv, true); };
    // вертикальная стена от (xa,za) до (xb,zb); высоты низа и верха заданы на обоих концах (для стен вдоль маршей)
    auto wallQ = [&](float xa, float za, float xb, float zb, float ya0, float ya1, float yb0, float yb1, float nx, float nz) {
        if (ya1 - ya0 < 0.01f && yb1 - yb0 < 0.01f) return;
        float len = std::hypot(xb - xa, zb - za) / 2.0f;
        mb.quad(P(xa, ya0, za), P(xb, yb0, zb), P(xb, yb1, zb), P(xa, ya1, za), {0, ya0 / 2}, {len, yb0 / 2}, {len, yb1 / 2}, {0, ya1 / 2}, N3(nx, 0, nz));
    };
    // стена с масляной панелью внизу и побелкой выше
    auto painted = [&](float xa, float za, float xb, float zb, float ya0, float ya1, float yb0, float yb1, float nx, float nz) {
        const float B = 1.45f;
        float ma = std::min(ya0 + B, ya1), mbb = std::min(yb0 + B, yb1);
        mb.set(0, M_INT_WALL, paint);
        wallQ(xa, za, xb, zb, ya0, ma, yb0, mbb, nx, nz);
        mb.set(0, M_INT_FLAT, stripe);
        wallQ(xa, za, xb, zb, ma, std::min(ma + 0.035f, ya1), mbb, std::min(mbb + 0.035f, yb1), nx, nz);
        mb.set(0, M_INT_WALL, white);
        wallQ(xa, za, xb, zb, std::min(ma + 0.035f, ya1), ya1, std::min(mbb + 0.035f, yb1), yb1, nx, nz);
    };
    auto flat = [&](float x0, float z0, float x1, float z1, float y, bool up) {
        mb.quad(P(x0, y, z0), P(x1, y, z0), P(x1, y, z1), P(x0, y, z1), {x0 / 1.5f, z0 / 1.5f}, {x1 / 1.5f, z0 / 1.5f}, {x1 / 1.5f, z1 / 1.5f}, {x0 / 1.5f, z1 / 1.5f}, N3(0, up ? 1.0f : -1.0f, 0));
    };

    if (!house) {
    // ---- стены лестничной клетки: линии пола вдоль левой и правой стены
    // левая стена: линия k - промежуточная площадка k и марш от неё на этаж k+1; линия 0 - тамбур и входной марш
    auto lineL = [&](int k, int zi) { return k == 0 ? (zi == 2 ? Y1 : 0.0f) : (zi == 2 ? floorY(k + 1) : midY(k)); };
    // правая стена: линия k - марш с этажа k на промежуточную площадку k; линия 0 - земля
    auto lineR = [&](int k, int zi) { return k == 0 ? 0.0f : (zi == 2 ? floorY(k) : midY(k)); };
    const float zs[3] = {0.0f, ZM, ZL};
    for (int side = 0; side < 2; side++) {
        float x = side == 0 ? -HW : HW, nx = side == 0 ? 1.0f : -1.0f;
        for (int k = 0; k < gN; k++) {
            for (int s = 0; s < 2; s++) {
                float a0 = side == 0 ? lineL(k, s) : lineR(k, s), b0 = side == 0 ? lineL(k, s + 1) : lineR(k, s + 1);
                float a1 = k + 1 < gN ? (side == 0 ? lineL(k + 1, s) : lineR(k + 1, s)) : top;
                float b1 = k + 1 < gN ? (side == 0 ? lineL(k + 1, s + 1) : lineR(k + 1, s + 1)) : top;
                painted(x, zs[s], x, zs[s + 1], a0, a1, b0, b1, nx, 0);
            }
        }
    }
    // ---- фасадная стена: входная дверь и окна на промежуточных площадках
    {
        float y1 = gN > 1 ? midY(1) : top;
        painted(-HW, 0, -0.55f, 0, 0, y1, 0, y1, 0, 1);
        painted(0.55f, 0, HW, 0, 0, y1, 0, y1, 0, 1);
        mb.set(0, M_INT_WALL, white);
        wallQ(-0.55f, 0, 0.55f, 0, 2.1f, y1, 2.1f, y1, 0, 1);
        mb.set(0, M_INT_FLAT, {58, 62, 68, 255});
        box(-0.55f, 0, 0.0f, 0.55f, 2.1f, 0.05f);                                  // дверь подъезда
        mb.set(0, M_INT_FLAT, {150, 150, 150, 255});
        box(0.36f, 0.95f, 0.05f, 0.40f, 1.15f, 0.11f);                             // ручка
        mb.set(0, M_INT_LIGHT, {130, 230, 140, 255});
        box(0.62f, 1.2f, 0.0f, 0.70f, 1.3f, 0.03f);                                // кнопка выхода
    }
    for (int k = 1; k < gN; k++) {
        float y0 = midY(k), y1 = k + 1 < gN ? midY(k + 1) : top;
        float w0 = y0 + 1.0f, w1 = std::min(y0 + 2.2f, y1 - 0.25f);
        painted(-HW, 0, -0.6f, 0, y0, y1, y0, y1, 0, 1);
        painted(0.6f, 0, HW, 0, y0, y1, y0, y1, 0, 1);
        mb.set(0, M_INT_WALL, paint);
        wallQ(-0.6f, 0, 0.6f, 0, y0, w0, y0, w0, 0, 1);
        mb.set(0, M_INT_WALL, white);
        wallQ(-0.6f, 0, 0.6f, 0, w1, y1, w1, y1, 0, 1);
        mb.set(2, M_GLASS, {200, 222, 235, 22});      // шаг 5.57: слой стёкол - без записи глубины, иначе дождь и снег за окном не видны
        wallQ(-0.6f, -0.06f, 0.6f, -0.06f, w0, w1, w0, w1, 0, 1);                  // окно: стекло, за ним настоящий двор
        mb.set(0, M_INT_FLAT, {214, 210, 200, 255});
        box(-0.62f, w0 - 0.05f, -0.06f, 0.62f, w0, 0.10f);                         // подоконник
        box(-0.025f, w0, -0.05f, 0.025f, w1, 0.0f);                                // переплёт
        box(-0.6f, (w0 + w1) * 0.5f + 0.2f, -0.05f, 0.6f, (w0 + w1) * 0.5f + 0.24f, 0.0f);
        mb.set(0, M_INT_FLAT, {196, 190, 180, 255});
        box(-0.5f, y0 + 0.15f, 0.02f, 0.5f, y0 + 0.75f, 0.12f);                    // батарея
    }
    // ---- тамбур, входной марш, тумба под первым маршем
    mb.set(0, M_INT_GRANITE, cFloor);
    flat(-HW, 0, HW, ZM, 0, true);
    gZones.push_back({-HW + 0.28f, HW - 0.28f, 0.45f, ZM, 0, 0, 0, 0});
    mb.set(0, M_INT_GRANITE, cStep);
    {
        const int n = 6; float t = RUN / n, r = Y1 / n;
        for (int i = 0; i < n; i++) box(-HW, 0, ZM + i * t, -0.1f, (i + 1) * r, ZM + (i + 1) * t);
        gZones.push_back({-HW + 0.28f, -0.38f, ZM, ZL, 0, Y1, 0, 0});
    }
    mb.set(0, M_INT_WALL, paint);
    box(-0.1f, 0, ZM, HW, Y1, ZL, 2.0f);
    mb.set(0, M_INT_FLAT, {96, 84, 70, 255});
    box(0.25f, 0, ZM - 0.03f, 0.95f, 0.95f, ZM);                                    // дверца кладовки под лестницей

    // ---- этажи
    for (int k = 1; k <= gN; k++) {
        float y = floorY(k), ceil = k < gN ? floorY(k + 1) - SLAB : top;
        // плита площадки и пол
        mb.set(0, M_INT_TERRAZZO, {205, 200, 192, 255});
        flat(-LW, ZL, LW, ZB, y, true);
        mb.set(0, M_INT_FLAT, cCeil);
        flat(-LW, ZL, LW, ZB, ceil, false);
        mb.set(0, M_INT_GRANITE, cStep);
        box(-HW, y - SLAB, ZL - 0.02f, HW, y, ZL + 0.0f);                           // торец плиты со стороны лестницы
        // стены площадки
        painted(-LW, ZL, -LW, ZB, y, ceil, y, ceil, 1, 0);
        if (k == gOpenFloor) {
            const float dz0 = ZL + 1.15f - 0.45f, dz1 = ZL + 1.15f + 0.45f;
            painted(LW, ZL, LW, dz0, y, ceil, y, ceil, -1, 0);
            painted(LW, dz1, LW, ZB, y, ceil, y, ceil, -1, 0);
            mb.set(0, M_INT_WALL, white);
            wallQ(LW, dz0, LW, dz1, y + 2.05f, ceil, y + 2.05f, ceil, -1, 0);
        } else
        painted(LW, ZL, LW, ZB, y, ceil, y, ceil, -1, 0);
        painted(-LW, ZB, LW, ZB, y, ceil, y, ceil, 0, -1);
        painted(-LW, ZL, -HW, ZL, y, ceil, y, ceil, 0, 1);
        if (gLift) {
            painted(HW, ZL, LX0, ZL, y, ceil, y, ceil, 0, 1);
            painted(LX1, ZL, LW, ZL, y, ceil, y, ceil, 0, 1);
            mb.set(0, M_INT_WALL, white);
            wallQ(LX0, ZL, LX1, ZL, y + 2.05f, ceil, y + 2.05f, ceil, 0, 1);
            mb.set(0, M_INT_FLAT, {120, 124, 130, 255});                            // обрамление проёма
            box(LX0 - 0.06f, y, ZL, LX0, y + 2.11f, ZL + 0.03f);
            box(LX1, y, ZL, LX1 + 0.06f, y + 2.11f, ZL + 0.03f);
            box(LX0, y + 2.05f, ZL, LX1, y + 2.11f, ZL + 0.03f);
            mb.set(0, M_INT_FLAT, {70, 72, 78, 255});
            box(LX0 - 0.22f, y + 1.0f, ZL, LX0 - 0.12f, y + 1.18f, ZL + 0.025f);     // кнопка вызова
            mb.set(0, M_INT_LIGHT, {255, 190, 90, 255});
            box(LX0 - 0.19f, y + 1.07f, ZL + 0.025f, LX0 - 0.15f, y + 1.11f, ZL + 0.032f);
            // кабина (одинаковая на каждом этаже: когда двери закрыты, разницы не видно)
            float cy1 = y + 2.2f;
            mb.set(0, M_INT_FLAT, {74, 70, 66, 255});
            flat(CX0, CZ0, CX1, ZL, y, true);
            mb.set(0, M_INT_FLAT, {222, 222, 218, 255});
            flat(CX0, CZ0, CX1, ZL, cy1, false);
            mb.set(0, M_INT_LIGHT, {255, 246, 226, 255});
            box(CX0 + 0.35f, cy1 - 0.03f, CZ0 + 0.4f, CX1 - 0.35f, cy1 - 0.005f, CZ1 - 0.4f);
            mb.set(0, M_INT_WOOD, {196, 170, 136, 255});
            wallQ(CX0, CZ0, CX0, ZL, y, cy1, y, cy1, 1, 0);
            wallQ(CX1, CZ0, CX1, ZL, y, cy1, y, cy1, -1, 0);
            wallQ(CX0, CZ0, CX1, CZ0, y, cy1, y, cy1, 0, 1);
            wallQ(CX0, CZ1, LX0, CZ1, y, cy1, y, cy1, 0, -1);
            wallQ(LX1, CZ1, CX1, CZ1, y, cy1, y, cy1, 0, -1);
            wallQ(LX0, CZ1, LX1, CZ1, y + 2.05f, cy1, y + 2.05f, cy1, 0, -1);
            mb.set(0, M_INT_FLAT, {176, 196, 208, 255});
            box(CX0 + 0.2f, y + 1.0f, CZ0, CX1 - 0.2f, y + 1.9f, CZ0 + 0.012f);       // зеркало
            mb.set(0, M_INT_FLAT, {150, 152, 156, 255});
            box(CX0 + 0.1f, y + 0.88f, CZ0 + 0.03f, CX1 - 0.1f, y + 0.93f, CZ0 + 0.08f);   // поручень
            mb.set(0, M_INT_FLAT, {60, 62, 68, 255});
            box(CX1 - 0.03f, y + 0.95f, CZ1 - 0.55f, CX1, y + 1.5f, CZ1 - 0.3f);     // панель с кнопками
            mb.set(0, M_INT_LIGHT, {255, 200, 110, 255});
            for (int b = 0; b < 6; b++) box(CX1 - 0.038f, y + 1.02f + (b / 2) * 0.14f, CZ1 - 0.5f + (b % 2) * 0.1f, CX1 - 0.03f, y + 1.08f + (b / 2) * 0.14f, CZ1 - 0.45f + (b % 2) * 0.1f);
            gZones.push_back({CX0 + 0.28f, CX1 - 0.28f, CZ0 + 0.28f, ZL - 0.33f, y, y, 1, k});
            gZones.push_back({LX0 + 0.12f, LX1 - 0.12f, ZL - 0.33f, ZL + 0.28f, y, y, 2, k});
        } else {
            painted(HW, ZL, LW, ZL, y, ceil, y, ceil, 0, 1);
            mb.set(0, M_INT_FLAT, {120, 126, 132, 255});                            // электрощиток
            box(2.10f, y + 0.95f, ZL, 2.80f, y + 1.85f, ZL + 0.09f);
            mb.set(0, M_INT_FLAT, {96, 102, 108, 255});
            box(2.15f, y + 1.0f, ZL + 0.09f, 2.75f, y + 1.8f, ZL + 0.10f);
        }
        if (k == 1) {                                                               // почтовые ящики
            mb.set(0, M_INT_FLAT, {78, 104, 140, 255});
            box(-3.05f, y + 0.95f, ZL, -1.80f, y + 1.7f, ZL + 0.12f);
            mb.set(0, M_INT_FLAT, {40, 52, 72, 255});
            for (int i = 1; i < 6; i++) box(-3.05f + i * 0.208f - 0.006f, y + 0.95f, ZL + 0.12f, -3.05f + i * 0.208f + 0.006f, y + 1.7f, ZL + 0.125f);
            for (int i = 1; i < 3; i++) box(-3.05f, y + 0.95f + i * 0.25f - 0.006f, ZL + 0.12f, -1.80f, y + 0.95f + i * 0.25f + 0.006f, ZL + 0.125f);
        } else {
            mb.set(0, M_INT_FLAT, {120, 126, 132, 255});
            box(-2.8f, y + 1.0f, ZL, -2.2f, y + 1.75f, ZL + 0.08f);                  // щиток слаботочки
        }
        // светильник
        mb.set(0, M_INT_LIGHT, {255, 238, 200, 255});
        box(-0.18f, ceil - 0.07f, ZL + 1.0f, 0.18f, ceil - 0.005f, ZL + 1.36f);
        // двери квартир
        static const Color DC[] = {{196, 136, 96, 255}, {200, 96, 84, 255}, {164, 172, 184, 255}, {124, 100, 88, 255}, {116, 160, 130, 255}, {228, 176, 118, 255}};
        const float dz = ZL + 1.15f;
        struct DP { float x, z; int axis; float n; } dps[4] = {{-LW, dz, 0, 1}, {-1.65f, ZB, 1, -1}, {1.65f, ZB, 1, -1}, {LW, dz, 0, -1}};
        for (int d = 0; d < 4; d++) {
            const DP& q = dps[d];
            Color dc = DC[rng.irange(0, 5)];
            if (k == gOpenFloor && d == 3) {                                        // эта квартира открыта: дверь распахнута внутрь
                mb.set(0, M_INT_WOOD, dc);
                box(AX + 0.0f, y, q.z + 0.47f, AX + 0.05f, y + 2.05f, q.z + 1.13f);
                mb.set(0, M_INT_WOOD, {150, 120, 96, 255});                         // коробка двери закрывает толщину стены
                box(LW - 0.02f, y, q.z - 0.51f, AX + 0.02f, y + 2.11f, q.z - 0.45f);
                box(LW - 0.02f, y, q.z + 0.45f, AX + 0.02f, y + 2.11f, q.z + 0.51f);
                box(LW - 0.02f, y + 2.05f, q.z - 0.45f, AX + 0.02f, y + 2.11f, q.z + 0.45f);
                mb.set(0, M_INT_GRANITE, cFloor);
                flat(LW - 0.02f, q.z - 0.45f, AX + 0.02f, q.z + 0.45f, y + 0.002f, true);
                gMarks.push_back({q.x - 0.08f, y + 1.72f + 0.5f, q.z, homeOwned(gCur) ? TextFormat("%d · ваша квартира", gOpenApt) : TextFormat("%d · продаётся", gOpenApt), 2});
                gZones.push_back({LW - 0.28f, AX + 0.28f, q.z - 0.3f, q.z + 0.3f, y, y, 0, k});
                continue;
            }
            mb.set(0, M_INT_WOOD, dc);
            if (q.axis == 0) box(std::min(q.x, q.x + q.n * 0.05f), y, q.z - 0.45f, std::max(q.x, q.x + q.n * 0.05f), y + 2.05f, q.z + 0.45f);
            else box(q.x - 0.45f, y, std::min(q.z, q.z + q.n * 0.05f), q.x + 0.45f, y + 2.05f, std::max(q.z, q.z + q.n * 0.05f));
            mb.set(0, M_INT_FLAT, {188, 176, 130, 255});                            // ручка и глазок
            if (q.axis == 0) { box(q.x + q.n * 0.05f - 0.02f, y + 1.0f, q.z + 0.30f, q.x + q.n * 0.05f + 0.05f * q.n + 0.02f, y + 1.04f, q.z + 0.40f); }
            else { box(q.x + 0.30f, y + 1.0f, q.z + q.n * 0.05f - 0.02f, q.x + 0.40f, y + 1.04f, q.z + q.n * 0.10f + 0.02f); }
            if (rng.f() < 0.6f) {                                                   // коврик
                mb.set(0, M_INT_FLAT, rng.f() < 0.5f ? Color{96, 60, 50, 255} : Color{70, 84, 70, 255});
                if (q.axis == 0) box(q.x + (q.n > 0 ? 0.1f : -0.6f), y, q.z - 0.35f, q.x + (q.n > 0 ? 0.6f : -0.1f), y + 0.015f, q.z + 0.35f);
                else box(q.x - 0.35f, y, q.z - 0.6f, q.x + 0.35f, y + 0.015f, q.z - 0.1f);
            }
            int apt = e.ordinal * gN * 4 + (k - 1) * 4 + d + 1;
            float mx = q.axis == 0 ? q.x + q.n * 0.08f : q.x, mz = q.axis == 0 ? q.z : q.z + q.n * 0.08f;
            gDoors.push_back({mx, mz, y, apt});
            gMarks.push_back({mx, y + 1.72f, mz, TextFormat("%d", apt), 0});
        }
        gMarks.push_back({-HW - 0.45f, y + 1.9f, ZL + 0.02f, TextFormat("%d этаж", k), 1});
        // куда можно встать
        gZones.push_back({-LW + 0.28f, LW - 0.28f, ZL + 0.28f, ZB - 0.28f, y, y, 0, k});
        gZones.push_back({-HW + 0.28f, HW - 0.28f, ZL, ZL + 0.28f, y, y, 0, k});
        // марши на следующий этаж
        if (k < gN) {
            float t = RUN / NSTEP, r = H * 0.5f / NSTEP, my = midY(k);
            mb.set(0, M_INT_GRANITE, cStep);
            for (int i = 0; i < NSTEP; i++) {
                float sy = y + (i + 1) * r;
                box(0.1f, sy - r - 0.13f, ZL - (i + 1) * t, HW, sy, ZL - i * t);     // правый марш: от площадки к окну
                float sy2 = my + (i + 1) * r;
                box(-HW, sy2 - r - 0.13f, ZM + i * t, -0.1f, sy2, ZM + (i + 1) * t); // левый марш: от окна на следующий этаж
            }
            box(-HW, my - 0.18f, 0, HW, my, ZM);                                    // промежуточная площадка
            gZones.push_back({0.38f, HW - 0.28f, ZM, ZL, my, y, 0, k});
            gZones.push_back({-HW + 0.28f, HW - 0.28f, 0.45f, ZM, my, my, 0, k});
            gZones.push_back({-HW + 0.28f, -0.38f, ZM, ZL, my, y + H, 0, k});
            // перила
            mb.set(0, M_INT_FLAT, {120, 60, 44, 255});
            mb.beam(P(0.12f, y + 0.92f, ZL), P(0.12f, my + 0.92f, ZM), 0.05f, 0.05f);
            mb.beam(P(-0.12f, my + 0.92f, ZM), P(-0.12f, y + H + 0.92f, ZL), 0.05f, 0.05f);
            mb.beam(P(-0.12f, my + 0.92f, ZM), P(0.12f, my + 0.92f, ZM), 0.05f, 0.05f);
            mb.set(0, M_INT_FLAT, {60, 78, 64, 255});
            for (int i = 0; i <= 4; i++) {
                float f = i / 4.0f, z = ZL + (ZM - ZL) * f;
                box(0.105f, y + (my - y) * f, z - 0.012f, 0.135f, y + (my - y) * f + 0.92f, z + 0.012f);
                box(-0.135f, my + (y + H - my) * (1 - f), z - 0.012f, -0.105f, my + (y + H - my) * (1 - f) + 0.92f, z + 0.012f);
            }
        } else {
            // верхний этаж: ограждение над пролётом
            mb.set(0, M_INT_FLAT, {120, 60, 44, 255});
            mb.beam(P(0.1f, y + 0.95f, ZL - 0.02f), P(HW, y + 0.95f, ZL - 0.02f), 0.05f, 0.05f);
            mb.set(0, M_INT_FLAT, {60, 78, 64, 255});
            for (int i = 0; i <= 6; i++) { float bx = 0.1f + i * (HW - 0.125f) / 6.0f; box(bx, y, ZL - 0.035f, bx + 0.025f, y + 0.95f, ZL - 0.01f); }
        }
    }
    }
    // ---- квартира с открытой дверью: прихожая, комната, кухня, санузел
    {
        float y = floorY(gOpenFloor), ch = FLAT_CH;         // шаг 5.62: не const - второй этаж и подвал дома строятся тем же room()
        struct Op { int side; float a, b; int kind; };          // side: 0 стена z=z0, 1 z=z1, 2 x=x0, 3 x=x1; kind 0 дверь, 1 окно
        auto room = [&](float x0, float z0, float x1, float z1, int wallMat, Color wallC, int floorMat, Color floorC, bool lamp, const std::vector<Op>& ops) {
            mb.set(0, floorMat, floorC);
            flat(x0, z0, x1, z1, y, true);
            mb.set(0, M_INT_FLAT, {240, 240, 236, 255});
            flat(x0, z0, x1, z1, y + ch, false);
            mb.set(0, M_INT_FLAT, {214, 206, 190, 255});                            // плинтус
            for (int side = 0; side < 4; side++) {
                float from = side < 2 ? x0 : z0, to = side < 2 ? x1 : z1;
                float fixed = side == 0 ? z0 : side == 1 ? z1 : side == 2 ? x0 : x1;
                float nx = side == 2 ? 1.0f : side == 3 ? -1.0f : 0.0f, nz = side == 0 ? 1.0f : side == 1 ? -1.0f : 0.0f;
                auto seg = [&](float a, float b, float ya, float yb) {
                    if (b - a < 0.01f || yb - ya < 0.01f) return;
                    if (side < 2) wallQ(a, fixed, b, fixed, ya, yb, ya, yb, nx, nz); else wallQ(fixed, a, fixed, b, ya, yb, ya, yb, nx, nz);
                };
                std::vector<Op> v;
                for (const Op& o : ops) if (o.side == side) v.push_back(o);
                std::sort(v.begin(), v.end(), [](const Op& p, const Op& q) { return p.a < q.a; });
                mb.set(0, wallMat, wallC);
                float cur = from;
                for (const Op& o : v) {
                    seg(cur, o.a, y, y + ch);
                    if (o.kind == 0) seg(o.a, o.b, y + 2.05f, y + ch);
                    else { seg(o.a, o.b, y, y + 0.85f); seg(o.a, o.b, y + 2.15f, y + ch); }
                    cur = o.b;
                }
                seg(cur, to, y, y + ch);
                for (const Op& o : v) {
                    if (o.kind == 1) {                                              // окно: небо, рама, подоконник, батарея
                        float out = side == 0 ? -0.07f : side == 1 ? 0.07f : side == 2 ? -0.07f : 0.07f;
                        mb.set(2, M_GLASS, {200, 222, 235, 22});      // шаг 5.57: слой стёкол - без записи глубины, иначе дождь и снег за окном не видны
                        if (side < 2) wallQ(o.a, fixed + out, o.b, fixed + out, y + 0.85f, y + 2.15f, y + 0.85f, y + 2.15f, nx, nz);
                        else wallQ(fixed + out, o.a, fixed + out, o.b, y + 0.85f, y + 2.15f, y + 0.85f, y + 2.15f, nx, nz);
                        mb.set(0, M_INT_FLAT, {238, 238, 234, 255});
                        float m = (o.a + o.b) * 0.5f, i0 = std::min(0.0f, out), i1 = std::max(0.0f, out);
                        if (side < 2) {
                            box(m - 0.025f, y + 0.85f, fixed + i0, m + 0.025f, y + 2.15f, fixed + i1);
                            box(o.a - 0.04f, y + 0.85f, fixed + i0, o.a + 0.03f, y + 2.15f, fixed + i1);      // рама и откосы: без них по краям окна видна чернота
                            box(o.b - 0.03f, y + 0.85f, fixed + i0, o.b + 0.04f, y + 2.15f, fixed + i1);
                            box(o.a - 0.04f, y + 2.11f, fixed + i0, o.b + 0.04f, y + 2.19f, fixed + i1);
                            box(o.a, y + 1.72f, fixed + i0 + 0.02f, m, y + 1.76f, fixed + i1 - 0.02f);                 // форточка
                            box(o.a - 0.03f, y + 0.82f, fixed - 0.14f * nz - 0.0f, o.b + 0.03f, y + 0.86f, fixed + 0.14f * nz + 0.0f);
                            mb.set(0, M_INT_FLAT, {206, 202, 194, 255});
                            box(o.a + 0.15f, y + 0.12f, std::min(fixed, fixed + 0.11f * nz), o.b - 0.15f, y + 0.68f, std::max(fixed, fixed + 0.11f * nz));
                        } else {
                            box(fixed + i0, y + 0.85f, m - 0.025f, fixed + i1, y + 2.15f, m + 0.025f);
                            box(fixed - 0.14f, y + 0.82f, o.a - 0.03f, fixed + 0.14f, y + 0.86f, o.b + 0.03f);
                        }
                    } else {                                                        // наличники: закрывают щель между комнатами
                        // шаг 5.43: между стенами соседних комнат зазор 10 см, полы комнат до него не доходят -
                        // в проёме под ногами была сквозная щель. Теперь её закрывает порог.
                        mb.set(0, M_INT_WOOD, {168, 138, 108, 255});
                        const float t = 0.07f, tw = 0.115f;
                        if (side < 2) box(o.a - 0.05f, y - 0.02f, fixed - tw, o.b + 0.05f, y + 0.012f, fixed + tw);   // порог
                        else box(fixed - tw, y - 0.02f, o.a - 0.05f, fixed + tw, y + 0.012f, o.b + 0.05f);
                        if (side < 2) {
                            box(o.a - 0.05f, y, fixed - t, o.a, y + 2.1f, fixed + t);
                            box(o.b, y, fixed - t, o.b + 0.05f, y + 2.1f, fixed + t);
                            box(o.a, y + 2.05f, fixed - t, o.b, y + 2.1f, fixed + t);
                        } else {
                            box(fixed - t, y, o.a - 0.05f, fixed + t, y + 2.1f, o.a);
                            box(fixed - t, y, o.b, fixed + t, y + 2.1f, o.b + 0.05f);
                            box(fixed - t, y + 2.05f, o.a, fixed + t, y + 2.1f, o.b);
                        }
                    }
                }
            }
            mb.set(0, M_INT_LIGHT, {255, 240, 208, 255});                           // плафон
            if (lamp) box((x0 + x1) * 0.5f - 0.16f, y + ch - 0.09f, (z0 + z1) * 0.5f - 0.16f, (x0 + x1) * 0.5f + 0.16f, y + ch - 0.005f, (z0 + z1) * 0.5f + 0.16f);
        };
        auto fbox = [&](Color c, float x0, float y0, float z0, float x1, float y1, float z1, int mat = M_INT_FLAT) { mb.set(0, mat, c); box(AX + x0, y + y0, z0, AX + x1, y + y1, z1); };
        if (house) {
            // ---------------------------------------------------------------- шаг 5.55: частный дом (см. house.inc)
            const HouseLay& L = gHL;
            const Home& HM = houseSync(gCur);
            const int t = L.tier;
            static const int DP[3][5] = {{7, 0, 6, 11, 1}, {6, 7, 6, 6, 8}, {4, 6, 6, 6, 9}};
            static const int DF[3][5] = {{10, 1, 2, 3, 1}, {8, 0, 4, 4, 1}, {5, 7, 5, 12, 0}};
            for (int r = 0; r < 5; r++) {
                const HRoom& R = L.rooms[r];
                std::vector<Op> ops;
                if (r == 0) ops.push_back({0, L.xd - 0.5f, L.xd + 0.5f, 0});
                for (const HouseDoor& d : L.doors) {
                    if (d.ra == r) ops.push_back({d.xw ? 3 : 1, d.a, d.b, 0});
                    if (d.rb == r) ops.push_back({d.xw ? 2 : 0, d.a, d.b, 0});
                }
                for (const HouseWin& w : L.wins) if (w.room == r) ops.push_back({w.side, w.a, w.b, 1});
                if (r == 1 && L.st) ops.push_back({3, L.da, L.db, 0});              // шаг 5.62: дверь на лестницу
                int dp = DP[t][r], df = DF[t][r];
                if (L.zone == 3 && r == 1) { dp = 7; df = 6; }                      // шале: тёплые стены и тёмная доска
                if (L.zone == 3 && r == 4) { dp = 7; df = 1; }
                const HPaper& pp = HPAPERS[HM.paper[r] >= 0 && HM.paper[r] < NPAPER ? HM.paper[r] : dp];
                const HFloor& ff = HFLOORS[HM.floor[r] >= 0 && HM.floor[r] < NFLOOR ? HM.floor[r] : df];
                room(R.x0, R.z0, R.x1, R.z1, pp.pattern ? M_INT_PAPER : M_INT_WALL, pp.c, ff.mat, ff.c, t == 0 && r != 1 && r != 4, ops);
            }
            // входная дверь: полотно с филёнками, ручка, коврик
            const Color dcol = t == 2 ? Color{92, 58, 40, 255} : t == 1 ? Color{128, 90, 62, 255} : Color{150, 118, 92, 255};
            mb.set(0, M_INT_WOOD, dcol);
            box(L.xd - 0.5f, y, 0.20f, L.xd + 0.5f, y + 2.05f, 0.255f);
            mb.set(0, M_INT_WOOD, {(unsigned char)(dcol.r * 0.82f), (unsigned char)(dcol.g * 0.82f), (unsigned char)(dcol.b * 0.82f), 255});
            box(L.xd - 0.36f, y + 0.16f, 0.255f, L.xd + 0.36f, y + 0.94f, 0.268f);
            box(L.xd - 0.36f, y + 1.08f, 0.255f, L.xd + 0.36f, y + 1.90f, 0.268f);
            mb.set(0, M_INT_FLAT, t == 2 ? Color{214, 176, 92, 255} : Color{176, 178, 182, 255});
            box(L.xd + 0.37f, y + 1.0f, 0.255f, L.xd + 0.41f, y + 1.04f, 0.33f);
            box(L.xd + 0.30f, y + 1.0f, 0.31f, L.xd + 0.41f, y + 1.04f, 0.33f);
            mb.set(0, M_INT_FLAT, {74, 62, 50, 255});
            box(L.xd - 0.42f, y, 0.42f, L.xd + 0.42f, y + 0.014f, 0.98f);
            // камин: кирпичный в хорошем доме, мраморный в богатом; над мраморным - дымоход до потолка (на нём висит телевизор)
            if (L.fire) {
                const HRoom& R = L.rooms[1];
                const bool back = L.fire == 1;
                auto fb = [&](float u0, float y0, float w0, float u1, float y1, float w1) {      // u - вдоль стены от середины камина, w - от стены в комнату
                    if (back) box(L.fc + u0, y + y0, R.z1 - w1, L.fc + u1, y + y1, R.z1 - w0);
                    else box(R.x1 - w1, y + y0, L.fc + u0, R.x1 - w0, y + y1, L.fc + u1);
                };
                const Color stone = t == 2 ? Color{236, 232, 226, 255} : Color{176, 96, 74, 255};
                mb.set(0, t == 2 ? M_INT_MARBLE : M_INT_GRANITE, stone);
                fb(-0.75f, 0, 0, -0.42f, 1.05f, 0.45f); fb(0.42f, 0, 0, 0.75f, 1.05f, 0.45f); fb(-0.42f, 0.78f, 0, 0.42f, 1.05f, 0.45f);
                mb.set(0, M_INT_GRANITE, {96, 92, 88, 255});
                fb(-0.9f, 0, 0, 0.9f, 0.05f, 0.72f);                                            // плита перед топкой
                mb.set(0, M_INT_FLAT, {30, 26, 24, 255});
                fb(-0.42f, 0.05f, 0, 0.42f, 0.78f, 0.05f);                                      // закопчённая задняя стенка
                mb.set(0, t == 2 ? M_INT_MARBLE : M_INT_WOOD, t == 2 ? Color{250, 248, 244, 255} : Color{112, 78, 52, 255});
                fb(-0.86f, 1.05f, 0, 0.86f, 1.12f, 0.53f);                                      // каминная полка
                const HPaper& pw = HPAPERS[HM.paper[1] >= 0 && HM.paper[1] < NPAPER ? HM.paper[1] : DP[t][1]];
                mb.set(0, M_INT_WALL, pw.c);
                fb(-0.62f, 1.12f, 0, 0.62f, ch, 0.30f);                                         // дымоход
                mb.set(0, M_INT_WOOD, {88, 58, 38, 255});
                fb(-0.28f, 0.05f, 0.10f, 0.26f, 0.15f, 0.22f); fb(-0.20f, 0.05f, 0.25f, 0.30f, 0.14f, 0.36f); fb(-0.16f, 0.14f, 0.14f, 0.20f, 0.23f, 0.30f);    // поленья
                mb.set(0, M_INT_LIGHT, {255, 150, 56, 255});
                fb(-0.14f, 0.2f, 0.16f, 0.02f, 0.46f, 0.24f); fb(0.02f, 0.2f, 0.18f, 0.16f, 0.38f, 0.27f);
                mb.set(0, M_INT_LIGHT, {255, 214, 110, 255});
                fb(-0.07f, 0.2f, 0.19f, 0.07f, 0.33f, 0.25f);
            }
            // балки под потолком в шале, карниз в богатом городском доме
            if (L.zone == 3) {
                mb.set(0, M_INT_WOOD, {104, 74, 50, 255});
                for (int r : {1, 4}) {
                    const HRoom& R = L.rooms[r];
                    const int nb = std::max(1, (int)((R.z1 - R.z0) / 1.5f));
                    for (int k = 0; k < nb; k++) { const float z = R.z0 + (R.z1 - R.z0) * (k + 0.5f) / nb; box(R.x0, y + ch - 0.15f, z - 0.065f, R.x1, y + ch - 0.004f, z + 0.065f); }
                }
            } else if (t == 2) {
                mb.set(0, M_INT_FLAT, {246, 244, 238, 255});
                const HRoom& R = L.rooms[1];
                box(R.x0, y + ch - 0.09f, R.z0, R.x1, y + ch - 0.004f, R.z0 + 0.07f); box(R.x0, y + ch - 0.09f, R.z1 - 0.07f, R.x1, y + ch - 0.004f, R.z1);
                box(R.x0, y + ch - 0.09f, R.z0, R.x0 + 0.07f, y + ch - 0.004f, R.z1); box(R.x1 - 0.07f, y + ch - 0.09f, R.z0, R.x1, y + ch - 0.004f, R.z1);
            }
            // где можно ходить (мебель и камин проверяются отдельно: homeBlocked)
            for (int r = 0; r < 5; r++) { const HRoom& R = L.rooms[r]; gZones.push_back({R.x0 + 0.28f, R.x1 - 0.28f, R.z0 + 0.28f, R.z1 - 0.28f, y, y, 0, 1}); }
            for (const HouseDoor& d : L.doors) {
                if (d.xw) gZones.push_back({d.fixed - 0.36f, d.fixed + 0.36f, d.a + 0.17f, d.b - 0.17f, y, y, 0, 1});
                else gZones.push_back({d.a + 0.17f, d.b - 0.17f, d.fixed - 0.36f, d.fixed + 0.36f, y, y, 0, 1});
            }
            if (L.st) {
                // ------------------------------------------------------------ шаг 5.62 (IDEAS 35): лестница, второй этаж, подвал
                const float y0 = y, ch0 = ch, yU = y0 + L.hU, yB = y0 - L.hB, yMU = y0 + L.hU * 0.5f, yMB = y0 - L.hB * 0.5f, top = yU + L.chU;
                const float xa = L.sx0, xm0 = L.sxm0, xm1 = L.sxm1, xb = L.sx1, z0 = L.sz0, zf = L.szf, zb = L.szb, z1 = L.sz1;
                const Color cw = t == 0 ? Color{244, 240, 226, 255} : t == 1 ? Color{248, 242, 230, 255} : Color{252, 250, 244, 255};
                const Color cst = t == 0 ? Color{176, 140, 100, 255} : t == 1 ? Color{150, 108, 72, 255} : Color{112, 76, 52, 255};
                const Color conc = {168, 168, 162, 255};
                // стены клетки: выше первого этажа крашеные, ниже - бетон
                auto shaft = [&](float xa_, float za_, float xb_, float zb_, float nx, float nz) {
                    mb.set(0, M_INT_WALL, conc); wallQ(xa_, za_, xb_, zb_, yB, y0 - 0.2f, yB, y0 - 0.2f, nx, nz);
                    mb.set(0, M_INT_WALL, cw); wallQ(xa_, za_, xb_, zb_, y0 - 0.2f, top, y0 - 0.2f, top, nx, nz);
                };
                shaft(xb, z0, xb, z1, -1, 0); shaft(xa, z0, xb, z0, 0, 1); shaft(xa, z1, xb, z1, 0, -1);
                shaft(xa, z0, xa, L.da, 1, 0); shaft(xa, L.db, xa, z1, 1, 0);
                mb.set(0, M_INT_WALL, conc); wallQ(xa, L.da, xa, L.db, yB + 2.05f, y0 - 0.2f, yB + 2.05f, y0 - 0.2f, 1, 0);
                mb.set(0, M_INT_WALL, cw);
                wallQ(xa, L.da, xa, L.db, y0 - 0.2f, y0, y0 - 0.2f, y0, 1, 0);
                wallQ(xa, L.da, xa, L.db, y0 + 2.05f, yU, y0 + 2.05f, yU, 1, 0); wallQ(xa, L.da, xa, L.db, yU + 2.05f, top, yU + 2.05f, top, 1, 0);
                box(xm0, yB, zf, xm1, top, zb);                                                  // простенок между маршами
                for (float lv : {yB, y0, yU}) {                                                    // откосы дверей в толще стены
                    mb.set(0, M_INT_WOOD, cst);
                    const float ja = L.hw - 0.012f, jb = xa + 0.012f;                              // наличник выступает из обеих стен на 12 мм: вровень со стеной он рябил
                    box(ja, lv, L.da - 0.05f, jb, lv + 2.1f, L.da); box(ja, lv, L.db, jb, lv + 2.1f, L.db + 0.05f); box(ja, lv + 2.035f, L.da, jb, lv + 2.1f, L.db);
                    box(L.hw, lv - 0.02f, L.da, xa, lv + 0.012f, L.db);
                }
                // площадки
                mb.set(0, M_INT_WOOD, cst);
                box(xa, y0 - 0.2f, zb, xb, y0, z1); box(xa, yU - 0.2f, zb, xb, yU, z1); box(xa, yMU - 0.2f, z0, xb, yMU, zf);
                mb.set(0, M_INT_GRANITE, conc);
                box(xa, yB, z0, xb, yMB, zf);                                                    // нижняя промежуточная - сплошная
                flat(xa, zf, xb, z1, yB, true);
                mb.set(0, M_INT_FLAT, {240, 240, 236, 255});
                flat(xa, z0, xb, z1, top, false);
                // марши: toBack - поднимается к задней стене; ступени нижнего марша в подвал сплошные
                auto flight = [&](float xl, float xr, float ylo, float yhi, bool toBack, bool solid) {
                    const int n = std::max(3, (int)std::lround((yhi - ylo) / 0.18f));
                    const float tr = (zb - zf) / n, rs = (yhi - ylo) / n;
                    for (int i = 0; i < n; i++) {
                        const float za = toBack ? zf + i * tr : zb - (i + 1) * tr, tp = ylo + (i + 1) * rs;
                        box(xl, solid ? ylo : tp - rs - 0.16f, za, xr, tp, za + tr, 0.6f);
                    }
                    gZones.push_back({xl + 0.28f, xr - 0.28f, zf, zb, toBack ? ylo : yhi, toBack ? yhi : ylo, 0, 1});
                };
                mb.set(0, M_INT_WOOD, cst);
                flight(xa, xm0, y0, yMU, false, false); flight(xm1, xb, yMU, yU, true, false);
                mb.set(0, M_INT_GRANITE, conc);
                flight(xm1, xb, yMB, y0, true, false); flight(xa, xm0, yB, yMB, false, true);
                // ограждение верхней площадки над первым маршем, поручни вдоль простенка, плафоны
                mb.set(0, M_INT_WOOD, {(unsigned char)(cst.r * 0.8f), (unsigned char)(cst.g * 0.8f), (unsigned char)(cst.b * 0.8f), 255});
                box(xa, yU + 0.90f, zb - 0.06f, xm0, yU + 0.96f, zb);
                for (int k = 0; k <= 8; k++) { const float bx = xa + 0.03f + k * (xm0 - xa - 0.09f) / 8.0f; box(bx, yU, zb - 0.045f, bx + 0.03f, yU + 0.90f, zb - 0.015f); }
                mb.beam(P(xm0 - 0.05f, y0 + 0.95f, zb), P(xm0 - 0.05f, yMU + 0.95f, zf), 0.04f, 0.05f);
                mb.beam(P(xm1 + 0.05f, yMU + 0.95f, zf), P(xm1 + 0.05f, yU + 0.95f, zb), 0.04f, 0.05f);
                mb.beam(P(xm1 + 0.05f, yMB + 0.95f, zf), P(xm1 + 0.05f, y0 + 0.95f, zb), 0.04f, 0.05f);
                mb.beam(P(xm0 - 0.05f, yB + 0.95f, zb), P(xm0 - 0.05f, yMB + 0.95f, zf), 0.04f, 0.05f);
                mb.set(0, M_INT_LIGHT, {255, 240, 208, 255});
                box((xa + xb) * 0.5f - 0.14f, top - 0.08f, (zb + z1) * 0.5f - 0.14f, (xa + xb) * 0.5f + 0.14f, top - 0.005f, (zb + z1) * 0.5f + 0.14f);
                box((xa + xb) * 0.5f - 0.14f, yU - 0.28f, (zb + z1) * 0.5f - 0.14f, (xa + xb) * 0.5f + 0.14f, yU - 0.2f, (zb + z1) * 0.5f + 0.14f);
                box((xa + xb) * 0.5f - 0.14f, y0 - 0.28f, (zb + z1) * 0.5f - 0.14f, (xa + xb) * 0.5f + 0.14f, y0 - 0.2f, (zb + z1) * 0.5f + 0.14f);
                for (float lv : {yB, y0, yU}) {
                    gZones.push_back({xa + 0.28f, xb - 0.28f, zb, z1 - 0.28f, lv, lv, 0, 1});
                    gZones.push_back({L.hw - 0.31f, xa + 0.31f, L.da + 0.17f, L.db - 0.17f, lv, lv, 0, 1});
                }
                for (float lv : {yMB, yMU}) gZones.push_back({xa + 0.28f, xb - 0.28f, z0 + 0.28f, zf, lv, lv, 0, 1});
                // второй этаж: кабинет над гостиной и детская над остальным домом
                {
                    y = yU; ch = L.chU;
                    const HRoom &A = L.up[0], &B = L.up[1];
                    std::vector<Op> oa = {{3, L.da, L.db, 0}, {2, L.ud0, L.ud1, 0}}, ob = {{3, L.ud0, L.ud1, 0}};
                    for (const HouseWin& w : L.wins) if (w.room == 1 && w.side == 0) oa.push_back({0, w.a, w.b, 1});
                    const float bw = B.x1 - B.x0;
                    for (float f : {0.27f, 0.73f}) ob.push_back({0, B.x0 + bw * f - 0.9f, B.x0 + bw * f + 0.9f, 1});
                    const HPaper& pa = HPAPERS[t == 0 ? 0 : t == 1 ? 1 : 3];
                    const HPaper& pb = HPAPERS[t == 0 ? 3 : t == 1 ? 2 : 0];
                    const HFloor& fu = HFLOORS[t == 0 ? 2 : t == 1 ? 1 : 0];
                    room(A.x0, A.z0, A.x1, A.z1, pa.pattern ? M_INT_PAPER : M_INT_WALL, pa.c, fu.mat, fu.c, false, oa);
                    room(B.x0, B.z0, B.x1, B.z1, pb.pattern ? M_INT_PAPER : M_INT_WALL, pb.c, fu.mat, fu.c, false, ob);
                    gZones.push_back({A.x0 + 0.28f, A.x1 - 0.28f, A.z0 + 0.28f, A.z1 - 0.28f, y, y, 0, 1});
                    gZones.push_back({B.x0 + 0.28f, B.x1 - 0.28f, B.z0 + 0.28f, B.z1 - 0.28f, y, y, 0, 1});
                    gZones.push_back({A.x0 - 0.05f - 0.36f, A.x0 - 0.05f + 0.36f, L.ud0 + 0.17f, L.ud1 - 0.17f, y, y, 0, 1});
                }
                // подвал: бетонные стены, котёл с трубами, коробки
                {
                    y = yB; ch = L.chB;
                    const HRoom& C = L.base;
                    room(C.x0, C.z0, C.x1, C.z1, M_INT_WALL, {186, 186, 180, 255}, M_INT_GRANITE, {150, 150, 146, 255}, true, {{3, L.da, L.db, 0}});
                    gZones.push_back({C.x0 + 0.28f, C.x1 - 0.28f, C.z0 + 0.28f, C.z1 - 0.28f, y, y, 0, 1});
                    const HRect& q = L.boiler;
                    mb.set(0, M_INT_FLAT, {236, 236, 232, 255});
                    box(q.x0 + 0.05f, y + 0.25f, q.z0, q.x1 - 0.05f, y + 1.55f, q.z1 - 0.1f);
                    mb.set(0, M_INT_FLAT, {70, 74, 80, 255});
                    box(q.x0 + 0.12f, y, q.z0 + 0.06f, q.x0 + 0.18f, y + 0.25f, q.z0 + 0.12f); box(q.x1 - 0.18f, y, q.z0 + 0.06f, q.x1 - 0.12f, y + 0.25f, q.z0 + 0.12f);
                    box(q.x0 + 0.12f, y, q.z1 - 0.22f, q.x0 + 0.18f, y + 0.25f, q.z1 - 0.16f); box(q.x1 - 0.18f, y, q.z1 - 0.22f, q.x1 - 0.12f, y + 0.25f, q.z1 - 0.16f);
                    box(q.x0 + 0.2f, y + 0.95f, q.z1 - 0.1f, q.x1 - 0.2f, y + 1.25f, q.z1 - 0.085f);                  // панель
                    mb.set(0, M_INT_LIGHT, {120, 230, 140, 255});
                    box(q.x0 + 0.26f, y + 1.14f, q.z1 - 0.085f, q.x0 + 0.30f, y + 1.18f, q.z1 - 0.08f);
                    mb.set(0, M_INT_FLAT, {176, 96, 60, 255});                                                         // медные трубы к потолку и вдоль стены
                    box(q.x0 + 0.15f, y + 1.55f, q.z0 + 0.1f, q.x0 + 0.2f, y + ch - 0.12f, q.z0 + 0.15f); box(q.x1 - 0.2f, y + 1.55f, q.z0 + 0.1f, q.x1 - 0.15f, y + ch - 0.2f, q.z0 + 0.15f);
                    box(C.x0 + 0.3f, y + ch - 0.17f, q.z0 + 0.1f, q.x0 + 0.2f, y + ch - 0.12f, q.z0 + 0.15f);
                    box(q.x1 - 0.2f, y + ch - 0.25f, q.z0 + 0.1f, q.x1 - 0.15f, y + ch - 0.2f, std::min(C.z1 - 1.6f, q.z0 + 3.0f));
                    const HRect& k = L.crates;                                                                          // коробки и ящики
                    static const Color KC[3] = {{186, 150, 104, 255}, {170, 134, 92, 255}, {150, 116, 80, 255}};
                    const float kw = (k.x1 - k.x0) / 3.0f;
                    for (int i = 0; i < 3; i++) for (int j = 0; j < (i == 1 ? 3 : 2); j++) {
                        mb.set(0, M_INT_FLAT, KC[(i + j) % 3]);
                        const float in = 0.03f + 0.04f * j;
                        box(k.x0 + i * kw + in, y + j * 0.42f, k.z0 + 0.12f + in, k.x0 + (i + 1) * kw - in, y + j * 0.42f + 0.41f, k.z1 - in);
                    }
                }
                y = y0; ch = ch0;
            }
            gRoomWindow = true;
        } else {
        // отделка: у своей квартиры - выбранная игроком, иначе - какая досталась от хозяев
        int ei = (int)(&e - gEnts.data());
        if (ei < 0 || ei >= (int)gEnts.size()) ei = gCur;
        const Home& HM = homeOf(ei);
        static const int DEFP[4] = {0, 1, 2, 3};
        const int defPaper[5] = {7, DEFP[(unsigned)e.seed % 4], 6, 11, DEFP[((unsigned)e.seed / 4) % 4]};
        const int defFloor[5] = {1, 0, 2, 3, ((unsigned)e.seed / 3) % 2 ? 1 : 0};
        auto RM = [&](int r, bool lamp, std::initializer_list<Op> ops) {
            const HPaper& pp = HPAPERS[HM.paper[r] >= 0 && HM.paper[r] < NPAPER ? HM.paper[r] : defPaper[r]];
            const HFloor& ff = HFLOORS[HM.floor[r] >= 0 && HM.floor[r] < NFLOOR ? HM.floor[r] : defFloor[r]];
            room(HROOMS[r].x0, HROOMS[r].z0, HROOMS[r].x1, HROOMS[r].z1, pp.pattern ? M_INT_PAPER : M_INT_WALL, pp.c, ff.mat, ff.c, lamp, ops);
        };
        const float dz = ZL + 1.15f;
        // прихожая
        RM(0, true, {{2, dz - 0.45f, dz + 0.45f, 0}, {3, 4.2f, 5.1f, 0}, {0, AX + 0.4f, AX + 1.2f, 0}});
        // шаг 5.43: обувница, вешалка и зеркало - предметы каталога (home.inc: hFixtures), а не коробки в стене
        fbox({226, 226, 220, 255}, 0.03f, 1.05f, 3.72f, 0.05f, 1.17f, 3.80f);                     // выключатель
        fbox({80, 84, 90, 255}, 0.02f, 1.5f, 5.3f, 0.09f, 1.86f, 5.56f);                          // электрощиток
        // комната
        // шаг 5.43: окно в задней стене комнаты есть только там, где за стеной улица. В домах глубже квартиры
        // за этой стеной середина здания - окно смотрело внутрь дома.
        bool backOut = true;
        if (gCity) for (float wx : {AX + 3.4f, AX + 4.2f, AX + 5.0f}) for (float wz : {6.5f, 7.6f}) { Vector3 w = toWorld(wx, 0, wz); if (gCity->insideBuilding(w.x, w.z)) backOut = false; }
        gRoomWindow = backOut;
        if (backOut) RM(1, false, {{2, 4.2f, 5.1f, 0}, {0, AX + 2.0f, AX + 2.9f, 0}, {0, AX + 6.3f, AX + 7.2f, 0}, {1, AX + 3.2f, AX + 5.2f, 1}});
        else RM(1, true, {{2, 4.2f, 5.1f, 0}, {0, AX + 2.0f, AX + 2.9f, 0}, {0, AX + 6.3f, AX + 7.2f, 0}});
        // кухня
        RM(2, true, {{1, AX + 2.0f, AX + 2.9f, 0}, {0, AX + 2.3f, AX + 3.5f, 1}});
        fbox({232, 226, 210, 255}, 4.385f, 0.89f, 0.32f, 4.396f, 1.45f, 2.88f);                   // фартук из плитки (гарнитур - предметы каталога)
        // спальня
        RM(4, false, {{1, AX + 6.3f, AX + 7.2f, 0}, {0, AX + 5.3f, AX + 6.7f, 1}});
        // санузел
        RM(3, true, {{1, AX + 0.4f, AX + 1.2f, 0}});
        fbox({226, 232, 236, 255}, 0.0f, 0.0f, 1.602f, 1.5f, 1.6f, 1.606f);                       // плитка над ванной (сантехника - предметы каталога)
        // где можно ходить (мебель игрока и встроенная проверяются отдельно: homeBlocked)
        gZones.push_back({AX + 0.28f, AX + 1.22f, 3.88f, 5.72f, y, y, 0, gOpenFloor});            // прихожая
        gZones.push_back({AX + 1.22f, AX + 1.88f, 4.35f, 4.95f, y, y, 0, gOpenFloor});            // дверь в комнату
        gZones.push_back({AX + 1.88f, AX + 7.12f, 3.28f, 5.72f, y, y, 0, gOpenFloor});            // комната
        gZones.push_back({AX + 2.17f, AX + 2.73f, 2.62f, 3.28f, y, y, 0, gOpenFloor});            // дверь на кухню
        gZones.push_back({AX + 1.88f, AX + 3.5f, 0.58f, 2.62f, y, y, 0, gOpenFloor});             // кухня
        gZones.push_back({AX + 6.47f, AX + 7.03f, 2.62f, 3.28f, y, y, 0, gOpenFloor});            // дверь в спальню
        gZones.push_back({AX + 4.78f, AX + 7.12f, 0.58f, 2.62f, y, y, 0, gOpenFloor});            // спальня
        gZones.push_back({AX + 0.52f, AX + 1.08f, 3.22f, 3.88f, y, y, 0, gOpenFloor});            // дверь в санузел
        gZones.push_back({AX + 0.62f, AX + 1.22f, 2.58f, 3.22f, y, y, 0, gOpenFloor});            // санузел
        }
    }
    // входной марш: перила вдоль тумбы не нужны; потолок клетки
    mb.set(0, M_INT_FLAT, cCeil);
    if (!house) flat(-HW, 0, HW, ZL, top, false);
    if (gN >= 9) {                                                                  // мусоропровод
        mb.set(0, M_INT_FLAT, {150, 156, 150, 255});
        mb.cyl(F, 0.24f, 1.06f, midY(1), top, 0.19f, 0.19f, 10, 1.0f, false);
        mb.set(0, M_INT_FLAT, {96, 104, 100, 255});
        for (int k = 1; k < gN; k++) box(0.80f, midY(k) + 0.75f, 0.12f, 0.90f, midY(k) + 1.1f, 0.38f);
    }
    rUpload(mb, gMesh);
    gLastDoor = -1; gLastCabin = -1;        // состояние лифта здесь не трогаем: стены перестраиваются и когда игрок едет в кабине
}

void buildDoors() {
    if (!gLift) return;
    if (gLastDoor == gDoor && gLastCabin == gCabin) return;
    gLastDoor = gDoor; gLastCabin = gCabin;
    rFree(gDoorMesh);
    MeshBuilder mb;
    mb.set(0, M_INT_FLAT, {150, 154, 160, 255});
    for (int k = 1; k <= gN; k++) {
        float y = floorY(k), d = k == gCabin ? gDoor : 0.0f, s = 0.45f * d, mid = (LX0 + LX1) * 0.5f;
        mb.box(gF, ZL - 0.075f, y, LX0 - s, ZL - 0.03f, y + 2.05f, mid - s, 1.5f, true);
        mb.box(gF, ZL - 0.075f, y, mid + s, ZL - 0.03f, y + 2.05f, LX1 + s, 1.5f, true);
    }
    rUpload(mb, gDoorMesh);
}

}  // namespace

#include "home_api.inc"
#include "home_guests.inc"

void init(const City* city) {
    gCity = city; gEnts.clear(); gCur = -1;
    if (!city) return;
    std::vector<int> perB(city->buildings.size(), 0);
    for (const Obj& o : city->objs) {
        if (o.type != "entrance" || o.param < 0.5f) continue;
        if (!city->inPlay(o.x, o.z, 10.0f)) continue;
        float c = std::cos(o.ang), s = std::sin(o.ang);
        // здание: точка чуть вглубь от двери
        int bi = -1;
        for (float d : {-1.2f, -2.5f, -0.4f}) {
            float x = o.x + c * d, z = o.z + s * d;
            for (size_t i = 0; i < city->buildings.size() && bi < 0; i++) {
                const Building& b = city->buildings[i];
                if (x < b.minx || x > b.maxx || z < b.minz || z > b.maxz) continue;
                if (pointInPoly(b.poly, x, z)) bi = (int)i;
            }
            if (bi >= 0) break;
        }
        if (bi < 0) continue;
        float ox = 0, oz = 0; bool ok = false;
        for (float d : {2.2f, 3.0f, 3.8f}) {
            ox = o.x + c * d; oz = o.z + s * d;
            if (!city->insideBuilding(ox, oz) && !city->blocked(ox, oz, 0.35f)) { ok = true; break; }
        }
        if (!ok) continue;
        const Building& b = city->buildings[bi];
        gEnts.push_back({o.x, o.z, o.ang, ox, oz, bi, std::max(1, b.levels), perB[bi]++, b.seed * 31 + perB[bi]});
    }
}

int count() { return (int)gEnts.size(); }
bool inside() { return gCur >= 0; }
int entrance() { return gCur; }
bool liftMoving() { return gCur >= 0 && gPhase == L_MOVING; }
int floors() { return gCur >= 0 ? gN : 0; }

int entranceCount() { return (int)gEnts.size(); }
bool entranceSpot(int i, float& x, float& z, float& ox, float& oz) {
    if (i < 0 || i >= (int)gEnts.size()) return false;
    x = gEnts[i].x; z = gEnts[i].z; ox = gEnts[i].ox; oz = gEnts[i].oz;
    return true;
}
bool houseEntrance(int idx) { return isHouse(idx); }
int nearEntrance(Vector3 p, float radius) {
    int best = -1; float bd = radius;
    for (int i = 0; i < homes::count(); i++) {          // шаг 5.55: двери частных домов
        const homes::Home& h = homes::get(i);
        float d = std::hypot(h.x - p.x, h.z - p.z);
        if (d < std::min(bd, 2.3f) && std::fabs(p.y - 1.7f - h.y) < 3.0f) { bd = d; best = HB + i; }
    }
    for (size_t i = 0; i < gEnts.size(); i++) {
        float d = std::hypot(gEnts[i].ox - p.x, gEnts[i].oz - p.z);
        if (d < bd) { bd = d; best = (int)i; }
    }
    return best;
}

void enter(int idx, Vector3& player, float& yaw, float& pitch) {
    if (idx < 0 || (idx >= (int)gEnts.size() && !isHouse(idx))) return;
    gCur = idx;
    gCabin = 1; gPhase = L_IDLE; gDoor = 0; gTarget = 1; gSel = 1; gRiding = false;
    build(entOf(idx));
    buildDoors();
    gFeet = 0;
    player = toWorld(0, EYE, 0.75f);
    if (houseNow()) { gFeet = floorY(1); player = toWorld(gHL.xd, gFeet + EYE, 1.0f); }
    yaw = std::atan2(gF.f.x, -gF.f.z);
    pitch = 0;
    gToastT = 0; gHint = 0;
}

void leave(Vector3& player, float& yaw) {
    if (gCur < 0) return;
    const Ent e = entOf(gCur);
    player = {e.ox, EYE + (houseNow() ? homes::get(gCur - HB).y : 0.0f), e.oz};
    yaw = std::atan2(-gF.f.x, gF.f.z);
    gParty = Party();                   // шаг 5.63: хозяин вышел - гости разошлись
    gCur = -1;
    rFree(gMesh); rFree(gDoorMesh);
}

void move(Vector3& player, float wantX, float wantZ) {
    if (gCur < 0) return;
    float lx, lz, tx, tz;
    toLocal(player, lx, lz);
    toLocal({wantX, 0, wantZ}, tx, tz);
    float dx = tx - lx, dz = tz - lz, len = std::hypot(dx, dz);
    int n = std::max(1, (int)std::ceil(len / 0.08f));
    dx /= n; dz /= n;
    for (int i = 0; i < n; i++) {
        float y;
        bool stuck = homeBlocked(lx, lz);                           // на игрока поставили шкаф: даём выйти
        auto freeAt = [&](float x, float z) { return findFloor(x, z, gFeet, y) && (stuck || !homeBlocked(x, z)) && !houseLvlBlocked(x, z, y); };
        if (freeAt(lx + dx, lz + dz)) { lx += dx; lz += dz; gFeet = y; }
        else if (freeAt(lx + dx, lz)) { lx += dx; gFeet = y; }
        else if (freeAt(lx, lz + dz)) { lz += dz; gFeet = y; }
        else break;
    }
    player = toWorld(lx, gFeet + EYE, lz);
}

void placeAtFloor(int k, Vector3& player, float& yaw) {
    if (gCur < 0) return;
    if (k < 0 && gLift) {               // отладка: в кабине лифта на этаже -k, двери открыты
        k = std::clamp(-k, 1, gN);
        gCabin = k; gSel = k; gTarget = k; gDoor = 1; gPhase = L_OPEN; gTimer = 1e6f;
        gFeet = floorY(k);
        player = toWorld((CX0 + CX1) * 0.5f, gFeet + EYE, CZ0 + 0.4f);
        yaw = std::atan2(gF.f.x, -gF.f.z);
        buildDoors();
        return;
    }
    if (k >= 100) {                     // отладка: в открытой квартире (100 прихожая, 101 комната, 102 кухня, 103 санузел)
        gFeet = floorY(gOpenFloor);
        // 100 прихожая, 101 комната, 102 кухня, 103 санузел, 104 спальня, 105 комната от окна, 106 спальня от окна
        static const float PX[7] = {0.75f, 2.0f, 2.0f, 0.9f, 6.95f, 7.0f, 4.9f}, PZ[7] = {5.5f, 3.4f, 2.55f, 3.1f, 2.55f, 5.6f, 0.7f}, PA[7] = {2.6f, 1.08f, 2.2f, 3.4f, -2.25f, -1.98f, 0.8f};
        int r = std::clamp(k - 100, 0, 6);
        player = toWorld(AX + PX[r], gFeet + EYE, PZ[r]);
        yaw = std::atan2(gF.f.x, -gF.f.z) + PA[r];
        return;
    }
    k = std::clamp(k, 1, gN);
    gFeet = floorY(k);
    player = toWorld(-1.9f, gFeet + EYE, ZL + 1.5f);
    yaw = std::atan2(gF.f.x, -gF.f.z) + 2.2f;
}

bool update(float dt, Vector3& player, float& yaw, bool act, float wheel, int SW, int SH, bool touch) {
    if (gCur < 0) return false;
    float lx, lz;
    toLocal(player, lx, lz);
    int kind = 0, fl = 0; float y = gFeet;
    findFloor(lx, lz, gFeet, y, &kind, &fl);
    bool inCabin = gLift && kind == 1, inDoorway = gLift && kind == 2;
    int myFloor = std::clamp((int)std::lround((gFeet - Y1) / H) + 1, 1, gN);
    gToastT = std::max(0.0f, gToastT - dt);
    if (houseNow() && !gFlatSeen) {
        gFlatSeen = true; gToastT = 5.0f;
        gToast = homeOwned(gCur) ? (touch ? "Вы дома. «Мебель» — каталог, «Свет» — верхний свет, «Гости» — позвать соседей; плита, телевизор, душ и лампы — третья кнопка" : "Вы дома. B — каталог (мебель, отделка, двор), E — переставить, K — свет, G — гости, F — спать, готовить, телевизор, душ, лампы")
                                 : netHomeOf(gCur) ? "Это дом другого игрока: можно осмотреться, купить его нельзя"
                                 : "Дом продаётся вместе с обстановкой. Осмотритесь: купить можно прямо здесь";
    }
    // шаг 5.57: сведения о чужом доме могут прийти по сети уже после входа - подсказка исправляется на ходу
    if (houseNow() && gToastT > 0 && netHomeOf(gCur) && gToast.rfind("Дом продаётся", 0) == 0) gToast = "Это дом другого игрока: можно осмотреться, купить его нельзя";
    if (!houseNow() && lx > AX + 0.3f && !gFlatSeen) {
        gFlatSeen = true; gToastT = 5.0f;
        gToast = homeOwned(gCur) ? (touch ? "Вы дома. «Мебель» — каталог, «Свет» — верхний свет, «Гости» — позвать соседей; плита, телевизор, душ и лампы — третья кнопка" : "Вы дома. B — каталог, E — переставить, K — свет, G — гости, F — спать, готовить, телевизор, душ, лампы") : TextFormat("Квартира %d продаётся: хозяева оставили дверь открытой для показа", gOpenApt);
    }
    // ---- лифт
    if (gLift) {
        switch (gPhase) {
            case L_OPENING: gDoor = std::min(1.0f, gDoor + dt / 0.9f); if (gDoor >= 1.0f) { gPhase = L_OPEN; gTimer = 4.5f; } break;
            case L_OPEN: gTimer -= dt; if (gTimer <= 0 && !inDoorway) gPhase = L_CLOSING; break;
            case L_CLOSING:
                if (inDoorway) { gPhase = L_OPENING; break; }
                gDoor = std::max(0.0f, gDoor - dt / 0.9f);
                if (gDoor <= 0) {
                    if (gTarget != gCabin) { gPhase = L_MOVING; gFrom = gCabin; gMoveT = std::max(1.8f, 1.1f * std::abs(gTarget - gCabin)); gTimer = gMoveT; gRiding = inCabin; }
                    else gPhase = L_IDLE;
                }
                break;
            case L_MOVING:
                gTimer -= dt;
                if (gTimer <= 0) {
                    gTarget = std::clamp(gTarget, 1, gN);
                    if (gRiding) { float dy = floorY(gTarget) - gFeet; gFeet += dy; player.y += dy; myFloor = gTarget; }   // строго на пол этажа назначения
                    gCabin = gTarget; gRiding = false; gPhase = L_OPENING;
                }
                break;
            default: break;
        }
        buildDoors();
    }
    // ---- что под рукой
    gHint = 0; gHintDoor = -1;
    float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    gAct = {SW * 0.5f - 150 * k, SH * 0.70f, 300 * k, (touch ? 52.0f : 38.0f) * k};
    gFloorBtn.clear();
    if (inCabin && gPhase != L_MOVING && gCabin != myFloor) { gCabin = myFloor; gTarget = myFloor; gFrom = myFloor; }
    if (inCabin) {
        gHint = 4;
        if (gPhase != L_MOVING) {
            if (wheel > 0 || IsKeyPressed(KEY_UP)) gSel = std::min(gN, gSel + 1);
            if (wheel < 0 || IsKeyPressed(KEY_DOWN)) gSel = std::max(1, gSel - 1);
        }
        // кнопки этажей
        int cols = gN > 12 ? 6 : (gN > 6 ? 5 : gN);
        int rows = (gN + cols - 1) / cols;
        float bw = 44 * k, bh = 38 * k, gap = 6 * k, x0 = SW * 0.5f - (cols * (bw + gap) - gap) * 0.5f, y0 = gAct.y - rows * (bh + gap) - 8 * k;
        for (int i = 0; i < gN; i++) {
            int r = rows - 1 - i / cols, c = i % cols;
            gFloorBtn.push_back({x0 + c * (bw + gap), y0 + r * (bh + gap), bw, bh});
        }
        int pick = -1;
        if (gPhase != L_MOVING) {
            for (int i = 0; i < gN; i++) if (plat::pressedIn(gFloorBtn[i])) pick = i + 1;
            if (act || plat::pressedIn(gAct)) pick = gSel;
        }
        if (pick > 0) {
            gSel = pick;
            pick = std::clamp(pick, 1, gN);
            if (pick == gCabin) { gTarget = gCabin; if (gPhase == L_IDLE || gPhase == L_CLOSING) gPhase = L_OPENING; }
            else { gTarget = pick; if (gDoor > 0) gPhase = L_CLOSING; else { gPhase = L_MOVING; gFrom = gCabin; gMoveT = std::max(1.8f, 1.1f * std::abs(gTarget - gCabin)); gTimer = gMoveT; gRiding = true; } }
        }
        return false;
    }
    if (houseNow() ? (lz < 1.3f && std::fabs(lx - gHL.xd) < 0.85f && houseLevelNow() == 0) : (gFeet < 0.3f && lz < 1.0f)) gHint = 1;
    else {
        float best = 1.35f;
        for (size_t i = 0; i < gDoors.size(); i++) {
            if (std::fabs(gDoors[i].y - gFeet) > 0.3f) continue;
            float d = std::hypot(gDoors[i].x - lx, gDoors[i].z - lz);
            if (d < best) { best = d; gHint = 2; gHintDoor = (int)i; }
        }
        if (gLift && std::fabs(floorY(myFloor) - gFeet) < 0.3f && std::hypot((LX0 + LX1) * 0.5f - lx, ZL + 0.3f - lz) < 1.25f && !(gCabin == myFloor && gDoor > 0.05f) && gPhase != L_MOVING) gHint = 3;
    }
    bool go = act || (gHint && plat::pressedIn(gAct));
    if (!go) return false;
    if (gHint == 1) { leave(player, yaw); return true; }
    if (gHint == 2) {
        static const char* SAY[] = {"Никто не открывает", "— Кто там? — …Мы ничего не покупаем!", "За дверью тихо", "Слышно телевизор, но к двери никто не подходит", "— Не туда попали!", "Закрыто"};
        gKnock = gKnock * 1103515245u + 12345u + (unsigned)gDoors[gHintDoor].apt;
        gToast = TextFormat("Квартира %d. %s", gDoors[gHintDoor].apt, SAY[(gKnock >> 16) % 6]);
        gToastT = 3.2f;
    }
    if (gHint == 3) {
        if (gCabin == myFloor) gPhase = L_OPENING;
        else if (gPhase == L_IDLE) { gTarget = myFloor; gPhase = L_MOVING; gFrom = gCabin; gMoveT = std::max(1.8f, 1.1f * std::abs(gTarget - gCabin)); gTimer = gMoveT; gRiding = false; }
    }
    return false;
}

void collect(std::vector<const std::vector<DynChunk>*>& dyn) {
    if (gCur < 0) return;
    dyn.push_back(&gMesh);
    dyn.push_back(&gDoorMesh);
}

Rectangle actRect() { return gCur >= 0 && gHint ? gAct : Rectangle{0, 0, 0, 0}; }

bool uiHit(Vector2 p) {
    if (gCur < 0) return false;
    if (gHint && CheckCollisionPointRec(p, gAct)) return true;
    for (const Rectangle& r : gFloorBtn) if (CheckCollisionPointRec(p, r)) return true;
    for (const Rectangle& r : hUi) if (CheckCollisionPointRec(p, r)) return true;
    return false;
}

void drawUI(const Matrix& vp, Vector3 cam, int SW, int SH, bool touch) {
    if (gCur < 0) return;
    float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    auto proj = [&](Vector3 w, Vector2& out) {
        float x = vp.m0 * w.x + vp.m4 * w.y + vp.m8 * w.z + vp.m12;
        float y = vp.m1 * w.x + vp.m5 * w.y + vp.m9 * w.z + vp.m13;
        float ww = vp.m3 * w.x + vp.m7 * w.y + vp.m11 * w.z + vp.m15;
        if (ww < 0.25f) return false;
        out = {(x / ww * 0.5f + 0.5f) * SW, (1 - (y / ww * 0.5f + 0.5f)) * SH};
        return out.x > -60 && out.x < SW + 60 && out.y > -40 && out.y < SH + 40;
    };
    float feetY = cam.y - EYE - gF.o.y;
    // номера квартир и этажей: только на своей площадке
    float clx, clz;
    toLocal(cam, clx, clz);
    const bool camFlat = houseNow() || clx > LW + 0.06f, camCabin = gLift && clz < ZL - 0.2f && clx > CX0 && !camFlat;
    for (const Mark& m : gMarks) {
        if (camFlat) break;
        if (camCabin && !(gDoor > 0.5f && m.z > ZB - 0.3f && m.x > 0)) continue;
        float base = m.kind == 0 ? m.y - 1.72f : m.kind == 2 ? m.y - 2.22f : m.y - 1.9f;
        if (std::fabs(base - feetY) > 0.9f) continue;
        Vector3 w = toWorld(m.x, m.y, m.z);
        float d = Vector3Distance(w, cam);
        Vector2 sp;
        if (d > 7.5f || !proj(w, sp)) continue;
        float fs = std::clamp((m.kind == 0 ? 30.0f : 38.0f) * 3.0f / std::max(1.5f, d), 10.0f, 34.0f) * k;
        if (m.kind != 1) {
            Vector2 ms = uiMeasure(m.text.c_str(), fs, true);
            DrawRectangleRounded({sp.x - ms.x * 0.5f - 5 * k, sp.y - ms.y * 0.5f - 2 * k, ms.x + 10 * k, ms.y + 4 * k}, 0.3f, 4, {196, 180, 120, 235});
            uiTextC(m.text.c_str(), sp.x, sp.y, fs, {40, 34, 24, 255}, true);
        } else uiTextC(m.text.c_str(), sp.x, sp.y, fs, {150, 46, 40, 235}, true);
    }
    // табло над дверью лифта
    if (gLift) {
        int shown = gCabin;
        if (gPhase == L_MOVING && gMoveT > 0) shown = (int)std::lround(gFrom + (gTarget - gFrom) * std::clamp(1.0f - gTimer / gMoveT, 0.0f, 1.0f));
        int myFloor = std::clamp((int)std::lround((feetY - Y1) / H) + 1, 1, gN);
        const char* arrow = gPhase == L_MOVING ? (gTarget > gFrom ? " ▲" : " ▼") : "";
        for (int side = 0; side < 2; side++) {
            Vector3 w = toWorld((LX0 + LX1) * 0.5f, floorY(myFloor) + 2.18f, side == 0 ? ZL + 0.04f : CZ1 - 0.02f);
            Vector2 sp;
            float d = Vector3Distance(w, cam);
            float lx, lz; toLocal(cam, lx, lz);
            bool camIn = lz < ZL - 0.2f && lx > CX0;
            if ((side == 1) != camIn) continue;
            if (std::fabs(floorY(myFloor) - feetY) > 0.4f || d > 7.0f || !proj(w, sp)) continue;
            float fs = std::clamp(46.0f / std::max(1.2f, d), 11.0f, 26.0f) * k;
            std::string t = TextFormat("%d%s", shown, arrow);
            Vector2 ms = uiMeasure(t.c_str(), fs, true);
            ui::pill({sp.x - ms.x * 0.5f - 6 * k, sp.y - ms.y * 0.5f - 2 * k, ms.x + 12 * k, ms.y + 4 * k}, {20, 20, 22, 240});
            uiTextC(t.c_str(), sp.x, sp.y, fs, {255, 120, 60, 255}, true);
        }
    }
    // подсказка и кнопка действия
    const char* label = nullptr;
    std::string tmp;
    if (gHint == 1) label = touch ? "Выйти на улицу" : "E — выйти на улицу";
    else if (gHint == 2) label = touch ? "Постучать" : "E — постучать";
    else if (gHint == 3) label = touch ? "Вызвать лифт" : "E — вызвать лифт";
    else if (gHint == 4) {
        if (gPhase == L_MOVING) tmp = "Лифт едет…";
        else if (gSel == gCabin) tmp = touch ? "Выберите этаж" : "Колесо мыши или ↑ ↓ — этаж · E — открыть двери";
        else tmp = touch ? TextFormat("Ехать на %d этаж", gSel) : TextFormat("E — ехать на %d этаж (колесо или ↑ ↓ — выбрать)", gSel);
        label = tmp.c_str();
        for (int i = 0; i < (int)gFloorBtn.size(); i++) {
            Rectangle r = gFloorBtn[i];
            bool cur = i + 1 == gCabin, sel = i + 1 == gSel;
            DrawRectangleRounded(r, 0.3f, 6, sel ? Color{210, 130, 40, 240} : Color{16, 18, 24, 205});
            if (cur) DrawRectangleRoundedLines(r, 0.3f, 6, {255, 230, 170, 255});
            uiTextC(TextFormat("%d", i + 1), r.x + r.width * 0.5f, r.y + r.height * 0.5f, 16 * k, WHITE, true);
        }
    }
    if (label) {
        Vector2 ms = uiMeasure(label, 15 * k, true);
        Rectangle r = gAct;
        if (ms.x + 30 * k > r.width) { r.x = SW * 0.5f - (ms.x + 30 * k) * 0.5f; r.width = ms.x + 30 * k; }
        ui::pill(r, {12, 16, 24, 205});
        DrawRectangleRoundedLines(r, 0.35f, 6, {255, 255, 255, 60});
        uiTextC(label, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 15 * k, WHITE, true);
    }
    if (gToastT > 0) {
        float a = std::min(1.0f, gToastT * 2.0f);
        Vector2 ms = uiMeasure(gToast.c_str(), 15 * k, true);
        DrawRectangleRounded({SW * 0.5f - ms.x * 0.5f - 14 * k, SH * 0.84f, ms.x + 28 * k, 30 * k}, 0.4f, 6, Fade({12, 16, 24, 255}, 0.8f * a));
        uiTextC(gToast.c_str(), SW * 0.5f, SH * 0.84f + 15 * k, 15 * k, Fade({255, 236, 190, 255}, a), true);
    }
    // этаж - маленькой строкой сверху по центру
    {
        int myFloor = std::clamp((int)std::lround((feetY - Y1) / H) + 1, 1, gN);
        std::string t = houseNow() ? (homeOwned(gCur) ? TextFormat("%s · ваш дом · %s", homes::get(gCur - HB).title.c_str(), houseWhere(clx))
                                                      : TextFormat("%s · продаётся · %s ₽", homes::get(gCur - HB).title.c_str(), fmtMoney(homes::get(gCur - HB).price)))
                      : camFlat ? (homeOwned(gCur) ? TextFormat("Квартира %d · ваша", gOpenApt) : TextFormat("Квартира %d · продаётся · %s ₽", gOpenApt, fmtMoney(flatPrice(gEnts[gCur])))) : feetY < 0.5f ? TextFormat("Подъезд · %d этажей", gN) : TextFormat("Подъезд · этаж %d из %d", myFloor, gN);
        if (netHomeOf(gCur) && (houseNow() || camFlat)) t = houseNow() ? homes::get(gCur - HB).title + " · дом игрока " + gNetHomes[gCur].name : std::string(TextFormat("Квартира %d · игрока ", gOpenApt)) + gNetHomes[gCur].name;      // шаг 5.57
        Vector2 ms = uiMeasure(t.c_str(), 13 * k, true);
        const float ty = houseNow() && (gHL.zone == 1 || gHL.zone == 2) ? 8 + 34 * k : 8;      // в Берлине и Пекине сверху по центру висит строка «Домой»
        ui::pill({SW * 0.5f - ms.x * 0.5f - 12 * k, ty, ms.x + 24 * k, 26 * k}, {10, 14, 20, 150});
        uiTextC(t.c_str(), SW * 0.5f, ty + 13 * k, 13 * k, {236, 240, 246, 255}, true);
    }
    homeDraw(SW, SH, touch);
}

bool selfTest(int every) {
    int tested = 0, bad = 0, lifts = 0, maxN = 0;
    gNoHomeCollide = true;
    auto walkTo = [&](Vector3& p, float tx, float tz) {
        for (int i = 0; i < 4000; i++) {
            float lx, lz; toLocal(p, lx, lz);
            float dx = tx - lx, dz = tz - lz, d = std::hypot(dx, dz);
            if (d < 0.06f) return true;
            float s = std::min(0.07f, d);
            Vector3 w = toWorld(lx + dx / d * s, 0, lz + dz / d * s);
            Vector3 before = p;
            move(p, w.x, w.z);
            if (Vector3Distance(before, p) < 1e-4f) return false;
        }
        return false;
    };
    for (int e = 0; e < (int)gEnts.size(); e += std::max(1, every)) {
        Vector3 p; float yaw = 0, pitch = 0;
        enter(e, p, yaw, pitch);
        bool ok = true;
        std::string why;
        ok = ok && walkTo(p, -0.7f, 0.9f) && walkTo(p, -0.7f, ZL + 0.14f);
        if (!ok || std::fabs(gFeet - floorY(1)) > 0.02f) { ok = false; why = "entry flight"; }
        for (int k = 1; k < gN && ok; k++) {
            ok = walkTo(p, 0.7f, ZL + 0.14f) && walkTo(p, 0.7f, ZM - 0.3f) && walkTo(p, -0.7f, ZM - 0.3f) && walkTo(p, -0.7f, ZL + 0.14f);
            if (!ok || std::fabs(gFeet - floorY(k + 1)) > 0.02f) { ok = false; why = TextFormat("flight %d feet=%.2f", k, gFeet); }
        }
        // стены: с площадки нельзя выйти наружу
        if (ok) {
            walkTo(p, 0, ZL + 1.1f);
            Vector3 q = p; walkTo(q, -9.0f, ZL + 1.1f);
            float lx, lz; toLocal(q, lx, lz);
            if (lx < -LW + 0.2f) { ok = false; why = "wall leak"; }
            q = p; walkTo(q, 2.2f, ZL - 1.0f); toLocal(q, lx, lz);
            if (gLift && lz < ZL - 0.2f) { ok = false; why = "closed lift leak"; }
            float keep = gFeet;
            gFeet = keep;
        }
        if (ok) {                                                                   // открытая квартира: все четыре помещения
            gFeet = floorY(gOpenFloor);
            p = toWorld(0, gFeet + EYE, ZL + 1.15f);
            const float dz = ZL + 1.15f;
            ok = walkTo(p, LW - 0.4f, dz) && walkTo(p, AX + 0.75f, dz) && walkTo(p, AX + 0.75f, 4.65f) && walkTo(p, AX + 2.45f, 4.65f) && walkTo(p, AX + 2.45f, 2.0f)
                 && walkTo(p, AX + 2.45f, 4.65f) && walkTo(p, AX + 6.75f, 4.65f) && walkTo(p, AX + 6.75f, 1.2f) && walkTo(p, AX + 5.0f, 1.2f) && walkTo(p, AX + 6.75f, 1.2f)
                 && walkTo(p, AX + 6.75f, 4.65f) && walkTo(p, AX + 2.45f, 4.65f) && walkTo(p, AX + 0.8f, 4.65f) && walkTo(p, AX + 0.8f, 2.9f) && walkTo(p, AX + 0.8f, 4.65f) && walkTo(p, AX + 0.75f, dz) && walkTo(p, 0, dz);
            if (!ok) why = "open flat";
            walkTo(p, 0, ZL + 0.5f);
            Vector3 q = p; walkTo(q, LW + 2.0f, ZL + 0.5f);                          // мимо двери в квартиру не попасть
            float lx, lz; toLocal(q, lx, lz);
            if (ok && lx > LW - 0.2f) { ok = false; why = "flat wall leak"; }
        }
        if (ok && gLift) {
            lifts++;
            gFeet = floorY(gN);
            p = toWorld(0, gFeet + EYE, ZL + 1.1f);
            ok = walkTo(p, 2.2f, ZL + 0.7f);
            update(0.05f, p, yaw, true, 0, 1280, 720, false);                  // вызвать
            for (int i = 0; i < 1500 && !(gPhase == L_OPEN && gCabin == gN); i++) update(0.05f, p, yaw, false, 0, 1280, 720, false);
            if (!(gPhase == L_OPEN && gCabin == gN)) { ok = false; why = "lift did not come"; }
            ok = ok && walkTo(p, 2.2f, ZL - 0.8f);
            if (!ok && why.empty()) why = "cannot enter cabin";
            gSel = 1;
            update(0.05f, p, yaw, true, 0, 1280, 720, false);                  // ехать на первый
            for (int i = 0; i < 3000 && !(gPhase == L_OPEN && gCabin == 1); i++) update(0.05f, p, yaw, false, 0, 1280, 720, false);
            if (ok && (gCabin != 1 || std::fabs(gFeet - floorY(1)) > 0.02f || std::fabs(p.y - (floorY(1) + EYE)) > 0.02f)) { ok = false; why = TextFormat("ride cabin=%d feet=%.2f", gCabin, gFeet); }
            ok = ok && walkTo(p, 2.2f, ZL + 0.7f);
            if (!ok && why.empty()) why = "cannot leave cabin";
        } else if (ok) {
            gFeet = floorY(1);
            p = toWorld(0, gFeet + EYE, ZL + 1.1f);
        }
        if (ok) {
            ok = walkTo(p, -0.7f, ZL + 0.14f) && walkTo(p, -0.7f, ZM - 0.3f) && walkTo(p, 0, 0.7f);
            if (!ok || gFeet > 0.02f) { ok = false; why = "way down"; }
            bool left = ok && update(0.05f, p, yaw, true, 0, 1280, 720, false);
            if (ok && !left) { ok = false; why = "exit"; }
        }
        if (inside()) { Vector3 t; float ty; leave(t, ty); }
        tested++; maxN = std::max(maxN, gN);
        if (!ok) { bad++; if (bad <= 5) printf("HALLTEST entrance %d levels=%d FAIL: %s\n", e, gEnts[e].levels, why.c_str()); }
    }
    gNoHomeCollide = false;
    {   // шаг 5.43: сколько квартир осталось с окном в задней стене комнаты (за ним должна быть улица)
        int win = 0, deep = 0;
        for (int e = 0; e < (int)gEnts.size(); e += std::max(1, every)) { gCur = e; build(gEnts[e]); if (gRoomWindow) win++; else deep++; }
        gCur = -1;
        printf("HALLTEST room_window outside=%d walled_up=%d\n", win, deep);
    }
    printf("HALLTEST entrances=%d tested=%d with_lift=%d max_floors=%d failed=%d result=%s\n", (int)gEnts.size(), tested, lifts, maxN, bad, bad == 0 && tested > 0 ? "PASS" : "FAIL");
    return bad == 0;
}

// шаг 5.62: вырез мира для дома с лестницей. cutY - не выше пола первого этажа (иначе со второго этажа видна изнанка настоящей крыши),
// hole - прямоугольник лестничной клетки (середина x, z в мире; полуразмеры вдоль стены с дверью и вглубь): в нём мир не рисуется вовсе,
// иначе в пролёте вниз вместо ступеней видна земля.
bool houseCut(float& cutY, float hole[4]) {
    if (!houseNow() || !gHL.st) return false;
    cutY = gF.o.y + std::min(gFeet, floorY(gOpenFloor)) - 0.04f;
    const Vector3 c = toWorld((gHL.sx0 + gHL.sx1) * 0.5f, 0, (gHL.sz0 + gHL.sz1) * 0.5f);
    hole[0] = c.x; hole[1] = c.z; hole[2] = (gHL.sx1 - gHL.sx0) * 0.5f + 0.1f; hole[3] = (gHL.sz1 - gHL.sz0) * 0.5f + 0.1f;
    return true;
}

// шаг 5.62, STAIRTEST: в каждом доме из гостиной пешком (теми же шагами, что и игрок) можно подняться на второй этаж,
// пройти в обе его комнаты, спуститься в подвал и вернуться; сквозь мебель наверху и в подвале пройти нельзя
bool houseStairTest() {
    int bad = 0, total = homes::count(), okUp = 0, okDown = 0; std::string why;
    const int keepCur = gCur;
    for (int i = 0; i < total; i++) {
        Vector3 p; float yaw, pitch;
        enter(HB + i, p, yaw, pitch);
        const HouseLay& L = gHL;
        if (!L.st) { bad++; why += " nostairs"; float yw; leave(p, yw); continue; }
        const float g = floorY(gOpenFloor);
        float lx = L.hw - 0.45f, lz = (L.da + L.db) * 0.5f;
        gFeet = g;
        auto go = [&](float tx, float tz) {                       // идём к точке по прямой шагами по 8 см, как hall::move
            for (int it = 0; it < 400; it++) {
                const float dx = tx - lx, dz = tz - lz, len = std::hypot(dx, dz);
                if (len < 0.05f) return true;
                const float sx = dx / len * std::min(len, 0.08f), sz = dz / len * std::min(len, 0.08f);
                float y;
                if (!findFloor(lx + sx, lz + sz, gFeet, y) || houseLvlBlocked(lx + sx, lz + sz, y) || (std::fabs(y - g) < 0.15f && homeBlocked(lx + sx, lz + sz))) return false;
                lx += sx; lz += sz; gFeet = y;
            }
            return false;
        };
        const float xA = (L.sx0 + L.sxm0) * 0.5f, xB = (L.sxm1 + L.sx1) * 0.5f, zL = (L.szb + L.sz1) * 0.5f - 0.1f, zH = (L.sz0 + 0.28f + L.szf) * 0.5f, zd = (L.da + L.db) * 0.5f;
        bool a = go(xA, zd) && go(xA, zL) && go(xA, zH) && go(xB, zH) && go(xB, zL);                    // гостиная - клетка - два марша вверх
        a = a && std::fabs(gFeet - (g + L.hU)) < 0.02f;
        a = a && go(xA, zd) && go(L.hw - 0.5f, zd) && std::fabs(gFeet - (g + L.hU)) < 0.02f;            // в кабинет
        const float ux = L.up[0].x0 - 0.05f, uz = (L.ud0 + L.ud1) * 0.5f;
        a = a && go(L.hw - 0.75f, zd) && go(L.hw - 0.75f, L.da - 0.5f);
        bool b2 = a && go(ux + 0.9f, L.da - 0.5f) && go(ux + 0.9f, uz) && go(ux - 0.7f, uz);            // через кабинет в детскую
        if (a) okUp++; else { bad++; why += TextFormat(" up%d(%.1f,%.1f,%.2f)", i, lx, lz, gFeet - g); }
        if (a && !b2) { bad++; why += TextFormat(" kids%d(%.1f,%.1f)", i, lx, lz); }
        if (a) { float y; if (!L.blk[0].empty() && (!findFloor((L.blk[0][0].x0 + L.blk[0][0].x1) * 0.5f, (L.blk[0][0].z0 + L.blk[0][0].z1) * 0.5f, gFeet, y) || !houseLvlBlocked((L.blk[0][0].x0 + L.blk[0][0].x1) * 0.5f, (L.blk[0][0].z0 + L.blk[0][0].z1) * 0.5f, y))) { bad++; why += " ghostdesk"; } }
        // вниз: с площадки первого этажа по маршу B, поворот, марш A, подвал
        lx = xB; lz = zL; gFeet = g;
        bool c = go(xB, zH) && go(xA, zH) && go(xA, zL) && std::fabs(gFeet - (g - L.hB)) < 0.02f && go(xA, zd) && go(L.hw - 0.6f, zd) && go(L.hw - 1.2f, zd - 0.6f);
        c = c && std::fabs(gFeet - (g - L.hB)) < 0.02f;
        if (c) { float y; const HRect& q = L.boiler; if (!findFloor((q.x0 + q.x1) * 0.5f, (q.z0 + q.z1) * 0.5f, gFeet, y) || !houseLvlBlocked((q.x0 + q.x1) * 0.5f, (q.z0 + q.z1) * 0.5f, y)) { bad++; why += " ghostboiler"; } }
        // и обратно на первый этаж
        c = c && go(L.hw - 0.6f, zd) && go(xA, zd) && go(xA, zL) && go(xA, zH) && go(xB, zH) && go(xB, zL) && std::fabs(gFeet - g) < 0.02f && go(xA, zd) && go(L.hw - 0.45f, zd);
        if (c) okDown++; else { bad++; why += TextFormat(" down%d(%.1f,%.1f,%.2f)", i, lx, lz, gFeet - g); }
        if (houseLevelNow() != 0) { bad++; why += " level"; }
        printf("STAIRTEST home %d: клетка %.1fx%.1f м, вверх %.2f м, вниз %.2f м, марш %.2f м, мебели наверху и в подвале %d\n", i, L.sx1 - L.sx0, L.sz1 - L.sz0, L.hU, L.hB, L.szb - L.szf, (int)L.fix.size());
        gFeet = g;
        float yw; leave(p, yw);
    }
    gCur = keepCur;
    printf("STAIRTEST homes=%d up=%d/%d down=%d/%d bad=%d%s %s\n", total, okUp, total, okDown, total, bad, why.c_str(), bad == 0 && total > 0 ? "PASS" : "FAIL");
    fflush(stdout);
    return bad == 0 && total > 0;
}

// шаг 5.55, HOUSETEST: в каждом доме из прихожей можно дойти до всех пяти комнат, мебель прежних хозяев не стоит
// друг в друге и в проходах, всё помещается в свои комнаты
bool houseSelfTest() {
    int bad = 0, rooms = 0, items = 0, clash = 0, outside = 0, total = homes::count();
    const int keepCur = gCur;
    for (int i = 0; i < total; i++) {
        Vector3 p; float yaw, pitch;
        enter(HB + i, p, yaw, pitch);
        const Home& H = homeOf(gCur);
        const HouseLay& L = gHL;
        // обход в ширину по сетке 10 см
        const float X0 = -L.hw - 0.5f, Z0 = 0.0f, ST = 0.1f;
        const int NX = (int)((L.W + 1.0f) / ST) + 1, NZ = (int)((L.D + 1.0f) / ST) + 1;
        std::vector<char> seen((size_t)NX * NZ, 0);
        std::vector<int> q;
        auto ok = [&](int ix, int iz) { float y; const float x = X0 + ix * ST, z = Z0 + iz * ST; return findFloor(x, z, gFeet, y) && !homeBlocked(x, z); };
        const int sx = (int)std::lround((L.xd - X0) / ST), sz = (int)std::lround((1.0f - Z0) / ST);
        if (ok(sx, sz)) { seen[(size_t)sz * NX + sx] = 1; q.push_back(sz * NX + sx); }
        for (size_t h = 0; h < q.size(); h++) {
            const int ix = q[h] % NX, iz = q[h] / NX;
            static const int DX[4] = {1, -1, 0, 0}, DZ[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; k++) {
                const int nx = ix + DX[k], nz = iz + DZ[k];
                if (nx < 0 || nz < 0 || nx >= NX || nz >= NZ || seen[(size_t)nz * NX + nx] || !ok(nx, nz)) continue;
                seen[(size_t)nz * NX + nx] = 1; q.push_back(nz * NX + nx);
            }
        }
        int got = 0;
        for (int r = 0; r < 5; r++) {
            const HRoom& R = L.rooms[r];
            int n = 0;
            for (int iz = 0; iz < NZ; iz++) for (int ix = 0; ix < NX; ix++) {
                const float x = X0 + ix * ST, z = Z0 + iz * ST;
                if (seen[(size_t)iz * NX + ix] && x > R.x0 && x < R.x1 && z > R.z0 && z < R.z1) n++;
            }
            if (n * ST * ST > 0.8f) got++;
            else printf("HOUSETEST home %d: комната «%s» недоступна (%.1f м²)\n", i, R.name, n * ST * ST);
        }
        rooms += got;
        if (got != 5) bad++;
        // мебель: в своей комнате, не в проходе, не друг в друге
        for (const HItem& a : H.items) {
            items++;
            const ItemDef& d = gShop->defs[a.def];
            HBox b = hBox(a);
            float ex, ez; hExtent(b, ex, ez);
            bool in = false;
            for (int r = 0; r < 5; r++) { const HRoom& R = L.rooms[r]; if (b.cx - ex > R.x0 - 0.03f && b.cx + ex < R.x1 + 0.03f && b.cz - ez > R.z0 - 0.03f && b.cz + ez < R.z1 + 0.03f) in = true; }
            if (!in) { outside++; printf("HOUSETEST home %d: %s не помещается в комнату (%.2f, %.2f)\n", i, d.id.c_str(), a.x, a.z); }
            if (!hSolid(a)) continue;
            for (const HRect& kq : gKeep) if (hOverlap(b, hRectBox(kq))) { clash++; printf("HOUSETEST home %d: %s стоит в проходе (%.2f, %.2f)\n", i, d.id.c_str(), a.x, a.z); break; }
            for (const HItem& o : H.items) if (o.id > a.id && hSolid(o) && hOverlap(b, hBox(o))) { clash++; printf("HOUSETEST home %d: %s и %s пересекаются\n", i, d.id.c_str(), gShop->defs[o.def].id.c_str()); }
        }
        printf("HOUSETEST home %d: tier=%d plan=%d %.1fx%.1f ch=%.1f items=%d fire=%d\n", i, L.tier, L.type, L.W, L.D, L.ch, (int)H.items.size(), L.fire);
        float yw; leave(p, yw);
    }
    gCur = keepCur;
    if (clash || outside) bad++;
    printf("HOUSETEST homes=%d rooms=%d/%d items=%d clash=%d outside=%d %s\n", total, rooms, total * 5, items, clash, outside, bad == 0 && total > 0 ? "PASS" : "FAIL");
    fflush(stdout);
    return bad == 0 && total > 0;
}

}  // namespace hall
