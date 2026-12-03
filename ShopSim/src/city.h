// ShopSim - данные города (читаются из assets/city.txt, карта хранится в игре и правится tools/edit_map.py)
#pragma once
#include <string>
#include <vector>
#include <cmath>

struct V2 { float x, z; };

struct Poly {
    std::vector<std::vector<V2>> rings;   // [0] внешний контур, дальше - дыры (дворы-колодцы)
};

struct Building {
    int kind = 0;      // 0 панель, 1 красный кирпич, 2 белый кирпич, 3 коммерческое, 4 общественное,
                       // 5 гараж, 6 служебное, 7 современная высотка, 8 павильон / киоск
    int levels = 1;
    float h = 0;       // высота с карты (0 = посчитать из этажей)
    int seed = 0;
    Poly poly;
    float minx, minz, maxx, maxz;
    float height = 0;  // итоговая высота крыши
    int model = 0;     // шаг 5.20: дом стоит готовой 3D-моделью (число секций), 0 = строится стенами как раньше
};

// шаг 5.20: секция дома-модели (assets/models/bld_<этажей>.ssm): точка подъезда на фасаде, направление наружу, растяжение
struct BModel { int building = -1, levels = 9, variant = 0; float x = 0, z = 0, ang = 0, sDepth = 1, sLen = 1; };

struct Road {
    int cls = 0;       // 0 магистраль, 1 secondary, 2 tertiary, 3 жилая улица, 4 дворовый проезд,
                       // 5 пешеходная, 6 тротуар, 7 тропинка, 8 лестница, 10 трамвай
    float w = 4;
    int lanes = 0, oneway = 0, dirt = 0;
    std::vector<V2> pts;
    std::string name;
};

struct Marking { int type = 0; std::vector<V2> pts; };       // 0 прерывистая, 1 сплошная, 2 двойная сплошная
struct Area { int type = 0, sport = 0; Poly poly; };
struct Fence { int kind = 0; float h = 2; std::vector<V2> pts; int tint = 0; };   // kind: 0 прутья, 1 бетон ПО-2, 2 сетка, 3 дворовый заборчик, 4 профлист
// шаг 5.8: ряд парковочных мест. o - угол ряда, along - вдоль ряда, deep - вглубь места (от проезда); n мест bw x bd метров.
// pad = «карман» у дворового проезда (под него кладётся асфальт), иначе ряд на стоянке
struct ParkRow { V2 o{0, 0}, along{1, 0}, deep{0, 1}; int n = 0; bool pad = false; float bw = 2.5f, bd = 5.0f; };
struct Obj { std::string type; float x = 0, z = 0, ang = 0, param = 0; int gen = 0; };
struct Poi { std::string kind; float x = 0, z = 0; std::string name; };
struct Sign { float x = 0, z = 0, ang = 0; int lv = 1; std::string text; float y = 0, h = 0; };   // y = высота центра, h = высота (0 = по умолчанию)

// Помещение, которое можно снять или купить (строка U в city.txt)
struct Premise {
    std::string type;          // kiosk, pavilion, store, building, unit, mall
    std::string title, addr;
    int building = -1;         // индекс здания, в котором находится
    float ceil = 2.7f;         // высота потолка, м
    int rent = 0, price = 0;   // руб/мес, руб
    int traffic = 0;           // проходимость 0..100
    int doorEdge = 0;          // номер стены со входом
    float doorT = 0.5f;        // положение входа вдоль стены 0..1
    std::vector<V2> pts;       // контур (мировые координаты)
    std::vector<int> ext;      // 1 = стена выходит на улицу (можно делать окна)
    float area = 0;
    V2 door{0, 0};             // точка входа на фасаде
    V2 n{1, 0};                // наружная нормаль стены со входом
};

// шаг 5.36: баланс цен. Цены и аренда помещений в картах записаны «как в жизни»; в игре покупка стоит десятую часть,
// аренда - половину: на торговый центр теперь копят десятки часов игры, а не год.
inline void econScale(Premise& p) {
    p.price = (int)((long long)p.price / 10 / 10000 * 10000);
    if (p.price < 60000) p.price = 60000;
    p.rent = p.rent / 2 / 100 * 100;
}

struct City {
    std::string name;
    double lat0 = 0, lon0 = 0;
    float minx = 0, minz = 0, maxx = 0, maxz = 0;
    // игровая зона (строка PLAY): ближе к краю карты игрока не пускаем - там город обрывается
    float px0 = 0, pz0 = 0, px1 = 0, pz1 = 0;
    bool inPlay(float x, float z, float m = 0) const { return x >= px0 + m && x <= px1 - m && z >= pz0 + m && z <= pz1 - m; }
    std::vector<Building> buildings;
    std::vector<Road> roads;
    std::vector<Marking> markings;
    std::vector<Area> areas;
    std::vector<Fence> fences;
    std::vector<Obj> objs;
    std::vector<BModel> bmodels;      // шаг 5.20
    bool useBuildingModels = false;   // шаг 5.21: дома из готовых моделей выключены (ключ --bmodels и файлы bld_*.ssm)
    void planBuildingModels();        // какие дома ставятся моделями; подъезды сдвигаются к подъездам модели
    std::vector<Poi> pois;
    std::vector<Sign> signs;
    std::vector<Premise> premises;

    // сетка для быстрых проверок столкновений со зданиями
    float gridCell = 40.0f;
    int gw = 0, gh = 0;
    std::vector<std::vector<int>> grid;

    bool load(const char* path);
    void buildGrid();
    bool insideBuilding(float x, float z) const;
    // шаг 5.35: река (вода ниже набережной), мосты там, где её пересекают улицы и дорожки, и вырезы в земле под русло
    struct BridgeSeg { V2 a, b; float hw; int cls; };
    std::vector<Poly> rivers;
    std::vector<BridgeSeg> bridges;
    std::vector<V2> groundHoles;
    std::vector<Poly> groundPolys;
    float rvx0 = 1e9f, rvz0 = 1e9f, rvx1 = -1e9f, rvz1 = -1e9f;
    bool onRiver(float x, float z) const;
    bool onBridge(float x, float z, float extra = 0) const;
    void buildBridges();
    bool blocked(float x, float z, float radius) const;
    // шаг 5.26: «хитбоксы» уличных предметов - деревья, кусты, скамейки, урны, фонари, площадки, гаражи-ракушки...
    // Прямоугольник в осях предмета (f - вдоль угла, r - поперёк) либо круг (rad > 0). Стены и заборы - отдельно, в blocked().
    struct Col { float x = 0, z = 0, c = 1, s = 0, f0 = 0, f1 = 0, r0 = 0, r1 = 0, rad = 0; };
    std::vector<Col> cols;
    std::vector<std::vector<int>> colGrid; int colW = 0, colH = 0; float colX = 0, colZ = 0;
    int colSkipped = 0;
    void buildColliders();
    void addBusStops();                                    // шаг 5.26: дополнительные остановки вдоль улиц
    int busStopsAdded = 0;
    bool propHit(float x, float z, float radius) const;
    std::vector<ParkRow> parkRows;      // стоянки и карманы (считаются при загрузке)
    // шаг 5.9: памятник в парке и прореживание деревьев (делается при загрузке, файл города не меняется)
    void decorate();
    void decorateSport();               // шаг 5.42: разметка, прожекторы, трибуны и сетки футбольных полей; кольца на баскетбольных площадках
    void decorateParks();               // шаг 5.42: фонари и скамейки вдоль дорожек парков, фонтан, беседка, клумбы
    int sportStat[4] = {0, 0, 0, 0};    // поля, площадки, прожекторы, трибуны
    int parkStat[4] = {0, 0, 0, 0};     // фонари, скамейки, фонтаны, беседки
    void decorateYards();               // шаг 5.10: дворовые мелочи у подъездов (клумбы из шин, сушилки, столы, турники)
    V2 monument{0, 0}; bool hasMonument = false;
    V2 xmas{0, 0}; bool hasXmas = false;          // шаг 5.33: место новогодней ёлки на площадке у памятника
    static bool xmasOn;                           // ёлка сейчас стоит (декабрь и январь)
    struct Solid { V2 p; float r; };
    std::vector<Solid> solids;          // круглые препятствия вне зданий (постамент памятника)
    void buildParking();
    // шаг 5.23: заборы частного сектора вдоль улиц; сквозь них нельзя пройти (сетка отрезков, как у зданий)
    struct WallSeg { V2 a, b; };
    std::vector<WallSeg> walls;
    std::vector<std::vector<int>> wallGrid;
    void decoratePrivate();
    // шаг 5.24: банк. o - точка на краю дороги напротив середины участка, n - вглубь участка, t - вдоль дороги
    bool hasBank = false;
    V2 bankO{0, 0}, bankN{1, 0}, bankT{0, 1}, bankDoor{0, 0};
    int bankBuilding = -1;
    void placeBank();
    // шаг 5.27: аэропорт. Оси как у банка: airO - точка на краю улицы напротив середины вокзала, airN - вглубь (к лётному полю),
    // airT - вдоль улицы вправо. Размеры - в airport.h.
    bool hasAir = false;
    V2 airO{0, 0}, airN{1, 0}, airT{0, 1};
    int airBuilding = -1;
    float airGateA = 121.0f;                               // где в ограждении служебные ворота (у конца подъездной дороги)
    void placeAirport();
    // шаг 5.28: туристические острова (island.h): три торговых помещения и их здания добавляются в конец списков
    int islPrem0 = -1, islBld0 = -1;
    void placeIsland();
    int berPrem0 = -1, berBld0 = -1;        // шаг 5.30: помещения в Берлине (идут после островных)
    int swPrem0 = -1, swBld0 = -1;          // шаг 5.47: помещения в Швейцарии (идут после берлинских)
    void placeBerlin(const std::string& assets);
    void placeSwiss();
    V2 airPt(float a, float d) const { return {airO.x + airN.x * d + airT.x * a, airO.z + airN.z * d + airT.z * a}; }
    bool airLocal(float x, float z, float& a, float& d) const;
    bool airWalk(float x, float z) const;                  // точка внутри контура вокзала, по которой можно ходить
    bool airInside(float x, float z) const;                // игрок под крышей вокзала
    bool airClosed(float x, float z) const;                // лётное поле за ограждением: посторонним входа нет
    bool airPaved(float x, float z) const;                 // асфальт и бетон аэропорта (там не растёт трава)
    // шаг 5.25: в банк можно войти. Оси зала: a - вдоль улицы (0 = середина), d - вглубь от края дороги.
    bool bankDoorOpen = true;                              // двери открыты (часы работы); закрытый банк - сплошное здание
    V2 bankPt(float a, float d) const { return {bankO.x + bankN.x * d + bankT.x * a, bankO.z + bankN.z * d + bankT.z * a}; }
    bool bankLocal(float x, float z, float& a, float& d) const;
    bool bankWalk(float x, float z) const;                 // точка внутри контура здания, по которой можно ходить (зал, дверной проём)
    bool bankInside(float x, float z) const;               // игрок под крышей банка
    float bankFloor(float x, float z) const;               // высота пола над землёй: ступени и зал
    bool wallNear(float x, float z, float radius) const;
    void fixPremiseDoors();             // шаг 5.22: вход помещения не должен упираться в соседнее здание
    // шаг 5.12: экстренные службы. Станции ставятся при загрузке на свободных участках у дорог (файл города не меняется):
    // здание с воротами, площадка перед ним, служебные машины. service: 0 полиция, 1 скорая помощь, 2 пожарная часть.
    static constexpr float SVC_W = 26.0f, SVC_APRON = 12.0f, SVC_DEPTH = 21.0f;   // ширина участка, глубина площадки, задняя стена
    struct Station {
        int service = 0;
        V2 o{0, 0};            // точка на краю дороги напротив середины участка
        V2 n{1, 0}, t{0, 1};   // вглубь участка и вдоль дороги
        V2 gate{0, 0};         // точка на оси дороги, откуда выезжают машины
        std::string name;
    };
    std::vector<Station> stations;
    struct SvcSpot { float x, z, yaw; int service, station; };
    std::vector<SvcSpot> svcSpots;      // где у станций стоят служебные машины
    void decorateServices();
    // ближайшая названная улица
    const Road* nearestNamedRoad(float x, float z, float maxDist, float* outDist = nullptr) const;
};

inline bool pointInRing(const std::vector<V2>& r, float x, float z) {
    bool in = false;
    size_t n = r.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if (((r[i].z > z) != (r[j].z > z)) &&
            (x < (r[j].x - r[i].x) * (z - r[i].z) / (r[j].z - r[i].z) + r[i].x)) in = !in;
    }
    return in;
}

inline bool pointInPoly(const Poly& p, float x, float z) {
    if (p.rings.empty() || !pointInRing(p.rings[0], x, z)) return false;
    for (size_t i = 1; i < p.rings.size(); i++)
        if (pointInRing(p.rings[i], x, z)) return false;
    return true;
}

inline float distPointSeg(float px, float pz, V2 a, V2 b, float* t_out = nullptr) {
    float dx = b.x - a.x, dz = b.z - a.z;
    float l2 = dx * dx + dz * dz;
    float t = l2 > 1e-9f ? ((px - a.x) * dx + (pz - a.z) * dz) / l2 : 0.0f;
    if (t < 0) t = 0; if (t > 1) t = 1;
    if (t_out) *t_out = t;
    float cx = a.x + dx * t - px, cz = a.z + dz * t - pz;
    return std::sqrt(cx * cx + cz * cz);
}
