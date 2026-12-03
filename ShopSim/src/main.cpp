// ============================================================================
//  ShopSim - симулятор магазина.  ЭТАП 2: город + помещения, вход внутрь, редактор стен
//  C++17 + raylib.  Windows / Linux (код готов к переносу на Android).
//
//  Управление:
//    Tab (держать)    колесо выбора: руки, телефон, лопата, дрон, карта (шаг 5.14)
//    1 2 3            режим: пешком / дрон / план (вид сверху)
//    WASD + мышь      движение и обзор (ЛКМ - захватить мышь, Esc - отпустить)
//    Shift            бег / ускорение,  Space / Ctrl - вверх / вниз (дрон)
//    колесо           скорость дрона / масштаб плана
//    T                время суток: день / вечер / ночь
//    N                перейти к следующему помещению, которое можно снять / купить
//    в помещение входят через дверь; E - компьютер в подсобке, R арендовать, B купить, X съехать / продать, F редактор планировки
//    F2 тени, F9 графика «как было», M миникарта, L подписи, H подсказка, F11 полный экран, F12 скриншот
// ============================================================================
#include <sstream>
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "city.h"
#include "beijing.h"
#include "chongqing.h"
#include "hw.h"
#include "berlin.h"
#include "island.h"
#include "homes.h"
#include "swiss.h"
#include "airport.h"
#include "geo.h"
#include "perf.h"
#include "worldgen.h"
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#include "render.h"
#include "models.h"
#include "shop.h"
#include "people.h"
#include "traffic.h"
#include "plat.h"
#include "ui_theme.h"
#include "env.h"
#include "jobs.h"
#include "hall.h"
#include "net.h"
#include "snd.h"
#include "life.h"
#include "car.h"
#include "snow.h"
#include "textin.h"
#include <vector>
#include <functional>
#include <unordered_map>
#include <string>
#include <map>
#include <set>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
// просим ноутбуки использовать дискретную видеокарту
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

// ------------------------------------------------------------------ материалы

struct MatDef { const char* file; int flags; };
static const MatDef MATDEFS[M_COUNT] = {
    /* M_GROUND        */ {"ground.jpg", F_MACRO},
    /* M_GRASS         */ {"grass.jpg", F_MACRO},
    /* M_DIRT          */ {"dirt.jpg", F_MACRO},
    /* M_SAND          */ {"sand.jpg", F_MACRO},
    /* M_RUBBER        */ {"rubber.jpg", 0},
    /* M_PAVING        */ {"paving.jpg", 0},
    /* M_PAVERS        */ {"pavers.jpg", 0},
    /* M_ASPHALT_YARD  */ {"asphalt_yard.jpg", F_MACRO},
    /* M_ASPHALT       */ {"asphalt.jpg", F_MACRO},
    /* M_FAC_PANEL     */ {"facade_panel.jpg", F_WINDOWS},
    /* M_FAC_BRICK_RED */ {"facade_brick_red.jpg", F_WINDOWS},
    /* M_FAC_BRICK_WHITE*/ {"facade_brick_white.jpg", F_WINDOWS},
    /* M_FAC_PUBLIC    */ {"facade_public.jpg", F_WINDOWS},
    /* M_FAC_COMM      */ {"facade_commercial.jpg", F_WINDOWS},
    /* M_FAC_MODERN    */ {"facade_modern.jpg", F_WINDOWS},
    /* M_CONCRETE      */ {"concrete.jpg", 0},
    /* M_CONCRETE_DIRTY*/ {"concrete_dirty.jpg", 0},
    /* M_BRICK_RED     */ {"brick_red.jpg", 0},
    /* M_BRICK_WHITE   */ {"brick_white.jpg", 0},
    /* M_PLASTER       */ {"plaster.jpg", 0},
    /* M_PLASTER_GREY  */ {"plaster_grey.jpg", 0},
    /* M_ROOF          */ {"roof.jpg", F_MACRO},
    /* M_METAL_GRAY    */ {"metal_gray.jpg", 0},
    /* M_PROFNASTIL    */ {"profnastil.jpg", 0},
    /* M_METAL_GREEN   */ {"metal_green.jpg", 0},
    /* M_METAL_BLUE    */ {"metal_blue.jpg", 0},
    /* M_SHUTTER       */ {"shutter.jpg", 0},
    /* M_METAL_RUST    */ {"metal_rust.jpg", 0},
    /* M_BARK          */ {"bark.jpg", 0},
    /* M_WOOD          */ {"wood.jpg", 0},
    /* M_WOOD_GREEN    */ {"wood_green.jpg", 0},
    /* M_DOOR          */ {"door.jpg", F_CLAMP},
    /* M_WHITE         */ {"white.png", 0},
    /* M_EMISSIVE      */ {"white.png", F_UNLIT | F_NOSHADOW},
    /* M_LEAVES        */ {"leaves.png", F_ALPHA | F_FOLIAGE | F_TWOSIDED | F_CLAMP},
    /* M_SPRUCE        */ {"spruce.png", F_ALPHA | F_FOLIAGE | F_TWOSIDED | F_CLAMP},
    /* M_FENCE_BARS    */ {"fence_bars.png", F_ALPHA | F_TWOSIDED},
    /* M_FENCE_MESH    */ {"fence_mesh.png", F_ALPHA | F_TWOSIDED | F_NOSHADOW},
    /* M_SIGN_CROSS    */ {"sign_cross.png", F_CLAMP},
    /* M_SIGNS         */ {nullptr, F_SIGN | F_CLAMP},
    /* M_GLOW          */ {"glow.png", F_UNLIT | F_NOSHADOW | F_ADD | F_CLAMP},
    /* M_FAC_PAVILION  */ {"facade_pavilion.jpg", F_WINDOWS},
    /* M_INT_FLOOR     */ {"int_floor.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_WALL      */ {"int_wall.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_CEIL      */ {"int_ceiling.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_CONCRETE  */ {"int_concrete.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_WOOD      */ {"int_wood.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_FLAT      */ {"white.png", F_INTERIOR | F_NOSHADOW},
    /* M_INT_LIGHT     */ {"white.png", F_UNLIT | F_NOSHADOW},
    /* M_GLASS         */ {"white.png", F_BLEND | F_TWOSIDED | F_NOSHADOW},
    /* M_SHADOW        */ {"white.png", F_BLEND | F_UNLIT | F_NOSHADOW | F_TWOSIDED},
    /* M_FAC_HOUSE     */ {"facade_house.jpg", F_WINDOWS},
    /* M_INT_PARQUET   */ {"int_parquet.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_GRANITE   */ {"int_granite.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_MARBLE    */ {"int_marble.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_OAK       */ {"int_oak.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_INT_TERRAZZO  */ {"int_terrazzo.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_SVC           */ {"svc_atlas.png", F_CLAMP},
    /* M_FENCE_YARD    */ {"fence_yard.png", F_ALPHA | F_TWOSIDED},
    /* M_FENCE_PO2     */ {"fence_po2.jpg", 0},
    /* M_ROAD_DECAL    */ {"road_decal.png", F_ALPHA | F_CLAMP},
    /* M_INT_PAPER     */ {"wallpaper.jpg", F_INTERIOR | F_NOSHADOW},
    /* M_YARD          */ {"yard_atlas.png", F_ALPHA | F_CLAMP},
    /* M_FAC_PANEL5    */ {"facade_panel5.jpg", F_WINDOWS},
    /* M_FAC_STAIR     */ {"facade_stair.jpg", F_WINDOWS},
    /* M_BANK          */ {"bank_facade.jpg", 0},
    /* M_AIRPORT       */ {"airport_atlas.jpg", F_UNLIT | F_NOSHADOW | F_CLAMP},
    /* M_ISLAND        */ {"island_atlas.png", F_ALPHA | F_TWOSIDED | F_CLAMP},
    /* M_ISL_ROOF      */ {"island_roof.jpg", 0},
    /* M_ISL_WALL      */ {"island_stucco.jpg", 0},
    /* M_ISL_SAND      */ {"island_sand.jpg", 0},
    /* M_BER_FACA      */ {"berlin_fac_a.jpg", F_WINDOWS},       // шаг 5.31: за стёклами видны комнаты, ночью в окнах свет
    /* M_BER_FACB      */ {"berlin_fac_b.jpg", F_WINDOWS},
    /* M_BER_REICH     */ {"berlin_reich.jpg", F_WINDOWS},
    /* M_BER_STONE     */ {"berlin_stone.jpg", 0},
    /* M_BER_WATER     */ {"berlin_water.jpg", 0},
    /* M_BER_ATLAS     */ {"berlin_atlas.png", F_ALPHA | F_TWOSIDED | F_CLAMP},
    /* M_BER_FACC      */ {"berlin_fac_c.jpg", F_WINDOWS},
    /* M_BER_FACD      */ {"berlin_fac_d.jpg", F_WINDOWS},
    /* M_BJ_FAC        */ {"beijing_fac.jpg", F_WINDOWS},
    /* M_BJ_ROOF       */ {"beijing_roof.jpg", 0},
    /* M_BJ_ATLAS      */ {"beijing_atlas.png", F_ALPHA | F_TWOSIDED | F_CLAMP},
    /* M_BJ_PALACE     */ {"beijing_palace.jpg", 0},              // шаг 5.35: фасад дворцового зала - колонны, решётчатые двери, расписные балки
    /* M_SW_WIN        */ {"swiss_window.jpg", F_WINDOWS},        // шаг 5.46: окна шале - за стеклом комнаты, ночью свет
    /* M_SW_SHOP       */ {"swiss_shop.jpg", F_WINDOWS},          // витрины швейцарских лавок
    /* M_SW_SIGN       */ {"swiss_signs.jpg", F_CLAMP},           // резные вывески
    /* M_SW_STONE      */ {"swiss_stone.jpg", 0},                 // шаг 5.47: бутовая кладка (цоколи, набережная, опоры)
    /* M_SW_DECO       */ {"swiss_deco.png", F_ALPHA | F_TWOSIDED},  // балюстрады, цветы, поленницы, штакетник
    /* M_SW_FALL       */ {"white.png", F_TWOSIDED | F_NOSHADOW | F_FALL},      // шаг 5.53: водопад и горная река
    /* M_ROCK          */ {"rock_boulder.jpg", 0},                // шаг 5.57: валуны в горах, камни в городе
    /* M_SIGN58        */ {"signs58.jpg", F_CLAMP},               // шаг 5.58: вывески проката и вертолётных туров, разметка площадки, указатели троп
    /* M_WIRE          */ {"white.png", F_TWOSIDED | F_NOSHADOW},                 // шаг 5.64: провисшие провода
    /* M_GRAFFITI      */ {"graffiti.png", F_ALPHA | F_CLAMP | F_NOSHADOW},      // шаг 5.64: надписи из баллончика на стенах, заборах и гаражах
};
// шаг 5.64: какие следы времени ложатся на материал: вид (см. uniform wear в шейдере) и признак вида
static void wearFor(int m, float& kind, float& flag) {
    kind = 0; flag = 0;
    switch (m) {
    case M_FAC_PANEL: case M_FAC_PANEL5: kind = 1; flag = 1; break;                       // панели разного оттенка
    case M_FAC_BRICK_RED: case M_FAC_BRICK_WHITE: case M_FAC_PUBLIC: case M_FAC_COMM: case M_FAC_MODERN: case M_FAC_PAVILION:
    case M_CONCRETE: case M_CONCRETE_DIRTY: case M_BRICK_RED: case M_BRICK_WHITE: case M_PLASTER: case M_PLASTER_GREY:
    case M_FAC_HOUSE: case M_FENCE_PO2: case M_FAC_STAIR: case M_BANK: case M_ISL_WALL:
    case M_BER_FACA: case M_BER_FACB: case M_BER_FACC: case M_BER_FACD: case M_BER_REICH: case M_BER_STONE:
    case M_BJ_FAC: case M_BJ_PALACE: case M_SW_STONE: kind = 1; break;
    case M_ASPHALT: kind = 2; break;
    case M_ASPHALT_YARD: kind = 2; flag = 1; break;                                       // двор и стоянка: масляных пятен больше
    case M_PAVING: case M_PAVERS: kind = 3; break;
    case M_METAL_GRAY: case M_PROFNASTIL: case M_SHUTTER: kind = 4; flag = 0.5f; break;
    case M_METAL_GREEN: case M_METAL_BLUE: kind = 4; flag = 0.8f; break;                  // крашеные гаражи и ограждения ржавеют сильнее
    case M_WOOD: case M_DOOR: kind = 5; break;
    case M_WOOD_GREEN: kind = 5; flag = 1; break;                                         // крашеное дерево: краска облупилась
    case M_ROOF: case M_ISL_ROOF: case M_BJ_ROOF: kind = 6; break;
    case M_WHITE: kind = 7; break;
    case M_ROAD_DECAL: kind = 9; break;                                                   // люки и решётки ржавеют, заплаты разного возраста
    default: break;
    }
}
static float gWearK = 1.0f;             // сила следов времени в этом кадре, 0 - выключено
static bool gWearSet = true, gFilmSet = true;      // настройки «Следы времени» и «Плёнка: зерно и тон»
static float gWearArg = -1.0f; static int gFilmArg = -1;       // --wear k (0 выключить, 1 обычная сила), --film 0/1
static bool gWearFlat = true;           // камера в городе на ровной земле: низ стен и столбов забрызган
// какие комнаты видны за окнами: 0 жильё, 1 магазины и офисы, 2 учреждения, 3 павильоны
static int roomSetFor(int m) {
    if (m == M_FAC_COMM || m == M_BER_FACA || m == M_SW_SHOP) return 1;
    if (m == M_BER_REICH || m == M_BER_FACD) return 2;       // шаг 5.34: за стеклом контор - кабинеты, а не торговые залы
    if (m == M_FAC_PUBLIC) return 2;
    if (m == M_FAC_PAVILION) return 3;
    return 0;
}

// ------------------------------------------------------------------ шейдеры
// шаг 5.13: высота снега в точке (общая для вершинного и фрагментного шейдеров). Карта снега: r - сколько снега ложится
// в этом месте (0..2 от глубины целины), a - что с ним сделали (0.5 - ничего, меньше - расчищено, больше - насыпана куча).
// Поверх - следы вокруг игрока: снег примят ногами и колёсами.
#define SNOW_GLSL \
    "uniform sampler2D snowMap;\n" \
    "uniform vec4 snowRect, snowAmt;\n" \
    "vec4 snowTex(vec2 wp) {\n" \
    "    vec2 uv = (wp - snowRect.xy) * snowRect.zw;\n" \
    "    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return vec4(0.40, 0.0, 0.0, 0.5);\n" \
    "    if (snowAmt.w < 0.0) return textureLod(snowMap, uv, 0.0);\n" \
    "    vec2 o = snowRect.zw * snowAmt.w * 0.5;\n" \
    "    return 0.25 * (textureLod(snowMap, uv + o, 0.0) + textureLod(snowMap, uv - o, 0.0) + textureLod(snowMap, uv + vec2(o.x, -o.y), 0.0) + textureLod(snowMap, uv + vec2(-o.x, o.y), 0.0));\n" \
    "}\n" \
    "float snowBase(vec2 wp) {\n" \
    "    vec4 m = snowTex(wp);\n" \
    "    return snowAmt.x * m.r * 2.0 * min(m.a * 2.0, 1.0) + snowAmt.y * max(m.a * 2.0 - 1.0, 0.0);\n" \
    "}\n" \
    "float snowHeight(vec2 wp, out float tr, out vec4 mp, out float rut) {\n" \
    "    vec4 m = snowTex(wp);\n" \
    "    mp = vec4(m.r * 2.0, m.g * 2.0, m.b, m.a);\n" \
    "    float k = min(mp.w * 2.0, 1.0);\n" \
    "    float h = snowAmt.x * mp.x * k;\n" \
    "    float wob = sin(wp.x * 0.37 + wp.y * 0.23) * 0.05 + sin(wp.x * 0.11 - wp.y * 0.19) * 0.04;\n" \
    "    rut = mp.z * (1.0 - smoothstep(0.06, 0.30, abs(mp.y - 0.78 - wob))) * smoothstep(0.30, 0.5, mp.w);\n" \
    "    h *= 1.0 - 0.86 * rut;\n" \
    "    h += snowAmt.y * max(mp.w * 2.0 - 1.0, 0.0);\n" \
    "    tr = 0.0;\n" \
    "    if (trailRect.z > 0.0) {\n" \
    "        vec2 tuv = (wp - trailRect.xy) * trailRect.z;\n" \
    "        if (tuv.x > 0.004 && tuv.x < 0.996 && tuv.y > 0.004 && tuv.y < 0.996) tr = textureLod(trailMap, tuv, 0.0).r;\n" \
    "    }\n" \
    "    return h - min(0.78 * h, 0.16) * tr;\n" \
    "}\n"

static const char* VS_MAIN = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor;
uniform mat4 mvp; uniform mat4 lightVP; uniform float normalOffset;
uniform int surf;
uniform sampler2D trailMap; uniform vec4 trailRect; uniform vec3 camPos;
uniform vec4 snowGrid;          // сетка снега: xy - центр уровня, z - шаг, w - половина числа клеток (меньше нуля - самый дальний уровень)
uniform sampler2D snowHgt; uniform float snowHgtOn;      // шаг 5.54: высота земли под снегом (горы)
out vec3 vPos; out vec2 vUV; out vec3 vN; out vec4 vCol; out vec4 vLS; out vec3 vRel;
)" SNOW_GLSL R"(
void main() {
    vec3 P = vertexPosition, Nn = vertexNormal;
    if (surf == 5) {            // сетка снега: вершины - целые номера клеток, высота - из карты снега
        vec2 g = vertexPosition.xz;
        // у края уровня вершины съезжаются в узлы более грубого уровня (шаг вчетверо больше) - между уровнями нет щелей
        float coarse = smoothstep(0.15, 0.30, snowGrid.z);
        if (snowGrid.w > 0.0 && max(abs(g.x), abs(g.y)) > snowGrid.w - 4.5) { g = floor(g / 4.0 + 0.5) * 4.0; coarse = 1.0; }
        vec2 wp = snowGrid.xy + g * snowGrid.z;
        float tr, rut; vec4 mp;
        float h = snowHeight(wp, tr, mp, rut);
        // шаг 5.54: след ноги и колея уже клетки грубой сетки - вершина то попадает в след, то нет, и вдоль следа торчат «зубья».
        // На грубых уровнях следы в сетку не вдавливаются: их рисует свет (стенки и примятый снег - в шейдере точек)
        float hu = h / max(1.0 - 0.78 * tr, 0.22);
        if (hu > 0.205) hu = h + 0.16 * tr;          // в глубоком снегу след не глубже 16 см (остальное приминает карта снега)
        h = mix(h, hu, coarse);
        h *= 1.0 - smoothstep(snowAmt.z * 0.80, snowAmt.z * 0.97, distance(wp, camPos.xz));      // вдали сетка плавно уходит в землю
        float gy = 0.0;
        if (snowHgtOn > 0.5) {  // шаг 5.54: в горах сетка снега лежит на склоне - высота земли из своей текстуры (четыре соседние клетки)
            vec2 suv = (wp - snowRect.xy) * snowRect.zw;
            ivec2 sz = textureSize(snowHgt, 0);
            vec2 f = clamp(suv, 0.0, 1.0) * vec2(sz) - 0.5;
            ivec2 i0 = ivec2(floor(f)); vec2 fr = f - vec2(i0);
            ivec2 a = clamp(i0, ivec2(0), sz - 1), b = clamp(i0 + 1, ivec2(0), sz - 1);
            gy = mix(mix(texelFetch(snowHgt, a, 0).r, texelFetch(snowHgt, ivec2(b.x, a.y), 0).r, fr.x),
                     mix(texelFetch(snowHgt, ivec2(a.x, b.y), 0).r, texelFetch(snowHgt, b, 0).r, fr.x), fr.y);
            vec2 e = min(suv, 1.0 - suv) / (snowRect.zw * 8.0);
            h *= clamp(min(e.x, e.y), 0.0, 1.0);                     // у края карты снег сходит на нет (дальше - просто белая земля)
        }
        P = vec3(wp.x, gy + h, wp.y); Nn = vec3(0.0, 1.0, 0.0);
        vPos = P; vUV = vec2(h, 0.0); vN = Nn; vCol = vertexColor;
    } else {
        vPos = P; vUV = vertexTexCoord; vN = Nn; vCol = vertexColor;
    }
    vRel = P - camPos;          // шаг 5.47: точка относительно камеры - для производных и направления взгляда (вдали от начала координат vPos слишком груб)
    vLS = lightVP * vec4(P + Nn * normalOffset, 1.0);
    // шаг 5.45: считаем от камеры. Вдали от начала координат (Швейцария - 20 км) сумма больших чисел теряла точность,
    // и глубина "шумела" на десятки сантиметров: тонкие накладки (стёкла, рамы, вывески) проваливались в стену
    gl_Position = mvp * vec4(P - camPos, 0.0) + mvp * vec4(camPos, 1.0);
}
)";

// то же для копий моделей (instancing): у каждой копии своя матрица
static const char* VS_MAIN_INST = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor;
layout(location = 10) in mat4 instanceTransform;   // одинаковое место в обоих шейдерах: VAO у мешей общий
uniform mat4 mvp; uniform mat4 lightVP; uniform float normalOffset; uniform int mode; uniform vec3 camPos;
uniform vec4 wear;
out vec3 vPos; out vec2 vUV; out vec3 vN; out vec4 vCol; out vec4 vLS; out vec3 vRel;
void main() {
    vec4 wp = instanceTransform * vec4(vertexPosition, 1.0);
    vec3 n = normalize(mat3(instanceTransform) * vertexNormal);
    vPos = wp.xyz; vUV = vertexTexCoord; vN = n; vCol = vertexColor;
    if (wear.x > 7.5 && (mode & 2048) == 0) vCol.a = wp.y - instanceTransform[3].y;      // шаг 5.64: высота точки над днищем машины - грязь ложится понизу
    vRel = wp.xyz - camPos;
    if ((mode & 8) != 0) {      // листва: у каждого дерева свой оттенок (по месту, где оно стоит) - роща не выглядит копиями
        vec2 o = instanceTransform[3].xz;
        float h1 = fract(sin(dot(o, vec2(12.9898, 78.233))) * 43758.5453);
        float h2 = fract(sin(dot(o, vec2(39.3468, 11.135))) * 24634.6345);
        vCol.rgb *= vec3(0.80 + 0.34 * h1, 0.86 + 0.20 * h2, 0.72 + 0.30 * h1 * h2);
        vCol.a = h1;            // шаг 5.8: по этому числу у каждого дерева свой срок желтеть и облетать
    }
    vLS = lightVP * vec4(wp.xyz + n * normalOffset, 1.0);
    gl_Position = mvp * vec4(wp.xyz - camPos, 0.0) + mvp * vec4(camPos, 1.0);      // шаг 5.45: от камеры - точная глубина вдали от начала координат
}
)";

// люди: вершина двигается за костями скелета. Кости приходят строками матриц 3x4 (по три vec4 на кость),
// номера костей лежат в vertexColor, веса - в vertexTangent, номер цвета из палитры - в vertexTexCoord.x
static const char* VS_SKIN = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal; in vec4 vertexColor; in vec4 vertexTangent;
uniform mat4 mvp; uniform mat4 matModel; uniform mat4 lightVP; uniform float normalOffset;
uniform vec4 bones[72]; uniform vec3 pal[64]; uniform vec2 puff; uniform vec3 camPos;
out vec3 vPos; out vec2 vUV; out vec3 vN; out vec4 vCol; out vec4 vLS; out vec3 vRel;
void main() {
    ivec4 j = ivec4(vertexColor * 255.0 + 0.5) * 3;
    vec4 w = vertexTangent;
    vec4 r0 = bones[j.x] * w.x + bones[j.y] * w.y + bones[j.z] * w.z + bones[j.w] * w.w;
    vec4 r1 = bones[j.x + 1] * w.x + bones[j.y + 1] * w.y + bones[j.z + 1] * w.z + bones[j.w + 1] * w.w;
    vec4 r2 = bones[j.x + 2] * w.x + bones[j.y + 2] * w.y + bones[j.z + 2] * w.z + bones[j.w + 2] * w.w;
    vec4 p = vec4(vertexPosition.x + clamp(vertexPosition.x, -puff.y, puff.y) * puff.x, vertexPosition.y, vertexPosition.z * (1.0 + puff.x * 1.6), 1.0);   // куртка: туловище шире и толще
    vec3 lp = vec3(dot(r0, p), dot(r1, p), dot(r2, p));
    vec3 ln = vec3(dot(r0.xyz, vertexNormal), dot(r1.xyz, vertexNormal), dot(r2.xyz, vertexNormal));
    vec4 wp = matModel * vec4(lp, 1.0);
    vec3 n = normalize(mat3(matModel) * ln);
    vPos = wp.xyz; vUV = vec2(0.5); vN = n;
    vRel = wp.xyz - camPos;
    vCol = vec4(pal[int(vertexTexCoord.x + 0.5)], 1.0);
    vLS = lightVP * vec4(wp.xyz + n * normalOffset, 1.0);
    gl_Position = mvp * vec4(lp, 1.0);
}
)";
static const char* VS_DEPTH_SKIN = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec4 vertexColor; in vec4 vertexTangent;
uniform mat4 mvp; uniform vec4 bones[72];
out vec2 vUV; out float vH;
void main() {
    vH = 0.0;
    ivec4 j = ivec4(vertexColor * 255.0 + 0.5) * 3;
    vec4 w = vertexTangent;
    vec4 r0 = bones[j.x] * w.x + bones[j.y] * w.y + bones[j.z] * w.z + bones[j.w] * w.w;
    vec4 r1 = bones[j.x + 1] * w.x + bones[j.y + 1] * w.y + bones[j.z + 1] * w.z + bones[j.w + 1] * w.w;
    vec4 r2 = bones[j.x + 2] * w.x + bones[j.y + 2] * w.y + bones[j.z + 2] * w.z + bones[j.w + 2] * w.w;
    vec4 p = vec4(vertexPosition, 1.0);
    vUV = vec2(0.5);
    gl_Position = mvp * vec4(dot(r0, p), dot(r1, p), dot(r2, p), 1.0);
}
)";

static const char* FS_MAIN = SHOPSIM_GLSL_FS R"(
in vec3 vPos; in vec2 vUV; in vec3 vN; in vec4 vCol; in vec4 vLS; in vec3 vRel;
// шаг 5.55: окна с глубиной. Координаты текстуры в точке могут сдвигаться (стекло утоплено в стену), поэтому дальше весь
// шейдер читает их из gUV, а не из vUV
vec2 gUV;
vec2 uvIn() { return vUV; }
#define vUV gUV
uniform sampler2D texture0;
uniform sampler2D texture1;     // маска фасада: R стекло, G плотность штор, B рисунок штор
uniform sampler2D texture2;     // атлас комнат за окнами
uniform sampler2D shadowMap;
uniform vec3 sunDir, sunCol, skyCol, gndCol, fogCol, camPos, intLight;
uniform float fogDensity, shadowOn, shadowTexel, night, emissiveK, avgLum, exposure;
uniform int mode, roomSet;
// шаг 5.43: свет в квартире - лампы и окна по комнатам (а не один ровный свет на всё)
uniform vec4 rlLamp[16];        // xyz - место, w - номер комнаты (-1 - площадка)
uniform vec4 rlCol[16];         // rgb - цвет, a - дальность
uniform vec4 rlBox[6];          // комнаты в местных осях: x0, z0, x1, z1
uniform vec4 rlO, rlU;          // начало (x, z, пол, потолок) и оси (ux, uz, vx, vz) местной системы
uniform int rlN;
uniform vec4 tint;              // подкраска "призрака" предмета в редакторе
// шаг 5.8: погода и времена года
uniform float wet, snow, rain, timeS;
uniform sampler2D pomMap2;      // шаг 5.54: карта высот асфальта и кирпича (R - асфальт, G - красный кирпич, B - светлый кирпич)
uniform sampler2D pomMap;       // шаг 5.51: карта высот рельефных текстур (R - кладка, G - брусчатка, B - плитка)
uniform sampler2D terrMap;      // шаг 5.52: карта гор Швейцарии (R, G - наклон, B - вогнутость, A - вес карты)
uniform vec4 terrRect;          // x, y - угол карты в местных осях, z, w - 1 / размер; z = 0 - карты нет
uniform vec4 skiZone;           // шаг 5.58: ледник с лыжной трассой - центр (u, v), радиус сплошного снега, радиус края; z = 0 - нет
uniform sampler2D envMap;       // шаг 5.53: панорама неба (снимок HDRI, верхняя полусфера) - отражается в стёклах
uniform float envOn;
uniform vec2 pomSel;            // x - канал карты (1..3; 0 - рельефа нет), y - глубина рельефа, м
uniform sampler2D groundMap;    // шаг 5.50: рисунок земли (R - луг, G - лесная подстилка, B - галька), повторяется
uniform sampler2D rockMap;      // шаг 5.49: скала (R - яркость камня, G и B - наклон поверхности), повторяется
uniform sampler2D reliefMap;    // шаг 5.45: карта неровностей земли 1024 x 1024 (R, G - уклон, B - высота), повторяется
uniform float reliefK;          // 0 - выключена
uniform float detailK;          // шаг 5.44: рельеф поверхности по рисунку текстуры (0 - выключен)
uniform int surf;               // 0 объёмная геометрия, 1 земля и газоны, 2 проезжая часть, 3 тротуары и площадки, 4 разметка
uniform vec4 season;            // x осень (листья желтеют), y листопад, z весенняя зелень, w = 1 у лиственных (0 у ёлок)
uniform vec3 matTint, zenithCol;
uniform sampler2D trailMap;     // следы на снегу вокруг игрока (R = насколько снег примят)
uniform vec4 trailRect;         // xy - угол квадрата следов в мире, z = 1 / размер (0 = выключено), w = шаг в один тексель
uniform float snowHgtOn;        // шаг 5.54: 1 - карта снега лежит на склоне (деревня в горах)
uniform vec4 cutC;              // шаг 5.62: лестничная клетка дома (середина xz, полуразмеры в осях cutA): в ней мир не рисуется на любой высоте
uniform vec4 cutA, cutB;        // шаг 5.57: игрок внутри частного дома - сам дом (стены, крыша, наличники) не рисуется: (центр xz, ось), (полуширина, полуглубина, пол, вкл)
uniform vec4 snowHole;          // сетка снега: внутри этого прямоугольника рисует более подробный уровень
uniform vec4 wear;              // шаг 5.64: следы времени. x - вид поверхности (0 нет, 1 стена, 2 асфальт, 3 плитка, 4 металл, 5 дерево, 6 кровля,
                                // 7 мелочи в цвет вершины, 8 машина), y - сила (0 - выключено), z - признак вида, w - 1: земля ровная, низ забрызган
// шаг 5.13: отражение. reflMap - мир, нарисованный "вверх ногами" (зеркально относительно земли) в половинном размере
uniform sampler2D reflMap;
uniform vec4 reflInfo;          // xy = 1 / размер экрана, z - сила отражения (0 = прохода нет), w - позёмка (снегопад с ветром)
uniform float frost;            // шаг 5.19: иней на стёклах в мороз, 0..1
uniform int shQ;                // шаг 5.20: качество шейдера: 0 - дешёвый (телефон), 2 - полный
uniform vec2 leafFall;           // шаг 5.65: опавшие листья на земле: x - сколько (0..1), y - насколько побурели
uniform float oldLook;          // шаг 5.65: ключ --oldlook - картинка примерно как до шага 5.44 (для сравнения «было - стало»)
uniform float viewFar;          // шаг 5.20: дальность обзора (дальше - дымка), 0 = без ограничения
out vec4 finalColor;
)" SNOW_GLSL R"(

float lum(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
vec2 hash2(vec2 p) { return fract(sin(vec2(dot(p, vec2(127.1, 311.7)), dot(p, vec2(269.5, 183.3)))) * 43758.5453); }
// шаг 5.48: полог леса. В решётке со случайными сдвигами ищется ближайшая крона; высота - купол (1 в середине кроны,
// 0 в просвете между кронами), g - уклон купола, id - случайное число этой кроны. Кроны разного размера и стоят не по линейке
float crownH(vec2 p, out vec2 g, out float id) {
    vec2 ip = floor(p), fp = p - ip;
    float best = 9.0; g = vec2(0.0); id = 0.5;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        vec2 o = vec2(float(i), float(j));
        vec2 h = hash2(ip + o);
        vec2 d = o + 0.15 + 0.7 * h - fp;
        float r = 0.50 + 0.62 * fract(h.x * 7.31 + h.y * 3.17);
        float dd = dot(d, d) / (r * r);
        if (dd < best) { best = dd; g = 2.0 * d / (r * r); id = h.y; }
    }
    if (best >= 1.0) g = vec2(0.0);
    return clamp(1.0 - best, 0.0, 1.0);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
// шаг 5.64: три октавы шума с поворотом - пятна мха, ржавчины и грязи без прямых углов
float wfbm(vec2 p) {
    return vnoise(p) * 0.52 + vnoise(vec2(p.x * 1.7 - p.y * 1.2, p.x * 1.2 + p.y * 1.7) + 7.1) * 0.30 + vnoise(p.yx * 4.9 + 3.3) * 0.18;
}
// шаг 5.19: иней на стекле. p - метры по стеклу, e - насколько близко край стекла (0 середина .. 1 край).
// Перистые "листья" - полосы вдоль плавно меняющегося направления и поперечные "бородки".
float frostMask(vec2 p, float e) {
    vec2 q = p * 5.5;
    float a = vnoise(q * 0.20) * 6.2831853;
    vec2 dr = vec2(cos(a), sin(a));
    float al = dot(q, dr), ac = dot(q, vec2(-dr.y, dr.x));
    float stem = 1.0 - abs(sin(ac * 1.9 + vnoise(q * 0.7) * 2.5));
    float barb = 1.0 - abs(sin((al + abs(sin(ac * 1.9)) * 1.6) * 7.0));
    float fern = stem * stem * 0.70 + barb * barb * barb * 0.55 * (0.35 + 0.65 * stem);
    float cover = frost * (1.10 * e - 0.02) + (vnoise(q * 0.42 + 5.0) - 0.5) * 0.36 * frost;
    float grain = 0.80 + 0.20 * vnoise(q * 5.0);
    return clamp(smoothstep(0.42, 0.80, cover + fern * 0.30) * (0.40 + 0.60 * fern) * grain * 1.25, 0.0, 1.0);
}
// цвет неба (как на экране) -> яркость до тональной коррекции, чтобы отражение в луже совпадало с небом
vec3 skyLin(vec3 c) { return -log(1.0 - min(pow(c, vec3(2.2)), vec3(0.97))); }

// Комната за окном ("interior mapping"): луч взгляда пересекается с воображаемой коробкой комнаты 3.2 x 3.0 x 4.2 м,
// стены, пол, потолок и мебель берутся из атласа. Настоящей геометрии нет - стоит почти ничего.
// шаг 5.53: небо с облаками в направлении d - из панорамы; яркость и оттенок идут за временем суток и погодой
vec3 skyPano(vec3 d) {
    float u = atan(d.z, d.x) * 0.15915494 + 0.5;
    float v = 1.0 - clamp(asin(clamp(d.y, -1.0, 1.0)) * 0.63661977, 0.03, 0.97);
    vec3 c = pow(textureLod(envMap, vec2(u, v), 0.0).rgb, vec3(2.2));
    float blueK = clamp((zenithCol.b - zenithCol.r - 0.05) * 3.5, 0.0, 1.0);
    c = mix(vec3(dot(c, vec3(0.3, 0.6, 0.1))) * 0.8, c, blueK);
    return c * dot(skyCol, vec3(0.3, 0.6, 0.1)) * 2.4;
}
vec3 roomBehindGlass(vec3 N, vec3 lit, vec3 mk, float ndl, float sh, vec3 T, vec2 gx, vec2 gy) {
    vec3 V = normalize(vRel);
    vec3 d = vec3(dot(V, T), V.y, -dot(V, N));
    d.z = max(d.z, 0.02);
    vec2 cuv = vUV * 4.0;
    vec2 cell = floor(cuv), f = fract(cuv);
    float cid = floor(dot(vCol.rgb, vec3(91.0, 57.0, 33.0)) * 255.0 + 0.5);     // цвет дома - целое число, без дрожания
    float h = hash(cell + vec2(mod(cid, 97.0), floor(N.x * 5.0 + 0.5) + floor(N.z * 5.0 + 0.5) * 3.0));
    float h2 = fract(h * 17.31);
    float row;
    if (roomSet == 0) row = floor(h2 * 4.999);
    else if (roomSet == 1) row = 5.0 + floor(h2 * 2.999);
    else if (roomSet == 2) row = h2 < 0.75 ? 6.0 : 4.0;
    else row = h2 < 0.6 ? 5.0 : 7.0;
    const float W = 3.2, Hh = 3.0, D = 4.2;
    vec3 p = vec3(f.x * W, (1.0 - f.y) * Hh, 0.0);
    float tx = d.x > 0.0 ? (W - p.x) / max(d.x, 1e-4) : p.x / max(-d.x, 1e-4);
    float ty = d.y > 0.0 ? (Hh - p.y) / max(d.y, 1e-4) : p.y / max(-d.y, 1e-4);
    float tz = D / d.z;
    float tm = min(tx, min(ty, tz));
    vec3 q = p + d * tm;
    vec2 tuv; float ci;
    if (tm == tz) { ci = 0.0; tuv = vec2(q.x / W, 1.0 - q.y / Hh); }
    else if (tm == tx) {
        if (d.x < 0.0) { ci = 1.0; tuv = vec2(q.z / D, 1.0 - q.y / Hh); }
        else { ci = 2.0; tuv = vec2(1.0 - q.z / D, 1.0 - q.y / Hh); }
    } else {
        if (d.y < 0.0) { ci = 3.0; tuv = vec2(q.x / W, 1.0 - q.z / D); }
        else { ci = 4.0; tuv = vec2(q.x / W, q.z / D); }
    }
    vec3 room = pow(textureGrad(texture2, (vec2(ci, row) + clamp(tuv, 0.012, 0.988)) / vec2(6.0, 8.0), gx, gy).rgb, vec3(2.2));
    float tf = (D * 0.45) / d.z;
    if (tf < tm) {
        vec3 qf = p + d * tf;
        vec4 fc = textureGrad(texture2, (vec2(5.0, row) + clamp(vec2(qf.x / W, 1.0 - qf.y / Hh), 0.012, 0.988)) / vec2(6.0, 8.0), gx, gy);
        room = mix(room, pow(fc.rgb, vec3(2.2)), fc.a);
    }
    bool shopRoom = row > 4.5;
    float on = 0.0;
    if (night > 0.0) on = step(h, shopRoom ? 0.72 : 0.12 + 0.36 * night);
    vec3 lamp = shopRoom ? vec3(0.93, 0.97, 1.0) * 1.5 : mix(vec3(1.0, 0.72, 0.40), vec3(1.0, 0.88, 0.68), fract(h * 7.0)) * 1.15;
    vec3 dayL = (skyCol * 0.62 + sunCol * 0.05) * mix(1.0, 0.5, clamp(q.z / D, 0.0, 1.0));
    vec3 rc = room * (dayL + on * lamp);
    // шторы, тюль, жалюзи
    vec3 cc = mix(vec3(0.88, 0.86, 0.80), vec3(0.74, 0.60, 0.50), step(0.6, fract(h * 3.7)));
    cc = mix(cc, vec3(0.56, 0.63, 0.72), step(0.85, fract(h * 5.3)));
    cc *= 0.45 + 0.55 * mk.b;
    vec3 cl = pow(cc, vec3(2.2)) * (sunCol * ndl * sh * 0.45 + mix(gndCol, skyCol, 0.7) + on * lamp * 0.75);
    rc = mix(rc, cl, mk.g);
    float fres = mix(0.27, 0.10, on) + 0.55 * pow(1.0 - max(dot(-V, N), 0.0), 2.0);      // шаг 5.34: днём стекло отражает заметнее - комната не «нараспашку»
    // шаг 5.21: окно - настоящая фотография (в маске G = 0, B = 1): днём видно само фото со шторами и отражением,
    // комната за стеклом лишь слегка проступает; когда в окне горит свет, видна комната
    float photo = step(0.9, mk.b) * (1.0 - step(0.02, mk.g));
    if (photo > 0.5) fres = max(fres, mix(0.74, 0.20, on));
    if (photo > 0.5 && on > 0.5) {
        // свет горит: тёмное стекло показывает комнату, а светлое на фото (тюль, шторы, переплёт) светится изнутри
        vec3 ph = pow(texture(texture0, vUV).rgb, vec3(2.2));
        float fr = smoothstep(0.07, 0.26, dot(ph, vec3(0.3, 0.6, 0.1)));
        rc = mix(rc, ph * lamp * 0.62, fr * 0.9);
        fres = 0.08;
    }
    if (envOn > 0.5) {                                              // шаг 5.53: в стекле отражается небо с облаками
        vec3 R = reflect(V, N);
        float ek = (0.26 + 0.50 * pow(1.0 - max(dot(-V, N), 0.0), 3.0)) * smoothstep(-0.12, 0.10, R.y) * (1.0 - 0.7 * on);
        lit = mix(lit, skyPano(R), ek);
    }
    return mix(rc, lit, fres);
}

// шаг 5.70: Чунцин. Комната за стеклом здания-модели. В отличие от roomBehindGlass место точки в комнате берётся не из
// развёртки (там плитки атласа), а из маски: f.x - по ширине комнаты, f.y - по высоте (0 - потолок). kind - вид комнаты
// (размеры коробки и строки атласа cq_rooms.png: 10 строк по 6 плиток), wid - номер окна. Таблицы - в tools/cq/rooms_mask.py.
vec3 cqRoom(vec3 N, vec3 T, vec3 lit, vec2 f, float kind, float wid, vec2 gx, vec2 gy, float dist) {
    bool office = kind < 1.5, mall = kind > 1.5 && kind < 2.5, home = kind > 5.5 && kind < 6.5, lobby = kind > 4.5 && kind < 5.5;
    bool shop = !office && !mall && !home && !lobby;
    vec3 S = (office || home) ? vec3(3.2, 3.1, 5.0) : (mall ? vec3(8.4, 3.4, 8.0) : (lobby ? vec3(5.0, 4.7, 7.0) : vec3(6.6, 4.4, 6.0)));
    vec3 V = normalize(vRel);
    vec3 d = vec3(dot(V, T), V.y, -dot(V, N));
    d.z = max(d.z, 0.02);
    // случайное число комнаты - по её середине в мире (одно на всю комнату) и номеру окна
    vec3 c = vPos + T * ((0.5 - f.x) * S.x) + vec3(0.0, (f.y - 0.5) * S.y, 0.0);
    float lev = floor(c.y / 15.2);
    float h = hash(vec2(wid * 1.37 + floor(c.x / 13.0) * 17.0 + lev * 3.1, floor(c.z / 13.0) * 29.0 + wid * 0.11 + lev * 7.7));
    // типовые здания (номера 16..31): текстура-плитка, размеры пролёта у зданий разные - комнаты различаются по номеру плитки и стороне дома
    if (wid > 15.5) h = hash(vec2(wid * 1.37 + floor(vUV.x) * 17.0 + floor(N.x * 5.0 + 0.5) * 3.1, floor(vUV.y) * 29.0 + wid * 0.11 + floor(N.z * 5.0 + 0.5) * 7.7));
    float h2 = fract(h * 17.31);
    float row = office ? (h2 < 0.7 ? 0.0 : 1.0) : (mall ? (h2 < 0.6 ? 2.0 : 3.0) : (home ? 9.0 : (lobby ? 8.0 : (kind < 3.5 ? (h2 < 0.55 ? 4.0 : 6.0) : (kind < 4.5 ? 5.0 : 7.0)))));
    float on = 0.0;
    if (night > 0.0) on = step(h, office ? 0.34 : (mall ? 0.85 : (home ? 0.16 + 0.36 * night : 1.0))) * smoothstep(0.05, 0.5, night);
    float lampK = max(on, (shop || mall || lobby) ? 0.55 : (office ? 0.25 * step(h2, 0.6) : 0.0));      // торговые залы освещены и днём
    vec3 lamp = home ? mix(vec3(1.0, 0.72, 0.40), vec3(1.0, 0.88, 0.68), fract(h * 7.0)) * 1.15
              : (kind > 6.5 ? vec3(1.0, 0.80, 0.58) * 1.3 : (office ? vec3(0.93, 0.97, 1.0) * 1.4 : vec3(1.0, 0.95, 0.86) * 1.5));
    vec3 p = vec3(f.x * S.x, (1.0 - f.y) * S.y, 0.0);
    float tx = d.x > 0.0 ? (S.x - p.x) / max(d.x, 1e-4) : p.x / max(-d.x, 1e-4);
    float ty = d.y > 0.0 ? (S.y - p.y) / max(d.y, 1e-4) : p.y / max(-d.y, 1e-4);
    float tz = S.z / d.z;
    float tm = min(tx, min(ty, tz));
    vec3 q = p + d * tm;
    float far = smoothstep(120.0, 170.0, dist);
    vec3 room = vec3(0.16, 0.145, 0.13);                        // вдали - средний цвет комнаты, без выборок из атласа
    if (far < 0.99) {
        vec2 tuv; float ci;
        if (tm == tz) { ci = 0.0; tuv = vec2(q.x / S.x, 1.0 - q.y / S.y); }
        else if (tm == tx) {
            if (d.x < 0.0) { ci = 1.0; tuv = vec2(q.z / S.z, 1.0 - q.y / S.y); }
            else { ci = 2.0; tuv = vec2(1.0 - q.z / S.z, 1.0 - q.y / S.y); }
        } else {
            if (d.y < 0.0) { ci = 3.0; tuv = vec2(q.x / S.x, 1.0 - q.z / S.z); }
            else { ci = 4.0; tuv = vec2(q.x / S.x, q.z / S.z); }
        }
        vec3 rm = pow(textureGrad(texture2, (vec2(ci, row) + clamp(tuv, 0.012, 0.988)) / vec2(6.0, 10.0), gx, gy).rgb, vec3(2.2));
        float tf = (S.z * (shop ? 0.30 : 0.45)) / d.z;          // мебель и манекены - плоский слой в глубине комнаты
        if (tf < tm) {
            vec3 qf = p + d * tf;
            vec4 fc = textureGrad(texture2, (vec2(5.0, row) + clamp(vec2(qf.x / S.x, 1.0 - qf.y / S.y), 0.012, 0.988)) / vec2(6.0, 10.0), gx, gy);
            rm = mix(rm, pow(fc.rgb, vec3(2.2)), fc.a);
        }
        if (office || home) rm *= mix(vec3(1.0), vec3(0.86 + 0.28 * fract(h * 5.1), 0.86 + 0.28 * fract(h * 9.7), 0.86 + 0.28 * fract(h * 13.3)), 0.7);
        room = mix(rm, room, far);
    }
    vec3 dayL = (skyCol * 0.62 + sunCol * 0.05) * mix(1.0, 0.45, clamp(q.z / S.z, 0.0, 1.0));
    vec3 rc = room * (dayL + lampK * lamp);
    if ((office || home) && fract(h * 3.7) < 0.30 && f.y < 0.22 + 0.45 * fract(h * 7.9)) {      // опущенная штора
        vec3 bc = mix(vec3(0.62, 0.62, 0.58), vec3(0.50, 0.44, 0.36), step(0.5, fract(h * 11.3)));
        rc = mix(rc, bc * (mix(gndCol, skyCol, 0.7) + sunCol * 0.2 + on * lamp * 0.7), 0.93);
    }
    float ndv = max(dot(-V, N), 0.0);
    float base = office ? 0.50 : (mall ? 0.34 : (home ? 0.44 : 0.08));
    float fres = mix(base, base * 0.3, on) + (1.0 - base) * 0.6 * pow(1.0 - ndv, 3.0);
    if ((shop || lobby) && envOn > 0.5) {                        // в витрине отражается небо
        vec3 Rr = reflect(V, N);
        lit = mix(lit, skyPano(Rr), (0.30 + 0.5 * pow(1.0 - ndv, 3.0)) * smoothstep(-0.12, 0.10, Rr.y) * (1.0 - 0.7 * on));
        fres = max(fres, 0.16 * (1.0 - 0.6 * on));
    }
    return mix(rc, lit, fres);
}

float shadowAt(float ndl) {
    vec3 p = vLS.xyz / vLS.w * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
    float bias = mix(0.0009, 0.00025, clamp(ndl, 0.0, 1.0));
    // шаг 5.13: 4 x 4 выборки с плавными весами - край тени без "лесенки" (заметной при низком зимнем солнце)
    vec2 tc = p.xy / shadowTexel - 0.5, f = fract(tc);
    vec2 b0 = (floor(tc) + 0.5) * shadowTexel;
    float s = 0.0;
    float e = min(min(p.x, 1.0 - p.x), min(p.y, 1.0 - p.y));
    if (shQ == 0) {      // шаг 5.20: телефон - 4 выборки вместо 16
        float a = step(p.z - bias, texture(shadowMap, b0).r), b = step(p.z - bias, texture(shadowMap, b0 + vec2(shadowTexel, 0.0)).r);
        float c = step(p.z - bias, texture(shadowMap, b0 + vec2(0.0, shadowTexel)).r), d = step(p.z - bias, texture(shadowMap, b0 + vec2(shadowTexel)).r);
        return mix(1.0, mix(mix(a, b, f.x), mix(c, d, f.x), f.y), smoothstep(0.0, 0.05, e));
    }
    for (int x = -1; x <= 2; x++) {
        float wx = x == -1 ? 1.0 - f.x : (x == 2 ? f.x : 1.0);
        for (int y = -1; y <= 2; y++) {
            float wy = y == -1 ? 1.0 - f.y : (y == 2 ? f.y : 1.0);
            s += wx * wy * step(p.z - bias, texture(shadowMap, b0 + vec2(x, y) * shadowTexel).r);
        }
    }
    s /= 9.0;
    return mix(1.0, s, smoothstep(0.0, 0.05, e));
}

void main() {
    if (cutB.w > 0.5) {
        if (vPos.y > cutB.z) {
            vec2 cd = vPos.xz - cutA.xy;
            if (abs(cd.x * cutA.z + cd.y * cutA.w) < cutB.x && abs(cd.y * cutA.z - cd.x * cutA.w) < cutB.y) discard;
        }
        if (cutC.z > 0.0) {
            vec2 ce = vPos.xz - cutC.xy;
            if (abs(ce.x * cutA.z + ce.y * cutA.w) < cutC.z && abs(ce.y * cutA.z - ce.x * cutA.w) < cutC.w) discard;
        }
    }
    gUV = uvIn();
    vec4 t = texture(texture0, vUV);
    float dist = length(vRel);
    // производные считаем вне ветвлений
    vec3 dpx = dFdx(vRel), dpy = dFdy(vRel);       // шаг 5.47: от камеры - иначе в Швейцарии и Пекине (20 км от начала координат) производные - шум
    vec2 dux = dFdx(vUV), duy = dFdy(vUV);
    // шаг 5.55: окно - не картинка на стене, а проём. Луч взгляда входит в стену и идёт вглубь на 14 см: если он всё ещё в
    // проёме (по маске окна) - видно стекло и раму, сдвинутые вглубь; если упёрся в край проёма - виден откос (бок стены).
    // При взгляде вдоль фасада ближний край рамы скрывается за углом стены, дальний откос раскрывается - как у настоящего окна
    if ((mode & 16) != 0 && dist < 75.0 && oldLook < 0.5) {
        vec3 Ng = normalize(cross(dpx, dpy)); if (dot(Ng, vRel) > 0.0) Ng = -Ng;
        vec3 r1 = cross(dpy, Ng), r2 = cross(Ng, dpx);
        float det = dot(dpx, r1);
        if (abs(det) > 1.0e-12 && textureGrad(texture1, vUV, dux, duy).r > 0.5) {
            vec3 gU = (r1 * dux.x + r2 * duy.x) / det, gV = (r1 * dux.y + r2 * duy.y) / det;
            vec3 Vd = normalize(vRel);
            vec3 dp = Vd * (0.14 * (1.0 - smoothstep(50.0, 75.0, dist)) / max(dot(-Vd, Ng), 0.16));
            vec2 sh = vec2(dot(gU, dp), dot(gV, dp));
            vec2 uv2 = vUV + sh;
            if (textureGrad(texture1, uv2, dux, duy).r > 0.5) {
                gUV = uv2;
                t = textureGrad(texture0, uv2, dux, duy);
            } else {                                        // откос: цвет стены рядом с проёмом, в тени проёма
                bool sideHit = textureGrad(texture1, vUV + vec2(sh.x, 0.0), dux, duy).r < 0.5;
                // на сколько луч углубился до встречи с откосом: половинное деление по маске
                float ka = 0.0, kb = 1.0;
                for (int i = 0; i < 5; i++) { float km = 0.5 * (ka + kb); if (textureGrad(texture1, vUV + sh * km, dux, duy).r > 0.5) ka = km; else kb = km; }
                gUV = vUV + sh * kb + normalize(sh) * 0.006;
                t = textureGrad(texture0, gUV, dux, duy);
                float deep = kb;                           // 0 у наружной кромки, 1 у рамы
                float k = sideHit ? 0.80 : (dp.y > 0.0 ? 0.56 : 1.04);      // бок; низ перемычки (в тени); верх подоконной части (на свету)
                t.rgb *= k * (1.0 - 0.22 * deep);
                if (!sideHit && dp.y <= 0.0) t.rgb = mix(t.rgb, vec3(0.80, 0.80, 0.78), 0.55);
            }
        }
    }
    // шаг 5.51: рельефные текстуры (Parallax Occlusion Mapping). Луч взгляда идёт вглубь поверхности по карте высот, пока не
    // упрётся в камень: швы кладки и брусчатки действительно утоплены, камни перекрывают друг друга, а при взгляде вдоль
    // стены видны их бока. Потом такой же луч идёт к солнцу - выступы бросают тень в швы. Наклон берётся из той же карты
    float pomShade = 1.0; vec3 pomN = vec3(0.0);
    float pomH = 1.0;               // шаг 5.64: высота рельефа в точке (1 - верх камня, 0 - дно шва): в швах растёт мох
    if (pomSel.x > 0.5 && pomSel.x < 3.5 && dist < 45.0) {
        vec3 pch = pomSel.x < 1.5 ? vec3(1.0, 0.0, 0.0) : (pomSel.x < 2.5 ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0));
        vec3 Ng = normalize(cross(dpx, dpy)); if (dot(Ng, vRel) > 0.0) Ng = -Ng;
        vec3 r1 = cross(dpy, Ng), r2 = cross(Ng, dpx);
        vec3 Tg = r1 * dux.x + r2 * duy.x, Bg = r1 * dux.y + r2 * duy.y;
        float im = inversesqrt(max(max(dot(Tg, Tg), dot(Bg, Bg)), 1.0e-14));
        Tg *= im; Bg *= im;
        float uvPerM = max(length(dux) / max(length(dpx), 1.0e-6), length(duy) / max(length(dpy), 1.0e-6));
        vec3 Vd = normalize(-vRel);
        vec3 vt = vec3(dot(Vd, Tg), dot(Vd, Bg), max(dot(Vd, Ng), 0.10));
        float fadeP = 1.0 - smoothstep(26.0, 45.0, dist);
        float depthUV = pomSel.y * uvPerM * fadeP;
        float nL = mix(40.0, 12.0, vt.z), stepH = 1.0 / nL, curH = 1.0;
        vec2 stepUV = -vt.xy / vt.z * depthUV / nL, uv = vUV;
        float h = dot(textureGrad(pomMap, uv, dux, duy).rgb, pch);
        for (int i = 0; i < 40; i++) {
            if (curH <= h) break;
            uv += stepUV; curH -= stepH;
            h = dot(textureGrad(pomMap, uv, dux, duy).rgb, pch);
        }
        {   // уточнение: между последним шагом «над камнем» и первым «под камнем» - по прямой
            vec2 uvB = uv - stepUV;
            float hB = dot(textureGrad(pomMap, uvB, dux, duy).rgb, pch);
            float a = h - curH, b = (curH + stepH) - hB;
            float k = clamp(a / max(a + b, 1.0e-5), 0.0, 1.0);
            uv = mix(uv, uvB, k); h = mix(h, hB, k);
        }
        t = textureGrad(texture0, uv, dux, duy);
        pomH = mix(1.0, h, fadeP);
        // тень от выступов: луч к солнцу
        vec3 lt = vec3(dot(sunDir, Tg), dot(sunDir, Bg), dot(sunDir, Ng));
        if (lt.z > 0.02) {
            float occ = 0.0;
            vec2 lUV = lt.xy / max(lt.z, 0.18) * depthUV;
            for (int i = 1; i <= 10; i++) {
                float f = float(i) / 10.0, hr = h + (1.0 - h) * f;
                float hs = dot(textureGrad(pomMap, uv + lUV * (hr - h), dux, duy).rgb, pch);
                occ = max(occ, (hs - hr) * (1.0 - f * 0.5) * 9.0);
            }
            pomShade = 1.0 - 0.62 * clamp(occ, 0.0, 1.0) * fadeP;
        }
        pomShade *= mix(1.0, 0.55 + 0.45 * smoothstep(0.0, 0.45, h), fadeP);      // в глубине шва темнее и без солнца
        // наклон поверхности из карты высот
        float e = 0.0016;
        float hx = dot(textureGrad(pomMap, uv + vec2(e, 0.0), dux, duy).rgb - textureGrad(pomMap, uv - vec2(e, 0.0), dux, duy).rgb, pch);
        float hy = dot(textureGrad(pomMap, uv + vec2(0.0, e), dux, duy).rgb - textureGrad(pomMap, uv - vec2(0.0, e), dux, duy).rgb, pch);
        float sk = pomSel.y * uvPerM / (2.0 * e) * fadeP;
        pomN = -(Tg * hx + Bg * hy) * clamp(sk, 0.0, 6.0);
        float pl = length(pomN); if (pl > 1.6) pomN *= 1.6 / pl;
    }
    if ((mode & 1) != 0) {
        float thr = mix(0.42, 0.16, clamp(dist / 160.0, 0.0, 1.0));
        if (surf == 4) thr = mix(0.22, 0.08, clamp(dist / 60.0, 0.0, 1.0));      // шаг 5.66: наклейки на асфальте - под острым углом тонкая трещина рассыпалась на штрихи
        if (t.a < thr) discard;
    }
    float fog = 1.0 - exp(-pow(dist * fogDensity, 2.0));
    if (viewFar > 1.0) fog = max(fog, smoothstep(viewFar * 0.70, viewFar * 0.98, dist));
    vec3 alb = pow(t.rgb * vCol.rgb * matTint, vec3(2.2)) * pomShade;
    vec3 waterCol = vec3(0.0);
    if ((mode & 16384) != 0) {
        // шаг 5.54: одна вода для горной реки, порогов, водопада и озера. Лента воды лежит в русле; координаты текстуры -
        // метры поперёк (x, ноль на оси) и вдоль течения (y), цвет вершины: R - полуширина русла / 200 м, G - бурность
        // (0 - озеро, 1 - горный поток), B - глубина / 8 м. Сквозь воду видно галечное дно (у берегов, где мелко, - ясно,
        // на глубине его съедает бирюзовая ледниковая муть), сверху - отражение неба и тёмных берегов по Френелю,
        // блик солнца, рябь, бегущая по течению; чем круче уклон и чем бурнее поток, тем больше пены.
        vec3 Ng = normalize(vN); if (Ng.y < 0.0) Ng = -Ng;
        float steep = 1.0 - smoothstep(0.74, 0.992, Ng.y);
        float rough = vCol.g, hwid = max(vCol.r * 200.0, 1.0), dep0 = 0.4 + vCol.b * 8.0;
        float x = vUV.x, y = vUV.y;
        // шаг 5.58: река в деревне текла 0,25 м/с - почти стояла. Теперь ~1,5 м/с (бурность 0,24), поток и водопад - до 10 м/с, озеро стоит
        float sp = (0.05 + min(rough, 0.3) * 6.2 + max(rough - 0.3, 0.0) * 1.4) * (0.9 + 2.5 * steep);              // скорость течения, м/с
        float tf = timeS * sp;
        vec3 Vw = vRel / max(dist, 0.001);
        // рябь: наклон поверхности - разность шума в соседних точках (две волны разного размера, сносятся течением)
        float fadeN = 1.0 / (1.0 + dist * 0.012);
        vec2 q1 = vec2(x * 0.55, y * 0.38 - tf * 0.38), q2 = vec2(x * 1.9 + 3.1, y * 1.3 - tf * 1.5 + timeS * 0.11);
        vec2 q0 = vec2(x * 0.11 + timeS * 0.03, y * 0.09 - tf * 0.05);
        float e = 0.12;
        float n1 = vnoise(q1), n2 = vnoise(q2), n0 = vnoise(q0);
        vec2 gr = vec2(vnoise(q1 + vec2(e, 0.0)) - n1, vnoise(q1 + vec2(0.0, e)) - n1) * 1.0
                + vec2(vnoise(q2 + vec2(e, 0.0)) - n2, vnoise(q2 + vec2(0.0, e)) - n2) * 0.45
                + vec2(vnoise(q0 + vec2(e, 0.0)) - n0, vnoise(q0 + vec2(0.0, e)) - n0) * 1.6;
        gr *= (0.55 + 1.6 * rough + 2.0 * steep) * fadeN / e * 0.16;
        // оси ленты в мире: поперёк и вдоль течения
        vec3 dp1 = dFdx(vRel), dp2 = dFdy(vRel); vec2 du1 = dFdx(vUV), du2 = dFdy(vUV);
        vec3 Tw = dp1 * du2.y - dp2 * du1.y, Bw = dp2 * du1.x - dp1 * du2.x;
        float tl = length(Tw), bl = length(Bw);
        Tw = tl > 1e-9 ? Tw / tl : vec3(1.0, 0.0, 0.0); Bw = bl > 1e-9 ? Bw / bl : vec3(0.0, 0.0, 1.0);
        if (dot(cross(Tw, Bw), Ng) < 0.0) Tw = -Tw;
        vec3 Nw = normalize(Ng - Tw * gr.x - Bw * gr.y);
        float cosV = clamp(dot(Nw, -Vw), 0.0, 1.0);
        float fres = min(0.045 + 0.955 * pow(1.0 - cosV, 5.0), 0.78);
        vec3 R = reflect(Vw, Nw); if (R.y < 0.02) R.y = 0.02 + (0.02 - R.y) * 0.3; R = normalize(R);
        vec3 skyR = skyLin(mix(fogCol, zenithCol, pow(clamp(R.y, 0.0, 1.0), 0.55)));
        if (envOn > 0.5) skyR = mix(skyR, skyPano(R), 0.75);
        float dayK = clamp(sunDir.y * 4.0, 0.0, 1.0) * (1.0 - night);
        vec3 lightW = sunCol * max(sunDir.y, 0.0) * 0.85 + mix(gndCol, skyCol, 0.85);
        // у горизонта в воде отражаются не облака, а тёмные берега: лес и скалы
        vec3 bankR = vec3(0.050, 0.075, 0.050) * lightW;
        vec3 refl = mix(bankR, skyR, smoothstep(0.05, 0.42, R.y + (n0 - 0.5) * 0.10));
        // дно: галька; луч взгляда преломляется, поэтому дно сдвинуто тем сильнее, чем глубже
        float ax = clamp(abs(x) / hwid, 0.0, 1.0);
        float depth = dep0 * (1.0 - ax * ax * ax) * (1.0 - 0.75 * steep) + 0.03;
        vec3 Vr = refract(Vw, Nw, 0.75); if (dot(Vr, Vr) < 0.01) Vr = Vw;
        float path = depth / max(-Vr.y, 0.35);
        vec2 bp = vPos.xz + Vr.xz * path;
        float pk = 1.0 / (1.0 + dist * 0.02);                             // вдали галька сливается в ровный тон
        float peb = mix(0.5, texture(groundMap, bp * 0.19).b, pk), peb2 = mix(0.5, texture(groundMap, bp * 0.043 + 0.3).b, sqrt(pk));
        vec3 bed = mix(vec3(0.21, 0.20, 0.17), vec3(0.46, 0.45, 0.40), peb) * (0.70 + 0.60 * peb2);
        float caust = 0.80 + 0.55 * smoothstep(0.35, 0.80, vnoise(bp * 1.7 + gr * 3.0 + vec2(timeS * 0.25, -tf * 0.3))) * dayK * exp(-depth * 0.5);
        vec3 trans = exp(-path * vec3(0.95, 0.30, 0.34));                  // красное гаснет первым: вода зеленеет с глубиной
        vec3 scat = mix(vec3(0.034, 0.150, 0.152), vec3(0.066, 0.238, 0.218), clamp(n1 * 0.6 + 0.2 + 0.25 * rough, 0.0, 1.0));
        // на глубине вода темнее и синее (озеро: светлая кайма мелководья, тёмная середина), по ней ходят пятна ряби
        float deepK = smoothstep(2.2, 6.5, depth);
        scat = mix(scat, vec3(0.016, 0.085, 0.110), deepK * 0.80) * (0.86 + 0.28 * n0);
        vec3 body = (bed * caust * trans + scat * (1.0 - trans.g)) * lightW;
        vec3 wc = mix(body, refl, fres);
        // блик солнца
        float shin = mix(420.0, 60.0, clamp(rough + steep, 0.0, 1.0));
        wc += sunCol * pow(max(dot(R, sunDir), 0.0), shin) * (0.5 + shin * 0.012) * dayK;
        // пена: струи на крутом, буруны на порогах, кайма у берегов
        float jets = vnoise(vec2(x * 0.75, y * 0.070 - tf * 0.11)) * 0.55 + vnoise(vec2(x * 0.30 + 4.0, y * 0.14 - tf * 0.17)) * 0.30
                   + vnoise(vec2(x * 1.7, y * 0.30 - tf * 0.33)) * 0.15;
        float rip = n2 * 0.6 + vnoise(vec2(x * 0.55 + 1.7, y * 1.15 - tf * 0.9)) * 0.4;
        float edge = smoothstep(hwid - 2.6, hwid - 0.4, abs(x)) * (0.12 + 0.88 * rough);
        float fk = clamp(rough * 1.15 - 0.12, 0.0, 1.0);
        float foam = smoothstep(0.80 - 0.66 * steep - 0.16 * fk, 0.94 - 0.42 * steep - 0.10 * fk, jets * 0.75 + rip * 0.25 + edge * 0.30) * (0.25 + 0.75 * max(fk, steep));
        foam = max(foam, steep * (0.55 + 0.45 * jets));
        foam = max(foam, edge * smoothstep(0.45, 0.75, rip) * 0.8);
        waterCol = mix(wc, vec3(0.80, 0.86, 0.88) * (0.72 + 0.28 * jets) * lightW, clamp(foam, 0.0, 1.0));
        alb = vec3(0.1);
    }
    if ((mode & 8) != 0 && (mode & 4096) == 0 && season.w > 0.5) {        // листва по временам года (4096 - хвоя: вечнозелёная): желтеет, облетает, весной распускается
        bool leaf = t.g > t.b * 1.25 && t.g > t.r * 0.93;
        if (season.y > 0.97 && !(t.r > t.g * 1.10 && t.r + t.g + t.b < 1.05)) leaf = true;      // зимой остаются только тёмные веточки
        if (leaf) {
            float th = vCol.a;
            if (season.y > 0.0) {
                float hh = hash(floor(vUV * 28.0) + th * 17.0);
                if (hh < clamp(season.y * 1.5 - th * 0.5, 0.0, 1.0)) discard;
            }
            float au = clamp(season.x * 1.7 - th * 0.7, 0.0, 1.0);
            if (au > 0.0) {
                float t2 = fract(th * 7.31); t2 *= t2;
                vec3 ac = t2 < 0.5 ? mix(vec3(0.80, 0.66, 0.16), vec3(0.82, 0.48, 0.13), t2 * 2.0) : mix(vec3(0.82, 0.48, 0.13), vec3(0.58, 0.22, 0.10), t2 * 2.0 - 1.0);
                float lv = 0.30 + 1.45 * lum(t.rgb);
                float spot = smoothstep(0.2, 0.8, hash(floor(vUV * 9.0) + th * 5.0) + au - 0.5);       // желтеет не всё сразу
                alb = mix(alb, pow(ac * lv * (0.8 + 0.3 * vCol.g), vec3(2.2)), 0.88 * au * mix(spot, 1.0, au));
            }
            alb *= mix(vec3(1.0), vec3(1.10, 1.28, 0.78), season.z);
        }
    }

    if ((mode & 256) != 0) {            // аддитивные пятна света (на мокром асфальте ярче)
        finalColor = vec4(t.rgb * vCol.rgb * emissiveK * (1.0 - fog) * (1.0 + wet * 0.8 + snow * 1.1), 1.0);     // на снегу и мокром асфальте пятна света ярче
        return;
    }
    if ((mode & 4) != 0) {              // крупномасштабная вариация, чтобы не было видно повторов плитки
        float m = lum(texture(texture0, vUV * 0.136).rgb) + lum(texture(texture0, vUV * 0.04 + 0.37).rgb);
        alb *= clamp(0.55 + 0.45 * m / (2.0 * avgLum), 0.6, 1.5);
    }
    // шаг 5.64: следы времени. Текстуры - чистые снимки материалов, поэтому мир выглядел только что построенным. Здесь поверх
    // них кладётся то, что делает с поверхностью время: потёки под подоконниками, забрызганный цоколь, зелень на северной стороне,
    // панели разного оттенка, выгоревшие и тёмные участки асфальта, масляные пятна, стёртая разметка, мох в швах плитки, ржавчина,
    // облупившаяся краска, выгоревшее дерево, мох на крышах, пыль и грязь на машинах. Всё считается из места точки в мире -
    // новых картинок нет, рисунок не повторяется и не «плывёт» при движении камеры.
    // шаг 5.65: опавшие листья. Осенью на газонах, тротуарах и (редко) на асфальте лежат листья: жёлтые, рыжие, бурые, пятнами
    // гуще и реже. Вблизи - отдельные листья (два слоя клеток по 17 см), вдали - общий оттенок той же густоты. Зимой без снега
    // листья бурые. Только в Самаре (в других местах свои деревья и свой климат), на низкой графике не рисуются
    // шаг 5.66: песок и пыль у бортового камня. Вдоль камня лежит полоса (worldgen, curb::emitBand), в прозрачности вершин -
    // расстояние до камня. Песок лежит неровным языком: где-то широко, где-то его смело. Считается до листьев - листья лежат сверху
    float kerbSand = 0.0;
    if (surf == 2 && vCol.a < 0.995 && wear.y > 0.001 && (mode & (1024 | 2048 | 256 | 2 | 8 | 16384)) == 0 && dist < 380.0 && abs(vPos.x) < 4500.0 && abs(vPos.z) < 6000.0) {
        vec2 kp = vPos.xz;
        float kb = 1.0 - vCol.a;
        float sn = vnoise(kp * 1.9 + 5.0) * 0.60 + vnoise(kp * 8.5 + 2.0) * 0.40;
        float lane = 0.08 + 0.92 * smoothstep(0.25, 0.70, vnoise(kp * 0.11 + 31.0));
        kerbSand = smoothstep(0.28, 0.85, kb * (0.45 + 1.15 * lane) + (sn - 0.5) * 0.70) * wear.y * (1.0 - smoothstep(280.0, 380.0, dist));
        vec3 sandC = vec3(0.37, 0.315, 0.225) * mix(1.0, 0.85, clamp(wet, 0.0, 1.0)) * (0.78 + 0.44 * vnoise(kp * 27.0));
        if (dist < 14.0) sandC *= 1.0 + (hash(floor(kp * 85.0)) - 0.5) * 0.22 * (1.0 - dist / 14.0);       // вблизи - зерно
        alb = mix(alb, sandC, clamp(kerbSand * 0.80, 0.0, 0.85));
    }
    if (leafFall.x > 0.02 && surf >= 1 && surf <= 3 && shQ > 0 && dist < 70.0 && abs(vPos.x) < 4500.0 && abs(vPos.z) < 6000.0
        && (mode & (1024 | 2048 | 256 | 2 | 8 | 16384)) == 0) {
        float lfK = smoothstep(0.02, 0.45, leafFall.x) * (surf == 1 ? 0.60 : surf == 3 ? 0.38 : 0.11);
        lfK *= 0.22 + 0.78 * smoothstep(0.25, 0.75, vnoise(vPos.xz * 0.23 + 17.0));
        if (surf == 2) lfK = min(0.78, lfK * (1.0 + 9.0 * (1.0 - vCol.a)));        // шаг 5.66: к бортовому камню листья сметает
        float late = leafFall.y;
        float fineL = 1.0 - smoothstep(14.0, 34.0, dist);
        float farL = 1.0 - smoothstep(45.0, 70.0, dist);
        vec3 lfAvg = mix(vec3(0.50, 0.35, 0.09), vec3(0.25, 0.17, 0.08), late);
        alb = mix(alb, lfAvg, 0.19 * lfK * (1.0 - fineL) * farL);
        if (fineL > 0.0) {
            for (int k = 0; k < 2; k++) {
                vec2 g = vPos.xz / 0.17 + float(k) * 37.3;
                vec2 ci = floor(g);
                float pr = hash(ci + 4.9 + float(k) * 3.0);
                if (pr < lfK) {
                    vec2 hh = hash2(ci + 1.3), d = fract(g) - (0.27 + 0.46 * hh);
                    float an = pr * 613.0, ca = cos(an), sa = sin(an);
                    vec2 rd = vec2(d.x * ca + d.y * sa, -d.x * sa + d.y * ca);
                    float m = 1.0 - smoothstep(0.17, 0.23, length(rd * vec2(1.0, 1.75)));
                    float tone = hash(ci + 8.1);
                    vec3 lc = tone < 0.45 ? vec3(0.62, 0.47, 0.08) : tone < 0.80 ? vec3(0.58, 0.29, 0.06) : vec3(0.30, 0.19, 0.08);
                    lc = mix(lc, vec3(0.26, 0.17, 0.08), late * 0.8) * (0.75 + 0.5 * hh.x) * (1.0 - 0.35 * smoothstep(0.0, 0.03, 0.03 - abs(rd.y)));
                    alb = mix(alb, lc, m * fineL);
                }
            }
        }
    }
    float wearOil = 0.0, wearGloss = 1.0, lowSpot = 0.5;
    if (wear.y > 0.001 && (mode & (1024 | 2048 | 256 | 2 | 8 | 16384)) == 0 && surf != 5 && dist < 380.0) {
        float wk = wear.y * (1.0 - smoothstep(280.0, 380.0, dist));
        float nearW = 1.0 - smoothstep(55.0, 130.0, dist);
        float fineW = 1.0 - smoothstep(16.0, 42.0, dist);
        vec3 Nw = normalize(vN);
        bool swz = vPos.z > 15000.0;
        vec3 Pw = vec3(vPos.x, vPos.y, vPos.z - 20000.0 * floor(vPos.z / 20000.0 + 0.5));      // Швейцария и Пекин - в 20 км: числа должны быть небольшими
        bool vert = abs(Nw.y) < 0.5;
        float al = dot(Pw.xz, vec2(-Nw.z, Nw.x));
        vec2 q = vert ? vec2(al, Pw.y) : Pw.xz;
        float north = clamp(-Nw.z, 0.0, 1.0);                   // стена смотрит на север (север - в сторону -z)
        float low = (wear.w > 0.5 && !swz && vert) ? step(-0.6, Pw.y) : 0.0;
        int wt = int(wear.x + 0.5);
        if (surf == 4) {                                        // разметка: краска стёрта колёсами, местами до асфальта
            if (wt == 7 && vCol.g > 0.72) {                     // только светлая краска (в этом слое лежат ещё люки и заплаты)
                float w1 = vnoise(Pw.xz * 0.55 + 2.0), w2 = vnoise(Pw.xz * 8.0), w3 = vnoise(Pw.xz * 27.0);
                float worn = smoothstep(0.35, 0.85, w1) * wk;
                if (fineW > 0.0 && (w2 * 0.55 + w3 * 0.45) < (0.20 + 0.27 * worn) * fineW) discard;
                alb *= 1.0 - (0.30 * worn + 0.08 * wk) * (1.0 - 0.5 * fineW) - 0.12 * wk * w2;
            } else if (wt == 9) {                               // люки, решётки, заплаты и трещины (road_decal.png)
                if (vUV.y < 0.5) {                              // верхний ряд картинки - чугун: рыжеет пятнами, по краю сильнее
                    float r1 = wfbm(Pw.xz * 5.0 + 3.0), r2 = vnoise(Pw.xz * 31.0);
                    float old = vnoise(floor(Pw.xz * 0.5) + 9.0);                           // у каждого люка свой возраст
                    float rust = smoothstep(0.42, 0.72, r1 * 0.7 + r2 * 0.3 + (old - 0.5) * 0.5);
                    alb = mix(alb, vec3(0.20, 0.085, 0.035) * (0.6 + 0.8 * r2) * (0.4 + 2.2 * dot(alb, vec3(0.333))), rust * 0.62 * wk);
                } else if (vUV.x > 0.5) {                       // шаг 5.66: трещины залиты битумом - тёмно-серые, а не чёрные, как маркером
                    float tn = vnoise(Pw.xz * 7.0 + 13.0);
                    alb = mix(alb, vec3(0.034, 0.033, 0.032) * (0.75 + 0.9 * tn), 0.85 * wk);
                    wearGloss = mix(wearGloss, 1.6, wk);
                } else {                                        // заплаты: свежая темнее, старая выцвела
                    float age = vnoise(floor(Pw.xz * 0.35) + 4.0);
                    alb *= 1.0 + (age - 0.55) * 0.34 * wk;
                }
            }
        } else if (wt == 1) {                                   // стены: кирпич, панели, штукатурка, бетон
            float big = vnoise(q * vec2(0.11, 0.16) + 3.0), mid = vnoise(q * vec2(0.9, 0.55) + 17.0);
            alb *= 1.0 + ((big - 0.5) * 0.34 + (mid - 0.5) * 0.15 * nearW) * wk;
            if (vert) {
                if (wear.z > 0.5) {                             // панельный дом: каждая панель чуть своего оттенка
                    float ph = hash(floor(vUV * 4.0) + 7.0);
                    alb *= 1.0 + (ph - 0.5) * 0.15 * wk;
                    alb = mix(alb, alb * vec3(1.05, 1.0, 0.93), step(0.66, ph) * wk);
                    if (dist < 120.0) {                         // шаг 5.66: швы между панелями промазаны тёмным герметиком, неровно; под швом - подтёк
                        vec2 pu = vUV * 4.0, pf = fract(pu), pd = min(pf, 1.0 - pf);
                        vec2 fw = max(fwidth(pu), vec2(1.0e-5));
                        float sw = 0.0075 + 0.0065 * vnoise(vec2(al * 2.1 + 3.0, Pw.y * 2.3));
                        float sV = (1.0 - smoothstep(sw, sw + fw.x * 1.5, pd.x)) * clamp(sw * 2.0 / fw.x, 0.0, 1.0);
                        float sH = (1.0 - smoothstep(sw, sw + fw.y * 1.5, pd.y)) * clamp(sw * 2.0 / fw.y, 0.0, 1.0);
                        float under = (1.0 - smoothstep(0.0, 0.10 + 0.10 * vnoise(vec2(al * 5.0, floor(pu.y) * 1.7)), pf.y)) * smoothstep(0.35, 0.75, vnoise(vec2(al * 3.3, floor(pu.y) * 5.1 + 2.0)));
                        float seamK = (1.0 - smoothstep(70.0, 120.0, dist)) * wk;
                        if ((mode & 16) != 0 && textureGrad(texture1, vUV, dux, duy).r > 0.5) seamK = 0.0;       // по стеклу шов не идёт
                        alb *= 1.0 - 0.13 * under * seamK * nearW;
                        alb = mix(alb, alb * 0.36 + vec3(0.012), max(sV, sH) * 0.85 * seamK);
                    }
                }
                if (!swz) alb *= 1.0 + 0.07 * smoothstep(5.0, 32.0, Pw.y) * wk;      // верхние этажи выгорели, нижние запылены
                // дождевые потёки: узкие, вытянутые сверху вниз
                float s1 = vnoise(vec2(al * 4.3, Pw.y * 0.09 + 2.0)), s2 = vnoise(vec2(al * 1.3 + 9.0, Pw.y * 0.04));
                alb *= 1.0 - 0.32 * smoothstep(0.58, 0.88, s1 * 0.62 + s2 * 0.48) * wk * nearW;
                if ((mode & 16) != 0 && shQ > 0 && dist < 110.0) {       // под каждым окном - тёмный след от воды с подоконника
                    if (textureGrad(texture1, vUV, dux, duy).r < 0.5) {
                        float a1 = textureGrad(texture1, vUV - vec2(0.0, 0.020), dux, duy).r, a2 = textureGrad(texture1, vUV - vec2(0.0, 0.045), dux, duy).r;
                        float a3 = textureGrad(texture1, vUV - vec2(0.0, 0.075), dux, duy).r, a4 = textureGrad(texture1, vUV - vec2(0.0, 0.110), dux, duy).r;
                        float under = max(max(a1, a2 * 0.80), max(a3 * 0.55, a4 * 0.30));
                        float drip = 0.25 + 0.75 * smoothstep(0.25, 0.70, vnoise(vec2(al * 7.0, floor(vUV.y * 4.0) * 3.1 + 1.0)));
                        alb *= 1.0 - 0.52 * under * drip * wk * (1.0 - smoothstep(70.0, 110.0, dist));
                    }
                }
                if (low > 0.0) {                                // цоколь забрызган грязью, на северной стороне зеленеет
                    float edge = 0.50 + 0.65 * vnoise(vec2(al * 0.7, 3.0)) + (vnoise(q * 5.0) - 0.5) * 0.30 * nearW;
                    float sp = 1.0 - smoothstep(0.0, edge, Pw.y);
                    alb = mix(alb, alb * vec3(0.55, 0.50, 0.43) + vec3(0.012, 0.010, 0.007), sp * 0.62 * wk);
                    float moss = sp * north * smoothstep(0.45, 0.75, wfbm(q * vec2(1.1, 1.6) + 31.0));
                    alb = mix(alb, vec3(0.045, 0.070, 0.025), moss * 0.55 * wk);
                }
            } else {                                            // верх бордюров и плит, ступени: пятна грязи
                alb *= 1.0 - 0.18 * smoothstep(0.50, 0.80, vnoise(Pw.xz * 2.3 + 1.0)) * wk * nearW;
            }
        } else if (wt == 2) {                                   // асфальт: выгоревшие и тёмные участки, пыль, масляные пятна
            vec2 wp = Pw.xz;
            float b1 = vnoise(wp * 0.07 + 11.0), b2 = vnoise(wp * 0.41 + 5.0);
            alb *= 1.0 + ((b1 - 0.5) * 0.36 + (b2 - 0.5) * 0.17) * wk;
            wearGloss = mix(1.0, 0.35 + 1.3 * b2, wk);         // блеск неодинаковый: где-то асфальт накатан, где-то матовый
            alb = mix(alb, alb * vec3(1.07, 1.02, 0.93), smoothstep(0.55, 0.80, b1) * 0.6 * wk);
            wearGloss = mix(wearGloss, 0.25, kerbSand);       // шаг 5.66: песок у бордюра матовый
            if (nearW > 0.0) {
                float cs = wear.z > 0.5 ? 3.4 : 5.5;            // во дворах и на стоянках пятен больше
                vec2 g = wp / cs, ci = floor(g), hh = hash2(ci + 3.3);
                float pr = hash(ci + 9.7);
                float r = 0.045 + 0.085 * fract(pr * 13.7);
                float d = length(fract(g) - (0.2 + 0.6 * hh)) + (vnoise(wp * 4.0) - 0.5) * 0.06;
                float oil = (1.0 - smoothstep(r * 0.40, r, d)) * step(pr, wear.z > 0.5 ? 0.40 : 0.15);
                alb *= 1.0 - 0.55 * oil * wk * nearW;
                wearOil = oil * wk * nearW;
            }
        } else if (wt == 3) {                                   // плитка и брусчатка: пятна, мох в швах, тёмные следы жвачки
            vec2 wp = Pw.xz;
            float b1 = vnoise(wp * 0.13 + 4.0), b2 = vnoise(wp * 0.8 + 9.0);
            alb *= 1.0 + ((b1 - 0.5) * 0.28 + (b2 - 0.5) * 0.15 * nearW) * wk;
            wearGloss = mix(1.0, 0.40 + 1.2 * b2, wk);
            float seam = 1.0 - smoothstep(0.10, 0.45, pomH);
            float mossM = smoothstep(0.42, 0.70, wfbm(wp * 0.45 + 7.0));
            alb = mix(alb, vec3(0.050, 0.075, 0.022), seam * mossM * 0.75 * wk);
            if (fineW > 0.0 && shQ > 0) {
                vec2 g = wp / 0.7, ci = floor(g), hh = hash2(ci + 1.7);
                float d = length(fract(g) - (0.15 + 0.7 * hh)) * 0.7;
                float gum = (1.0 - smoothstep(0.016, 0.030, d)) * step(hash(ci + 5.1), 0.22) * smoothstep(0.30, 0.60, b2 + 0.1);
                alb *= 1.0 - 0.55 * gum * wk * fineW;
            }
        } else if (wt == 4) {                                   // крашеный металл: ржавчина пятнами и потёками, понизу сильнее
            float r1 = wfbm(q * 1.3 + 7.0), r2 = vnoise(q * 7.0), r3 = vnoise(vec2(q.x * 11.0, q.y * 0.6));
            float lowK = low > 0.0 ? 1.0 - smoothstep(0.0, 1.1, Pw.y) : 0.0;
            float rust = smoothstep(0.64, 0.80, r1 * 0.60 + r2 * 0.25 + r3 * 0.15 + lowK * 0.20 + (wear.z - 0.5) * 0.16);
            alb *= 1.0 + (r1 - 0.5) * 0.20 * wk;
            alb = mix(alb, vec3(0.19, 0.075, 0.030) * (0.55 + 0.9 * r2), rust * 0.78 * wk * max(nearW, 0.35) * (swz ? 0.25 : 1.0));
        } else if (wt == 5) {                                   // дерево: выгорает на солнце до серебристого, темнеет и зеленеет в тени
            float g1 = vnoise(q * vec2(0.35, 0.50) + 2.0), g2 = vnoise(q * vec2(2.1, 5.0) + 8.0);
            alb *= 1.0 + ((g1 - 0.5) * 0.38 + (g2 - 0.5) * 0.17 * nearW) * wk;
            float south = vert ? clamp(Nw.z, 0.0, 1.0) : 0.6 * step(0.0, Nw.y);
            alb = mix(alb, vec3(lum(alb)) * vec3(1.30, 1.22, 1.08) + 0.012, (0.14 + 0.34 * south) * (0.45 + 0.55 * g1) * wk);
            if (vert) {
                float s1 = vnoise(vec2(al * 5.5, Pw.y * 0.12 + 4.0));
                alb *= 1.0 - 0.30 * smoothstep(0.62, 0.90, s1) * wk * nearW;
                alb = mix(alb, vec3(0.032, 0.044, 0.024), north * smoothstep(0.50, 0.80, wfbm(q * 0.9 + 21.0)) * 0.24 * wk);
                if (low > 0.0) alb *= 1.0 - 0.38 * (1.0 - smoothstep(0.0, 0.55, Pw.y)) * wk;
            }
            if (wear.z > 0.5 && nearW > 0.0) {                  // крашеное дерево (скамейки, заборы): краска облупилась
                float pl = vnoise(q * 7.0 + 3.0) * 0.55 + vnoise(q * 23.0) * 0.45;
                float peel = smoothstep(0.58, 0.66, pl + (g1 - 0.5) * 0.30);
                alb = mix(alb, vec3(0.16, 0.13, 0.10) * (0.7 + 0.6 * g2), peel * wk * nearW);
            }
        } else if (wt == 6) {                                   // кровля: пятна, мох (на северных скатах и в горах его больше)
            vec2 wp = Pw.xz;
            float r1 = vnoise(wp * 0.21 + 6.0), r2 = vnoise(wp * 1.7 + 2.0);
            alb *= 1.0 + ((r1 - 0.5) * 0.30 + (r2 - 0.5) * 0.16 * nearW) * wk;
            float mossR = smoothstep(0.60, 0.80, wfbm(wp * 0.55 + 6.0) + north * 0.10 + (swz ? 0.03 : 0.0));
            alb = mix(alb, vec3(0.040, 0.048, 0.022) * (0.7 + 0.6 * r2), mossR * 0.45 * wk);
        } else if (wt == 7) {                                   // столбы, урны, ограждения: низ забрызган
            if (low > 0.0) {
                float sp = 1.0 - smoothstep(0.0, 0.45 + 0.5 * vnoise(vec2(al * 0.9, 5.0)), Pw.y);
                alb = mix(alb, alb * vec3(0.58, 0.53, 0.46) + vec3(0.010, 0.008, 0.006), sp * 0.50 * wk);
            }
        } else if (wt == 8) {                                   // машина: пыль по всему кузову и грязь понизу; зимой - соль и снежная каша
            float dn = vnoise(vUV * 37.0 + 3.0);                // рисунок привязан к самой машине, а не к месту в мире
            float dirt = wear.w > 1.5 ? 0.8 : 1.0 - smoothstep(0.12, 0.74 + 0.30 * dn, vCol.a);
            vec3 dust = mix(vec3(0.115, 0.095, 0.070), vec3(0.42, 0.42, 0.40), clamp(snow * 3.0, 0.0, 1.0));
            alb = mix(alb, dust * (0.8 + 0.4 * dn), clamp(dirt * 0.80 + 0.10 * (1.0 - clamp(wet * 1.5, 0.0, 1.0)), 0.0, 1.0) * wear.z * wk);      // шаг 5.66: дождь смывает пыль с кузова, грязь понизу остаётся
        }
    }
    vec3 col;
    float outA = 1.0;
    if ((mode & 1024) != 0) {           // интерьер помещения: свой ровный свет от потолочных ламп
        vec3 N = normalize(vN);
        if (!gl_FrontFacing) N = -N;
        float shd = 0.82 + 0.18 * max(N.y, 0.0) - 0.05 * step(N.y, -0.5) + 0.06 * N.x - 0.04 * N.z;
        if (abs(N.y) < 0.5) shd *= 0.86 + 0.14 * smoothstep(0.0, 0.5, vPos.y);
        col = alb * intLight * shd;
        if (rlN > 0) {
            vec2 q = vPos.xz - rlO.xy;
            vec2 lp = vec2(dot(q, rlU.xy), dot(q, rlU.zw));
            float ri = -1.0, edge = 1.0;
            if (vPos.y > rlO.z - 0.3 && vPos.y < rlO.w + 0.3)
                for (int i = 0; i < 6; i++) {
                    vec4 b = rlBox[i];
                    float e = min(min(lp.x - b.x, b.z - lp.x), min(lp.y - b.y, b.w - lp.y));
                    if (e > -0.056) { ri = float(i); edge = e; break; }
                }
            vec3 acc = vec3(0.0);
            for (int i = 0; i < 16; i++) {
                if (i >= rlN) break;
                if (abs(rlLamp[i].w - ri) > 0.5) continue;
                vec3 d = rlLamp[i].xyz - vPos;
                float r = length(d);
                float att = clamp(1.0 - r / rlCol[i].a, 0.0, 1.0);
                att = att * att / (1.0 + 0.10 * r * r);
                acc += rlCol[i].rgb * att * (0.30 + 0.70 * max(dot(N, d / max(r, 0.01)), 0.0));
            }
            float ao = 1.0;                     // углы темнее: у пола, у потолка, вдоль стен
            if (ri >= 0.0) {
                float hy = vPos.y - rlO.z;
                if (abs(N.y) < 0.5) ao = (0.74 + 0.26 * smoothstep(0.0, 0.55, hy)) * (0.84 + 0.16 * smoothstep(0.0, 0.40, rlO.w - hy));
                else ao = 0.72 + 0.28 * smoothstep(0.0, 0.60, edge);
            }
            col = alb * (intLight * 0.30 * shd + acc) * ao;
        }
        if ((mode & 2) != 0) col = alb * 1.9;       // экраны
    } else if ((mode & 2050) == 2050) { // мягкая тень под предметом
        col = vec3(0.0);
        outA = vCol.a;
        if (vUV.x > 1.5) {              // шаг 5.65: накатанные колеи. Лента лежит по полосе, u от 2 до 3 поперёк; две колеи - в 0,78 м от оси
            float u1 = (vUV.x - 2.256) / 0.105, u2 = (vUV.x - 2.744) / 0.105;
            float tr = exp(-u1 * u1) + exp(-u2 * u2);
            float tn = vnoise(vPos.xz * 0.045 + 3.0) * 0.65 + vnoise(vPos.xz * 0.37 + 9.0) * 0.35;
            outA = vCol.a * tr * (0.45 + 0.75 * tn) * (1.0 - smoothstep(170.0, 300.0, dist));
        }
    } else if ((mode & 2048) != 0) {    // стекло
        vec3 N = normalize(vN);
        float fr = pow(1.0 - abs(dot(N, normalize(-vRel))), 3.0);
        col = alb * (skyCol * 1.3 + sunCol * 0.08 + intLight * 0.12);
        if (envOn > 0.5) {                                          // шаг 5.53: витрины и стеклянные двери отражают небо с облаками
            vec3 Vg = normalize(vRel), Rg = reflect(Vg, dot(N, Vg) < 0.0 ? N : -N);
            col = mix(col, skyPano(Rg), (0.30 + 0.45 * fr) * smoothstep(-0.12, 0.10, Rg.y));
        }
        outA = clamp(vCol.a * (1.0 + 2.5 * fr), 0.0, 0.92);
        if (frost > 0.01 && abs(N.y) < 0.5 && dist < 70.0) {      // иней на витринах и окнах квартир
            vec2 fp = vec2(dot(vPos.xz, vec2(-N.z, N.x)), vPos.y);
            float low = 1.0 - smoothstep(0.35, 1.25, fract(vPos.y / 3.0) * 3.0);           // у нижнего края стекла инея больше
            float fm = frostMask(fp, clamp(0.62 * smoothstep(0.50, 0.85, vnoise(fp * 0.75 + 3.0)) + 0.80 * low, 0.0, 1.0)) * (1.0 - smoothstep(30.0, 60.0, dist));
            col = mix(col, vec3(0.82, 0.88, 0.95) * (skyCol * 1.5 + sunCol * 0.25 + gndCol + night * vec3(0.10, 0.09, 0.07)), fm);
            outA = max(outA, fm * 0.93);
        }
    } else if ((mode & 2) != 0) {
        col = alb * emissiveK;
    } else {
        vec3 N = normalize(normalize(vN) + pomN);
        float ndl;
        if ((mode & 8) != 0) {
            ndl = clamp(dot(N, sunDir) * 0.55 + 0.45, 0.0, 1.0);
        } else {
            if ((mode & 32) != 0 && !gl_FrontFacing) N = -N;
            ndl = max(dot(N, sunDir), 0.0);
        }
        // шаг 5.44: рельеф. Яркость текстуры читается как высота (швы кирпича, щели досок, зерно асфальта темнее - значит глубже),
        // нормаль наклоняется по её перепаду (метод Миккельсена для поверхностей без касательных). Свет и блик ложатся на «выпуклости»
        float bumpSpec = 0.0, pbrGloss = 0.0;
        bool rockB = pomSel.x > 8.5;        // шаг 5.57: валуны
        bool facB = pomSel.x > 6.5 && !rockB;         // шаг 5.54: кирпичный фасад с окнами - кладка между окнами тоже рельефная
        if ((facB ? (mode & (8 | 1 | 128)) == 0 : (detailK > 0.001 && (mode & (8 | 1 | 16 | 128)) == 0)) && surf != 5 && surf != 4 && dist < 46.0) {
            // шаг 5.54: у асфальта и кирпича высота - не яркость снимка, а настоящая карта смещений того же снимка
            // (Poly Haven): шов кладки утоплен, даже если раствор светлее кирпича; зерно и трещины асфальта - как в жизни
            bool pbr = pomSel.x > 3.5 && !rockB;
            vec3 pc2 = pomSel.x < 4.5 ? vec3(1.0, 0.0, 0.0) : ((pomSel.x < 5.5 || (facB && pomSel.x < 7.5)) ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0));
            float hgt, hx, hy, brickK = 1.0;
            if (pbr) {
                // на фасаде кирпич уложен плиткой 256 из 2048 точек - карта высот ложится на него точно, 8 раз на текстуру
                float ps8 = facB ? 8.0 : 1.0;
                vec2 puv = vUV * ps8;
                hgt = dot(texture(pomMap2, puv).rgb, pc2);
                hx = dot(texture(pomMap2, puv + dux * ps8).rgb, pc2) - hgt; hy = dot(texture(pomMap2, puv + duy * ps8).rgb, pc2) - hgt;
                if (facB) {                 // окна, перемычки над ними и подоконники - не кирпич: рядом с окном рельефа нет
                    vec2 o = vec2(0.014, 0.021), o2 = vec2(0.014, -0.021);
                    float mm = max(max(texture(texture1, vUV).r, texture(texture1, vUV + o).r),
                                   max(max(texture(texture1, vUV - o).r, texture(texture1, vUV + o2).r), texture(texture1, vUV - o2).r));
                    brickK = 1.0 - smoothstep(0.0, 0.3, mm);
                }
            } else {
                hgt = lum(t.rgb);
                hx = lum(texture(texture0, vUV + dux).rgb) - hgt; hy = lum(texture(texture0, vUV + duy).rgb) - hgt;
            }
            vec3 r1 = cross(dpy, N), r2 = cross(N, dpx);
            float det = dot(dpx, r1);
            vec3 grad = sign(det) * (hx * r1 + hy * r2);
            float fade = (1.0 - smoothstep(26.0, 46.0, dist)) * (facB ? brickK : detailK);
            vec3 pert = ((pbr || rockB) ? pomSel.y : 0.030) * fade * grad;      // вся шкала яркости - это 3 см высоты
            float pl = length(pert), lim = abs(det) * 0.85;
            if (pl > lim) pert *= lim / pl;
            N = normalize(abs(det) * N - pert);
            ndl = max(dot(N, sunDir), 0.0);
            vec3 Vb = normalize(-vRel);
            float nh = max(dot(N, normalize(Vb + sunDir)), 0.0);
            bumpSpec = pow(nh, 38.0) * 0.16 * fade * (0.35 + hgt);
            if (pbr) {
                bool asph = pomSel.x < 4.5;
                bumpSpec = asph ? pow(nh, 60.0) * 0.10 * fade * (0.25 + hgt) : pow(nh, 30.0) * 0.20 * fade * (0.25 + hgt);
                alb *= mix(1.0, (asph ? 0.86 : 0.66) + (asph ? 0.14 : 0.34) * smoothstep(0.0, 0.55, hgt), fade);       // в швах и выбоинах темнее
                pbrGloss = fade * (0.30 + 0.70 * hgt) * (asph ? 0.6 : 0.45);
            }
        }
        // шаг 5.45: объём земли. Земля, газоны, асфальт и плитка не идеально ровные: по карте неровностей (1024 x 1024) нормаль
        // наклоняется - крупные пологие бугры и ямы (карта растянута на 171 м) и мелкие кочки (на 23 м). Ямы темнее и на газоне
        // сочнее, бугры светлее и суше. Геометрия при этом не меняется: это свет и цвет, а не настоящие канавы.
        if (surf == 1 && vPos.z > 15000.0) {
            // шаги 5.46-5.47: Швейцария - склоны красятся в каждой точке экрана, а не по вершинам сетки. Вид гор - по мотивам
            // «Rainforest» Иниго Килеса: серо-сиреневые обрывы с вертикальными промоинами, лес - бугристый ковёр крон (освещённые
            // верхушки жёлто-зелёные, провалы между кронами сине-зелёные), даль уходит в синюю дымку.
            // В цвете вершин приходят только плавные маски: R - лес, G - затенение складок, B - галька у реки.
            vec3 Pl = vec3(vPos.x, vPos.y, vPos.z - 20000.0);                    // местные координаты: числа небольшие, шум не дрожит
            vec2 P2 = Pl.xz;
            float rel = vPos.y + 0.012 * vPos.x;
            float fmask = vCol.r, aoV = vCol.g * 1.25, grav = vCol.b;
            float n1 = vnoise(P2 * 0.0061 + 7.0), n2 = vnoise(P2 * 0.043 + 3.0), n3 = vnoise(P2 * 0.17 + 11.0), n4 = vnoise(P2 * 0.0193 + 1.7);
            float fine = 1.0 - smoothstep(250.0, 1100.0, dist);
            // шаг 5.61: мелкий шум, который не тянется по крутому склону (в координаты подмешана высота): им рвутся края
            // скал, снежников и осыпей - вблизи и с вертолёта границы резкие и подробные, а не размытые полосы
            vec2 Ps = P2 + Pl.y * vec2(0.83, -0.56);
            float dK = 1.0 - smoothstep(80.0, 700.0, dist);
            float dN = 0.5;
            if (dK > 0.01) dN = vnoise(Ps * 0.23) * 0.45 + vnoise(Ps * 0.71 + 5.0) * 0.33 + vnoise(Ps * 2.3 + 9.0) * 0.22 * (1.0 - smoothstep(30.0, 160.0, dist));
            // шаг 5.52: наклон склона берётся не с сетки (клетка 10-40 м), а из карты гор (7,8 м на точку): каждая промоина
            // и каждое ребро освещены сами по себе. Вогнутость из той же карты: лощины темнее, в них осыпи и языки снега
            float gully = 0.0, ridge = 0.0;
            if (terrRect.z > 0.0) {
                vec4 tm = texture(terrMap, (P2 - terrRect.xy) * terrRect.zw);
                vec2 tn = tm.rg * 2.0 - 1.0;
                N = normalize(mix(N, vec3(tn.x, sqrt(max(1.0 - dot(tn, tn), 0.002)), tn.y), tm.a));
                float cv = (tm.b - 0.5) * 2.0 * tm.a;
                gully = smoothstep(0.03, 0.40, cv); ridge = smoothstep(0.03, 0.40, -cv);
            }
            float geoS = 1.0 - N.y;                                              // крутизна склона
            // мелкие неровности луга: пологие бугры по общей карте неровностей (как в городах)
            vec4 rb = texture(reliefMap, vec2(P2.x * 0.8 + P2.y * 0.6, P2.y * 0.8 - P2.x * 0.6) * (1.0 / 171.0));
            vec4 ra = texture(reliefMap, P2 * (1.0 / 23.0));
            float nearF = 1.0 - smoothstep(50.0, 150.0, dist);
            vec2 gm = (ra.xy * 2.0 - 1.0) * nearF * 0.45 + (rb.xy * 2.0 - 1.0) * 1.0;
            float hh = mix(rb.b, ra.b, 0.35 * nearF);
            float farK = (1.0 - smoothstep(250.0, 800.0, dist)) * step(0.001, reliefK);      // вдали мелкие бугры сливаются (и не рябят)
            gm *= farK; hh = mix(0.5, hh, farK);
            // шаг 5.48: горы пологие и лесистые, скала - только пояса обрывов (склон круче 40 градусов)
            float rockK = smoothstep(mix(0.27, 0.315, dK), mix(0.40, 0.355, dK), geoS + (n3 - 0.5) * 0.05 * fine + (n2 - 0.5) * 0.07 + 0.05 * ridge - 0.03 * gully + (dN - 0.5) * 0.11 * dK);
            float fw = max(length(dpx), length(dpy));                            // размер точки экрана на склоне, м
            // порода: пять октав шума в объёме, вытянутого по вертикали, - от складок в десятки метров до трещин в метр.
            // Октава мельче точки экрана гаснет: вблизи камень резкий и подробный, вдали не рябит
            float ero = 0.5, erF = 0.5, crack = 1.0;
            if (rockK > 0.01) {
                vec3 q = Pl * vec3(0.036, 0.0135, 0.036);
                float amp = 0.5, fr = 0.036, sum = 0.0, nrm = 0.0;
                for (int o = 0; o < 5; o++) {
                    float k = 1.0 - smoothstep(0.30, 0.90, fw * fr);
                    float yi = floor(q.y), yf = q.y - yi; yf = yf * yf * (3.0 - 2.0 * yf);
                    float v = mix(vnoise(q.xz + yi * 17.3), vnoise(q.xz + (yi + 1.0) * 17.3), yf);
                    sum += amp * mix(0.5, v, k); nrm += amp;
                    if (o == 3) erF = mix(0.5, v, k);
                    if (o >= 1) crack = min(crack, mix(1.0, smoothstep(0.0, 0.16 + 0.05 * float(o), abs(2.0 * v - 1.0)), k));   // трещины: тонкие тёмные линии
                    q = vec3(q.x * 1.72 + q.z * 1.28, q.y * 2.15, q.z * 1.72 - q.x * 1.28) + 7.3;
                    fr *= 2.15; amp *= 0.58;
                }
                ero = sum / nrm;
            }
            // шаг 5.49: настоящая фактура камня. Снимок скалы накладывается с трёх сторон (чтобы не тянулся на отвесной стене)
            // в трёх размерах: плитка 97 м даёт крупные блоки и трещины, 23 м - средние, 5,1 м - мелкие сколы вблизи.
            // Из той же текстуры берётся наклон поверхности: каждая трещина и выступ освещены солнцем как объёмные
            float rLum = 0.5; vec3 rBump = vec3(0.0);
            if (rockK > 0.01) {
                vec3 tw = abs(N); tw *= tw; tw *= tw; tw /= (tw.x + tw.y + tw.z);
                float sc = 1.0 / 97.0;
                rLum = 0.0;
                for (int o = 0; o < 3; o++) {
                    vec3 pp = Pl * sc + float(o) * 0.37, gx = dpx * sc, gy = dpy * sc;
                    vec3 ta = vec3(0.5), tb = vec3(0.5), tc = vec3(0.5);
                    if (tw.x > 0.03) ta = textureGrad(rockMap, pp.zy, gx.zy, gy.zy).rgb;
                    if (tw.y > 0.03) tb = textureGrad(rockMap, pp.xz, gx.xz, gy.xz).rgb;
                    if (tw.z > 0.03) tc = textureGrad(rockMap, pp.xy, gx.xy, gy.xy).rgb;
                    float wt = o == 0 ? 0.40 : (o == 1 ? 0.35 : 0.25);
                    rLum += wt * (ta.r * tw.x + tb.r * tw.y + tc.r * tw.z);
                    vec2 na = ta.gb * 2.0 - 1.0, nb = tb.gb * 2.0 - 1.0, nc = tc.gb * 2.0 - 1.0;
                    rBump += (o == 0 ? 1.3 : 1.0) * (tw.x * vec3(0.0, -na.y, na.x) + tw.y * vec3(nb.x, 0.0, -nb.y) + tw.z * vec3(nc.x, -nc.y, 0.0));
                    sc *= 4.3;
                }
            }
            vec3 Nm = normalize(N - vec3(gm.x, 0.0, gm.y) * (1.0 - rockK) * 0.9);
            vec3 Nb = Nm;
            if (rockK > 0.01) {
                vec3 r1 = cross(dpy, N), r2 = cross(N, dpx);
                float det = dot(dpx, r1);
                vec3 grad = sign(det) * (dFdx(ero) * r1 + dFdy(ero) * r2);
                vec3 pert = 14.0 * rockK * grad;                                   // размах складок - метры
                float pl = length(pert), lim = abs(det) * 1.6;
                if (pl > lim) pert *= lim / pl;
                Nb = normalize(abs(det) * Nm - pert);
                Nb = normalize(Nb + rBump * rockK * 1.6);
            }
            // шаг 5.61: камень серый, как в Альпах (был розовато-сиреневый): светлый известняк на свету, сизый в расщелинах,
            // местами охристые потёки; пласты, зерно вблизи, зелень на полках
            float rTone = rLum * 0.72 + ero * 0.28;
            vec3 rock = mix(vec3(0.085, 0.088, 0.10), vec3(0.72, 0.69, 0.65), smoothstep(0.20, 0.68, rTone));
            rock = mix(rock, rock * vec3(1.12, 0.98, 0.80), smoothstep(0.50, 0.80, n1) * 0.55);
            rock = mix(rock, rock * vec3(0.80, 0.86, 0.96), smoothstep(0.55, 0.85, n4) * 0.45);
            float strata = vnoise(vec2(vPos.y * 0.085 + n1 * 6.0 + n4 * 2.5, 2.0)) * 0.6 + vnoise(vec2(vPos.y * 0.31 + n4 * 5.0, 9.0)) * 0.4;
            rock *= 0.84 + 0.32 * strata;
            rock *= 0.86 + 0.28 * smoothstep(0.30, 0.70, erF);
            rock *= 0.72 + 0.28 * crack;
            // зелень на скале: языки сверху вниз по расщелинам и пятна на полках - стена не сплошная, как на образце
            float vegN = vnoise(vec2(P2.x * 0.031 + P2.y * 0.017, vPos.y * 0.011) + 5.0) * 0.50 + vnoise(vec2(P2.x * 0.094 - P2.y * 0.061, vPos.y * 0.034)) * 0.32 + vnoise(P2 * 0.23) * 0.18;
            float veg = smoothstep(0.50, 0.62, vegN + (0.47 - geoS) * 1.1 + (0.5 - ero) * 0.6);
            rock = mix(rock, vec3(0.27, 0.29, 0.10) * (0.45 + 1.0 * erF), veg * 0.9);
            // луг: вблизи рисунок травы из текстуры, вдали тот же средний цвет - цвет не меняется с расстоянием
            float nearK = 1.0 - smoothstep(30.0, 160.0, dist);
            vec3 mead = mix(vec3(0.225, 0.325, 0.115), vec3(0.340, 0.410, 0.165), n2 * 0.5 + n4 * 0.5) * matTint;      // шаг 5.61: луг свежее, зеленее
            mead *= mix(1.0, clamp(lum(t.rgb) / max(avgLum, 0.05), 0.55, 1.5), nearK);
            mead *= (0.60 + 0.72 * hh) * mix(vec3(0.90, 0.98, 0.88), vec3(1.07, 1.03, 0.92), hh);   // в ямах темнее и сочнее
            // шаг 5.50: настоящий рисунок травы (снимок луга) в двух размерах - вблизи листья и стебли, дальше пятна
            vec3 gdA = texture(groundMap, P2 * (1.0 / 2.9)).rgb, gdB = texture(groundMap, vec2(P2.x * 0.8 + P2.y * 0.6, P2.y * 0.8 - P2.x * 0.6) * (1.0 / 13.0)).rgb;
            mead *= mix(1.0, 0.52 + 0.96 * gdA.r, 1.0 - smoothstep(14.0, 70.0, dist));
            mead *= mix(1.0, 0.72 + 0.56 * gdB.r, (1.0 - smoothstep(50.0, 260.0, dist)) * 0.8);
            // лес. Вокруг деревни - луга с перелесками (маска из вершин), дальше лесом заросло всё, кроме обрывов
            float rv = 28.0 * sin(0.011 * Pl.x) + 12.0 * sin(0.027 * Pl.x + 1.3), dR = Pl.z - rv;
            float meadowZ = (1.0 - smoothstep(430.0, 520.0, abs(Pl.x))) * smoothstep(-330.0, -270.0, dR) * (1.0 - smoothstep(330.0, 400.0, dR));
            float fK = smoothstep(0.40, 0.60, fmask + (n2 - 0.5) * 0.35 + (n3 - 0.5) * 0.15);
            fK = max(fK, (1.0 - meadowZ) * max(smoothstep(10.0, 22.0, rel), smoothstep(8.0, 20.0, -rel)) * smoothstep(0.20, 0.45, fmask));      // шаг 5.50: поляны у домов остаются
            // шаг 5.52: граница леса. Выше примерно 820 м над деревней лес редеет и кончается - дальше альпийские луга, осыпи и снег;
            // по лощинам лес разорван (лавинные прочёсы)
            float treeLine = 820.0 + 170.0 * (n1 - 0.5) + 70.0 * (n4 - 0.5);
            float alpK = smoothstep(treeLine - 60.0, treeLine + 60.0, rel + (n2 - 0.5) * 50.0);
            fK *= (1.0 - alpK) * (1.0 - 0.80 * smoothstep(0.30, 0.80, gully) * smoothstep(150.0, 400.0, rel));
            mead = mix(mead, mead * vec3(1.16, 1.00, 0.80) * (0.92 + 0.16 * n4), smoothstep(treeLine - 200.0, treeLine + 150.0, rel));
            mead = mix(mead, vec3(0.42, 0.40, 0.37) * (0.75 + 0.5 * n3), gully * smoothstep(treeLine - 150.0, treeLine + 250.0, rel) * 0.7);   // осыпи в лощинах
            // шаг 5.61: у подножия обрывов и выше границы леса - осыпи: серый щебень пятнами по траве, вблизи видны отдельные камни
            float scree = smoothstep(0.20, 0.30, geoS + (dN - 0.5) * 0.16) * (1.0 - smoothstep(0.30, 0.40, geoS)) * smoothstep(treeLine - 380.0, treeLine + 60.0, rel + (n2 - 0.5) * 120.0);
            scree = max(scree, smoothstep(0.62, 0.80, dN + 0.25 * smoothstep(treeLine, treeLine + 300.0, rel)) * smoothstep(treeLine - 40.0, treeLine + 220.0, rel) * 0.85);
            mead = mix(mead, vec3(0.47, 0.46, 0.44) * (0.62 + 0.76 * dN) * (0.8 + 0.4 * n3), scree * 0.85);
            // шаг 5.48: лес - сомкнутый полог, как на образце. Кроны трёх размеров (деревья 6,5 м, группы 19 м, куртины 61 м)
            // стоят не по линейке и разной величины; каждая - купол: солнце ложится на верхушки, просветы между кронами почти
            // чёрные. Размер, который мельче точки экрана, плавно гаснет - вдали остаётся рисунок куртин, ряби и сетки нет
            float lumpF = smoothstep(60.0, 200.0, dist) * (1.0 - rockK);
            float th = 0.55, tid = 0.5, tid2 = 0.5; vec2 tg = vec2(0.0);
            if (fK > 0.01 && lumpF > 0.01) {
                vec2 g1 = vec2(0.0), g2 = vec2(0.0), g3 = vec2(0.0);
                float i1 = 0.5, i2 = 0.5, i3 = 0.5, h1 = 0.55, h2 = 0.55, h3 = 0.55;
                float k1 = 1.0 - smoothstep(0.22, 0.60, fw / 6.5), k2 = 1.0 - smoothstep(0.22, 0.60, fw / 19.0), k3 = 1.0 - smoothstep(0.22, 0.60, fw / 61.0);
                // решётка слегка «помята» шумом - кроны не выглядят плиткой
                vec2 wq = P2 + (vec2(vnoise(P2 * 0.09), vnoise(P2 * 0.09 + 19.0)) - 0.5) * 2.2;
                float kw = 1.0 - smoothstep(0.30, 0.90, fw / 2.4);                       // мелкая «рваность» края кроны
                if (kw > 0.01) wq += (vec2(vnoise(P2 * 0.41 + 7.0), vnoise(P2 * 0.41 + 53.0)) - 0.5) * 2.6 * kw;
                if (k1 > 0.01) h1 = crownH(wq / 6.5, g1, i1);
                if (k2 > 0.01) h2 = crownH(wq / 19.0 + 31.7, g2, i2);
                if (k3 > 0.01) h3 = crownH(wq / 61.0 + 77.1, g3, i3);
                th = mix(0.55, h1, k1) * 0.36 + mix(0.55, h2, k2) * 0.36 + mix(0.55, h3, k3) * 0.28;
                tg = g1 * (k1 * 3.2 / 6.5) + g2 * (k2 * 8.0 / 19.0) + g3 * (k3 * 15.0 / 61.0);
                tid = mix(i2, i1, k1 * 0.6); tid2 = i3;
                // «пух» листвы: край кроны не ровный круг, а рваный - как у деревьев на образце
                float kf = 1.0 - smoothstep(0.25, 0.75, fw / 2.2);
                if (kf > 0.01) th += (vnoise(P2 * 0.46 + 2.0) * 0.6 + vnoise(P2 * 1.07 + 8.0) * 0.4 - 0.5) * 0.42 * kf;
                th = mix(0.55, th, lumpF); tg *= lumpF;
                float tl = length(tg); if (tl > 1.5) tg *= 1.5 / tl;
            }
            vec3 Nt = normalize(N - vec3(tg.x, 0.0, tg.y));
            float occT = smoothstep(0.05, 0.70, th);
            float ptc = vnoise(P2 * 0.0042 + 4.0) * 0.6 + vnoise(P2 * 0.013 + 9.0) * 0.4;
            // цвет полога - оливковый, как на образце: соседние кроны отличаются немного, крупные пятна - заметнее
            // цвет полога, как на образце: приглушённый жёлто-оливковый на свету, сине-зелёный в тени
            // шаг 5.61: лес темнее и зеленее (ельник), жёлтых пятен меньше - с воздуха склоны читаются как тёмный лес и светлые луга
            vec3 crown = mix(vec3(0.135, 0.205, 0.095), vec3(0.265, 0.325, 0.135), tid * 0.40 + ptc * 0.60);
            crown = mix(crown, vec3(0.085, 0.14, 0.085), smoothstep(0.70, 0.92, fract(tid * 7.3)) * 0.60);     // тёмные ели
            crown = mix(crown, crown * vec3(1.14, 1.06, 0.80), smoothstep(0.55, 0.82, ptc) * 0.45);          // прогретые участки
            crown = mix(crown, crown * vec3(0.62, 0.78, 0.76), (1.0 - smoothstep(0.22, 0.50, ptc)) * 0.60);  // сырые тёмные
            crown *= 0.88 + 0.24 * tid2;
            crown *= mix(0.10, 1.12, occT);                                                      // просветы между кронами - почти чёрные
            crown = mix(crown * vec3(0.62, 0.86, 1.10), crown, occT);
            // бок кроны, обращённый к солнцу, светлее, обратный - в тени (даже когда солнце стоит высоко)
            float sideT = clamp(dot(-tg, normalize(sunDir.xz + vec2(1.0e-4, 0.0))), -1.0, 1.0);
            crown *= 1.0 + 0.32 * sideT;
            crown = mix(crown, crown * vec3(0.72, 0.88, 1.10), clamp(-sideT, 0.0, 1.0) * 0.4);
            float midK = (1.0 - smoothstep(0.5, 2.5, fw)) * step(0.01, fK);
            if (midK > 0.01) crown *= mix(1.0, 0.78 + 0.44 * vnoise(P2 * 0.47 + 5.0), midK);
            float leafK = (1.0 - smoothstep(0.05, 0.35, fw)) * step(0.01, fK);
            if (leafK > 0.01) crown *= mix(1.0, 0.70 + 0.60 * (vnoise(P2 * 1.9) * 0.6 + vnoise(P2 * 5.7 + 3.0) * 0.4), leafK);
            vec3 floorC = mix(vec3(0.15, 0.20, 0.10), vec3(0.30, 0.25, 0.14) * (0.35 + 1.1 * gdA.g) * (0.75 + 0.5 * gdB.g), 0.8);      // под деревьями - подстилка из листьев и хвои
            vec3 forest = mix(floorC, crown, smoothstep(90.0, 260.0, dist));
            float snowLine = 1180.0 + 240.0 * (n1 - 0.5);                         // шаг 5.49: снег на вершинах над деревней
            snowLine -= 230.0 * gully - 60.0 * ridge;                              // шаг 5.52: по лощинам снег спускается ниже, с гребней сдут
            float glacK = 0.0;
            if (skiZone.z > 0.0) { glacK = 1.0 - smoothstep(skiZone.z, skiZone.w, distance(P2, skiZone.xy) + 90.0 * (n4 - 0.5)); snowLine -= 1000.0 * glacK; }     // шаг 5.58: ледник
            float snK = smoothstep(snowLine - 40.0, snowLine + 40.0, rel) * (1.0 - smoothstep(0.24 + 0.10 * gully, 0.42 + 0.12 * gully, geoS));
            { float sw5 = mix(0.5, 0.10, dK); snK = mix(smoothstep(0.5 - sw5, 0.5 + sw5, snK + (dN - 0.5) * 0.62 * dK), smoothstep(0.05, 0.45, snK), glacK); }      // шаг 5.61: край снежника рваный, пятнами
            vec3 c = mix(mead, forest, fK);
            c = mix(c, vec3(0.56, 0.55, 0.52) * (0.80 + 0.40 * n3) * (0.55 + 0.9 * gdA.b), grav);
            c = mix(c, rock, rockK);
            // шаг 5.61: снег не ровно белый: наст с голубоватыми тенями в ложбинах и мелкой рябью заструг вблизи
            vec3 snowC = vec3(0.93, 0.95, 0.98) * mix(vec3(1.0), vec3(0.90, 0.94, 1.0), 0.5 * gully + 0.35 * smoothstep(0.45, 0.75, n2));
            snowC *= 1.0 - 0.07 * (dN - 0.5) * dK;
            c = mix(c, snowC, snK);
            float aoK = clamp(aoV, 0.40, 1.2) * (1.0 - 0.30 * gully * (1.0 - snK) + 0.08 * ridge);
            alb = pow(c, vec3(2.2)) * aoK * mix(1.0, aoK, rockK);
            N = mix(Nb, Nt, fK * (1.0 - rockK) * (1.0 - snK));
            N = normalize(N);
            // обрывы часто смотрят прямо на солнце, и рельеф пропадает. Поэтому скалу освещает «своё» солнце,
            // сдвинутое вбок: рёбра и промоины читаются в любое время дня
            vec3 sideL = normalize(sunDir + vec3(sunDir.x >= 0.0 ? 0.95 : -0.95, 0.25, 0.0));
            ndl = mix(max(dot(N, sunDir), 0.0), max(dot(N, sideL), 0.0), rockK * 0.6);
        } else if (reliefK > 0.001 && surf >= 1 && surf <= 4 && N.y > 0.5) {
            float rk = (surf == 1 ? 1.0 : (surf == 2 ? 0.50 : 0.40)) * reliefK;
            vec4 ra = texture(reliefMap, vPos.xz * (1.0 / 23.0));
            vec4 rb = texture(reliefMap, vec2(vPos.x * 0.8 + vPos.z * 0.6, vPos.z * 0.8 - vPos.x * 0.6) * (1.0 / 171.0));
            float nearF = 1.0 - smoothstep(50.0, 150.0, dist);
            vec2 ga = (ra.xy * 2.0 - 1.0) * nearF * 0.50, gb0 = (rb.xy * 2.0 - 1.0) * 1.15;
            vec2 g = ga + vec2(0.8 * gb0.x - 0.6 * gb0.y, 0.6 * gb0.x + 0.8 * gb0.y);
            N = normalize(N - vec3(g.x, 0.0, g.y) * rk);
            ndl = max(dot(N, sunDir), 0.0);
            float hh = mix(rb.b, ra.b, 0.35 * nearF);
            lowSpot = hh;
            alb *= mix(1.0, 0.56 + 0.78 * hh, rk);
            if (surf == 1) alb *= mix(vec3(0.84, 0.97, 0.84), vec3(1.10, 1.04, 0.90), hh);
        } else if (reliefK > 0.001 && surf == 0 && (mode & 1) != 0 && (mode & 8) == 0) {
            // трава и цветы стоят на той же земле: в ямах они темнее и сочнее, на буграх светлее
            float hh = texture(reliefMap, vec2(vPos.x * 0.8 + vPos.z * 0.6, vPos.z * 0.8 - vPos.x * 0.6) * (1.0 / 171.0)).b;
            alb *= (0.62 + 0.70 * hh) * mix(vec3(0.86, 0.97, 0.86), vec3(1.08, 1.04, 0.92), hh);
        }
        float sh = 1.0;
        if (shadowOn > 0.5) {
            sh = shadowAt(ndl);
            if ((mode & 8) != 0) sh = mix(0.38, 1.0, sh);
        }
        vec3 amb = mix(gndCol, skyCol, N.y * 0.5 + 0.5);
        // шаг 5.45: свет "как в трассировке": три источника вместо двух. Кроме солнца и неба - отсвет от освещённой земли:
        // стены, повёрнутые от солнца, получают тёплый свет снизу-сзади и не проваливаются в ровную серую тень.
        float dayK = clamp(sunDir.y * 4.0, 0.0, 1.0) * (1.0 - night);
        vec3 bdir = normalize(vec3(-sunDir.x, 0.0, -sunDir.z) + vec3(1e-4, 0.0, 0.0));
        float bnc = clamp(0.2 + 0.8 * dot(N, bdir), 0.0, 1.0) * clamp(1.0 - N.y, 0.0, 1.0);
        amb += sunCol * vec3(1.0, 0.84, 0.62) * bnc * 0.085 * dayK * (1.0 - oldLook);
        // шаг 5.13: у самой земли стены, машины и столбы темнее - рассеянный свет туда почти не попадает
        if (surf == 0 && (mode & 8) == 0 && abs(N.y) < 0.45) amb *= mix(0.66, 1.0, smoothstep(0.0, 2.4, vPos.y));
        vec3 reflCol = vec3(0.0), snowSpec = vec3(0.0);
        float reflK = 0.0;
        if (snow > 0.002 || wet > 0.002) {          // шаг 5.8: снег и сырость
            vec2 wp = vPos.xz;
            float n1 = vnoise(wp * 0.31), n2 = vnoise(wp * 2.7 + 13.0);
            float snowK = 0.0;
            if (snow > 0.002) {
                vec3 fluffy = vec3(0.90, 0.92, 0.96), pressed = vec3(0.62, 0.65, 0.71);
                vec3 sc = fluffy;
                vec3 Ns = vec3(0.0, 1.0, 0.0);
                bool hill = vPos.z > 15000.0;                   // шаг 5.47: в горах земля не плоская - снег ложится по уклону
                if (hill && snowHgtOn > 0.5) {                  // шаг 5.54: а в деревне - карта снега, как в городах
                    vec2 suv = (wp - snowRect.xy) * snowRect.zw;
                    if (suv.x > 0.0 && suv.y > 0.0 && suv.x < 1.0 && suv.y < 1.0) hill = false;
                }
                if (surf != 5 && (surf == 0 || hill)) {
                    if ((mode & 8) != 0) snowK = snow * clamp(0.10 + 0.55 * N.y, 0.0, 0.62) * smoothstep(0.35, 0.8, n2 + 0.25);     // ёлки припорошены
                    else snowK = smoothstep(0.5, 0.82, N.y) * smoothstep(0.0, 0.35, snow * 1.5 - n2 * 0.35);
                } else {                                // шаг 5.13: снег с настоящей высотой - из карты снега и следов
                    float tr, rut; vec4 mp;
                    float hS = snowHeight(wp, tr, mp, rut);
                    float nz = vnoise(wp * 0.9 + 31.0);
                    float thin = 0.030 + (n2 - 0.5) * 0.014 + (nz - 0.5) * 0.012;
                    if (surf == 5) {
                        if (hS < thin || vUV.x < 0.010) discard;                 // тонкий слой рисует сама земля (vUV.x - высота снега над землёй)
                        if (vPos.x > snowHole.x && vPos.z > snowHole.y && vPos.x < snowHole.z && vPos.z < snowHole.w) discard;
                    }
                    float e = abs(snowAmt.w);
                    float nk = 1.0 - smoothstep(110.0, 240.0, dist);
                    vec2 grad = vec2(0.0);
                    float hollow = 0.0;
                    if (nk > 0.0) {
                        float hx1 = snowBase(wp + vec2(e, 0.0)), hx0 = snowBase(wp - vec2(e, 0.0)), hz1 = snowBase(wp + vec2(0.0, e)), hz0 = snowBase(wp - vec2(0.0, e));
                        float keep = (1.0 - 0.78 * tr) * (1.0 - 0.86 * rut) * nk;
                        grad = vec2(hx1 - hx0, hz1 - hz0) / (2.0 * e) * keep;
                        hollow = ((hx1 + hx0 + hz1 + hz0) * 0.25 - snowBase(wp)) / e * nk;      // больше нуля в ложбине, меньше нуля на гребне
                    }
                    // колеи: стенки по производным в экране
                    float rutH = snowAmt.x * mp.x * min(mp.w * 2.0, 1.0) * 0.86 * rut;
                    float rdx = dFdx(rutH), rdy = dFdy(rutH), det = dpx.x * dpy.z - dpx.z * dpy.x;
                    if (abs(det) > 1e-9 && dist < 90.0) {
                        vec2 g = vec2(rdx * dpy.z - rdy * dpx.z, rdy * dpx.x - rdx * dpy.x) / det;
                        float gl = length(g);
                        if (gl > 1.4) g *= 1.4 / gl;
                        grad -= g * (1.0 - dist / 90.0);
                    }
                    if (trailRect.z > 0.0) {            // края следов: стенки вдавленного снега
                        vec2 tuv = (wp - trailRect.xy) * trailRect.z;
                        if (tuv.x > 0.004 && tuv.x < 0.996 && tuv.y > 0.004 && tuv.y < 0.996) {
                            float e2 = trailRect.w * 1.5;
                            float gx = texture(trailMap, tuv + vec2(e2, 0.0)).r - texture(trailMap, tuv - vec2(e2, 0.0)).r;
                            float gz = texture(trailMap, tuv + vec2(0.0, e2)).r - texture(trailMap, tuv - vec2(0.0, e2)).r;
                            float hb = hS / max(1.0 - 0.78 * tr, 0.22);
                            if (hb > 0.205) hb = hS + 0.16 * tr;
                            grad -= vec2(gx, gz) * min(min(0.78 * hb, 0.16) * trailRect.z / (2.0 * e2), 9.0);
                        }
                    }
                    float lawn = smoothstep(0.36, 0.62, mp.x);              // целина: пушистый снег
                    float roadK = 1.0 - smoothstep(0.215, 0.27, mp.x);      // проезжая часть: плотный грязноватый снег
                    float scr = 1.0 - smoothstep(0.12, 0.42, mp.w);         // расчищено отвалом или лопатой
                    float pile = smoothstep(0.52, 0.62, mp.w);              // куча или вал от отвала
                    float bank = smoothstep(0.95, 1.5, mp.x) * (1.0 - smoothstep(0.0, 0.05, abs(hollow) * 0.0));
                    if (dist < 45.0) grad += (vec2(vnoise(wp * 7.0), vnoise(wp * 7.0 + 19.3)) - 0.5) * (0.10 + 0.14 * lawn + 0.30 * max(pile, bank * 0.6)) * (1.0 - dist / 45.0);
                    // шаг 5.34: мелкий рельеф - ветровая рябь на целине и комья на валах от отвала
                    float lump = 0.0;
                    if (dist < 60.0) {
                        float nk2 = 1.0 - dist / 60.0;
                        vec2 wdr = vec2(0.94, 0.34);
                        float rph = dot(wp, wdr) * 4.2 + vnoise(wp * 0.55) * 11.0;
                        grad += wdr * cos(rph) * 0.085 * lawn * (0.4 + 0.6 * vnoise(wp * 0.23 + 4.0)) * nk2 * (1.0 - tr);
                        float l1 = vnoise(wp * 2.3 + 5.0), l2 = vnoise(wp * 5.9 + 1.7);
                        lump = l1 * 0.62 + l2 * 0.38;
                        float bk = max(pile, bank);
                        grad += (vec2(vnoise(wp * 2.3 + vec2(0.35, 0.0) + 5.0) - l1, vnoise(wp * 2.3 + vec2(0.0, 0.35) + 5.0) - l1) * 1.5
                               + vec2(vnoise(wp * 5.9 + vec2(0.9, 0.0) + 1.7) - l2, vnoise(wp * 5.9 + vec2(0.0, 0.9) + 1.7) - l2) * 0.7) * bk * nk2;
                    }
                    Ns = normalize(vec3(-grad.x, 1.0, -grad.y));
                    vec3 dirt = vec3(0.33, 0.30, 0.27);
                    sc = mix(pressed * 1.14, fluffy, lawn);
                    sc = mix(sc, mix(pressed, dirt, 0.25 + 0.40 * n2), roadK * (0.45 + 0.45 * nz));
                    sc = mix(sc, dirt * 1.3, max(scr * 0.5, pile * 0.34 * n2));
                    sc = mix(sc, dirt * 1.55, max(pile, bank) * smoothstep(0.50, 0.74, lump) * 0.42);       // шаг 5.34: в валу у дороги - грязные комья
                    sc = mix(sc, mix(pressed * 0.92, dirt, roadK * 0.75), tr * 0.85);
                    sc = mix(sc, dirt * (0.85 + 0.3 * n2), rut * 0.82);
                    if (reflInfo.w > 0.02 && dist < 80.0) {                 // позёмка: в снегопад ветер несёт снег струйками поперёк дороги
                        vec2 wd = vec2(0.94, 0.34);
                        float al = dot(wp, wd), ac = dot(wp, vec2(-wd.y, wd.x));
                        float s1 = vnoise(vec2(al * 0.21 - timeS * 2.3, ac * 1.5)), s2 = vnoise(vec2(al * 0.55 - timeS * 3.6, ac * 3.3 + 7.0));
                        float drift = smoothstep(0.20, 0.55, s1 * s2 * 1.6) * reflInfo.w * (1.0 - dist / 80.0);
                        sc = mix(sc, fluffy * 1.03, drift * (0.35 + 0.55 * max(roadK, scr)));
                    }
                    sc *= 1.0 - 0.25 * wet;                                 // оттепель: снег сереет
                    snowK = surf == 5 ? 1.0 : smoothstep(0.004, 0.034, hS + (n2 - 0.5) * 0.020 + (nz - 0.5) * 0.016);
                    float ndS = clamp((dot(Ns, sunDir) + 0.16) / 1.16, 0.0, 1.0);
                    ndl = mix(ndl, ndS, snowK);
                    // рассеянный свет: гребни светлее, ложбины, следы и колеи темнее; склон к светлой стороне неба ярче
                    vec3 skyDir = normalize(vec3(sunDir.x, 0.0, sunDir.z) * 0.8 + vec3(0.0, 1.0, 0.0));
                    float occ = clamp(1.0 - hollow * 2.6, 0.55, 1.22) * (1.0 - 0.42 * tr) * (1.0 - 0.30 * rut);
                    vec3 ambS = mix(gndCol, skyCol, Ns.y * 0.5 + 0.5) * (0.62 + 0.58 * max(dot(Ns, skyDir), 0.0)) * occ;
                    amb = mix(amb, ambS, snowK);
                    // блеск наста под низким солнцем и искры на свежем снегу
                    vec3 Vs = normalize(-vRel);
                    float rs = max(dot(reflect(-Vs, Ns), sunDir), 0.0);
                    vec3 gp = fract(vec3(floor(wp * 75.0), floor(dot(Vs, vec3(7.0, 3.0, 5.0)) * 9.0)).xyz * vec3(0.1031, 0.1030, 0.0973));
                    gp += dot(gp, gp.yzx + 33.33);
                    float glit = step(0.9935, fract((gp.x + gp.y) * gp.z)) * lawn * (1.0 - tr) * smoothstep(60.0, 8.0, dist);
                    snowSpec = sunCol * (pow(rs, 20.0) * 0.14 + pow(rs, 90.0) * 0.5 * lawn + glit * 1.6 * ndS) * snowK;
                }
                alb = mix(alb, sc, snowK);
            }
            float wk = wet * (1.0 - snowK) * (surf > 0 ? 1.0 : smoothstep(0.6, 0.9, N.y));
            if ((mode & 8) != 0) wk = 0.0;
            // шаг 5.44: трава и земля - не зеркало. Раньше мокрый газон и пучки травы отражали небо, как лужа, и после дождя
            // становились голубыми. Теперь зелень от воды только темнеет и становится сочнее, блеск остаётся у твёрдых покрытий
            bool soft = surf == 1 || (surf == 0 && (mode & 1) != 0);
            if (soft && wk > 0.002) {
                alb *= mix(vec3(1.0), surf == 1 ? vec3(0.74, 0.86, 0.66) : vec3(0.80, 0.90, 0.72), wk);
                wk = 0.0;
            }
            if (wk > 0.002) {                       // мокрые поверхности темнее и блестят, в лужах отражается небо
                float pud = 0.0;
                // шаг 5.64: лужи стоят в ямах - там же, где свет показывает впадину
                if (surf >= 2) pud = smoothstep(0.50, 0.58, wet * 0.95 - (n1 * 0.55 + vnoise(wp * 1.3 + 5.0) * 0.30) - (lowSpot - 0.5) * 0.60 * wear.y);
                alb *= mix(1.0, surf == 1 ? 0.72 : 0.50, wk);
                vec3 V = normalize(-vRel);
                vec3 Nw = surf > 0 ? vec3(0.0, 1.0, 0.0) : N;
                if (rain > 0.02 && pud > 0.0 && dist < 60.0) {      // круги от капель
                    vec2 g = wp * 3.2, c = floor(g);
                    float h0 = hash(c), t0 = fract(timeS * 1.1 + h0);
                    vec2 o = fract(g) - 0.5 - (vec2(hash(c + 3.7), hash(c + 9.1)) - 0.5) * 0.5;
                    float d = length(o), ring = sin((d - t0 * 0.42) * 46.0) * smoothstep(0.07, 0.0, abs(d - t0 * 0.42)) * (1.0 - t0);
                    Nw = normalize(Nw + vec3(o.x, 0.0, o.y) / max(d, 0.01) * ring * 0.30 * rain * pud);
                }
                float fr = 0.03 + 0.97 * pow(1.0 - max(dot(V, Nw), 0.0), 5.0);
                vec3 R = reflect(-V, Nw);
                vec3 skyR = skyLin(mix(fogCol, zenithCol, pow(clamp(R.y, 0.0, 1.0), 0.55)));
                if (envOn > 0.5 && R.y > 0.0) skyR = mix(skyR, skyPano(R), 0.55);      // шаг 5.54: в мокром асфальте и лужах - небо с облаками
                if (reflInfo.z > 0.0 && surf > 0 && dist < 260.0) {       // шаг 5.13: в мокром асфальте и лужах отражаются дома, фонари, машины
                    vec2 suv = gl_FragCoord.xy * reflInfo.xy + Nw.xz * 0.05;
                    float rough = mix(0.020, 0.004, pud) * (0.6 + 0.8 * n2);      // мокрый асфальт шероховатый: отражение вытянуто по вертикали
                    vec3 rc = vec3(0.0);
                    for (int k = 0; k < 5; k++) {
                        float o = float(k) - 2.5 + hash(gl_FragCoord.xy + float(k) * 7.3);      // дрожание прячет "ступеньки" размытия
                        rc += texture(reflMap, clamp(suv + vec2(o * rough * 0.12 * (n1 - 0.5), o * rough), 0.002, 0.998)).rgb;
                    }
                    rc = skyLin(rc * 0.2);
                    skyR = mix(skyR, rc, reflInfo.z * (1.0 - smoothstep(170.0, 260.0, dist)));
                }
                float rs = max(dot(R, sunDir), 0.0);
                float gl = pow(rs, 260.0) * 7.0 + pow(rs, 22.0) * 0.22;
                reflK = clamp(fr * mix(0.40, 1.0, pud) + pud * 0.10 + reflInfo.z * 0.07 * (1.0 - pud), 0.0, 1.0) * wk;
                reflCol = skyR + sunCol * gl * sh;
            }
        }
        // шаг 5.45: край тени тёплый (полутень краснее самой тени), как у настоящего солнца в дымке
        vec3 shC = oldLook > 0.5 ? vec3(sh) : vec3(sh, sh * mix(1.0, sh, 0.30), sh * mix(1.0, sh, 0.62));
        col = alb * (sunCol * ndl * shC + amb) + snowSpec * sh + sunCol * bumpSpec * wearGloss * sh * ndl;
        col = mix(col, reflCol, reflK);
        if (wearOil > 0.0) {                      // шаг 5.64: масляное пятно блестит - в нём отсвечивает небо
            vec3 Vo = normalize(-vRel);
            float fo = pow(1.0 - max(dot(Vo, N), 0.0), 4.0);
            col = mix(col, skyLin(mix(fogCol, zenithCol, 0.6)) * 0.75, wearOil * (0.03 + 0.24 * fo) * (1.0 - reflK));
        }
        if (pbrGloss > 0.0 && envOn > 0.5) {      // шаг 5.54: небо с облаками отсвечивает в асфальте и кирпиче под острым углом
            vec3 Vp = normalize(-vRel);
            float frp = pow(1.0 - max(dot(Vp, N), 0.0), 5.0);
            vec3 Rp = reflect(-Vp, N); Rp.y = abs(Rp.y);
            col = mix(col, skyPano(Rp), frp * 0.30 * pbrGloss * wearGloss * (1.0 - reflK));
        }
        if ((mode & 16) != 0) {             // окна: за стеклом видна комната
            vec3 mk = texture(texture1, vUV).rgb;
            if (mk.r > 0.5) {
                vec3 T = dpx * duy.y - dpy * dux.y;
                T = vec3(T.x, 0.0, T.z) * sign(dux.x * duy.y - duy.x * dux.y);
                float tl = length(T);
                T = tl > 1e-12 ? T / tl : vec3(N.z, 0.0, -N.x);
                col = roomBehindGlass(N, col, mk, ndl, sh, T, dux * vec2(4.0 / 6.0, 0.5), duy * vec2(4.0 / 6.0, 0.5));
                if (frost > 0.01) {                                  // шаг 5.19: иней по краям стёкол
                    vec2 cf = fract(vUV * 4.0), cid2 = floor(vUV * 4.0);
                    // край стекла: рядом по маске кончается стекло
                    float edge = 1.0 - min(min(textureLod(texture1, vUV + vec2(0.012, 0.0), 0.0).r, textureLod(texture1, vUV - vec2(0.012, 0.0), 0.0).r),
                                           min(textureLod(texture1, vUV + vec2(0.0, 0.016), 0.0).r, textureLod(texture1, vUV - vec2(0.0, 0.016), 0.0).r));
                    float e2 = 1.0 - min(min(textureLod(texture1, vUV + vec2(0.028, 0.0), 0.0).r, textureLod(texture1, vUV - vec2(0.028, 0.0), 0.0).r),
                                         min(textureLod(texture1, vUV + vec2(0.0, 0.036), 0.0).r, textureLod(texture1, vUV - vec2(0.0, 0.036), 0.0).r));
                    float ek = clamp(0.06 + 0.60 * edge + 0.42 * e2 + 0.10 * (1.0 - cf.y), 0.0, 1.0);
                    float near = 1.0 - smoothstep(16.0, 42.0, dist);
                    float fm = mix(frost * ek * ek * 0.75, frostMask(cf * vec2(3.2, 3.0) + cid2 * 7.3, ek), near);
                    vec3 fc = vec3(0.80, 0.86, 0.93) * (sunCol * ndl * sh * 0.8 + amb * 1.25) + col * 0.55;      // иней немного светится светом из комнаты
                    col = mix(col, fc, fm * 0.92);
                }
            }
        }
        if ((mode & 32768) != 0) {           // шаг 5.70: Чунцин - за стеклом зданий-моделей видны комнаты (маска: G - вид комнаты и номер окна, R и B - место в комнате)
            vec2 mf = texture(texture1, vUV).rb;
            vec2 ff = vec2(clamp((mf.x * 255.0 - 1.0) / 254.0, 0.0, 1.0), mf.y);
            vec2 fgx = clamp(dFdx(ff), -0.08, 0.08) / vec2(6.0, 10.0), fgy = clamp(dFdy(ff), -0.08, 0.08) / vec2(6.0, 10.0);
            float gk = floor(texelFetch(texture1, ivec2(fract(vUV) * vec2(textureSize(texture1, 0))), 0).g * 255.0 + 0.5);
            if (gk > 31.5) {
                vec3 T = dpx * duy.y - dpy * dux.y;
                T = vec3(T.x, 0.0, T.z) * sign(dux.x * duy.y - duy.x * dux.y);
                float tl = length(T);
                T = tl > 1e-12 ? T / tl : vec3(N.z, 0.0, -N.x);
                col = cqRoom(N, T, col, ff, floor(gk / 32.0), mod(gk, 32.0), fgx, fgy, dist);
            }
        }
        if ((mode & 8192) != 0 && night > 0.02) {       // шаг 5.20: дома-модели: ночью в части окон горит свет (маска: R стекло, G номер окна)
            vec4 mk = texture(texture1, vUV);
            if (mk.r > 0.02) {
                float wid = floor(mk.g * 255.0 + 0.5);
                vec2 cell = floor(vPos.xz / 31.0);
                float tall = floor(max(vPos.y - 60.0, 0.0) / 15.2);      // шаг 5.68: выше 60 м (небоскрёбы Чунцина) узор окон меняется и по высоте
                float h = hash(vec2(wid * 1.37 + cell.x * 17.0 + tall * 3.1, cell.y * 29.0 + wid * 0.11 + tall * 7.7));
                float h2 = fract(h * 57.3);
                if (wid > 249.5) col = mix(col, t.rgb * 1.08, mk.r * smoothstep(0.05, 0.5, night));      // номера 250..255 - витрины: всю ночь освещены изнутри, товар виден
                else if (h < 0.40) {
                    vec3 lc = h2 < 0.6 ? vec3(1.0, 0.72, 0.38) : (h2 < 0.85 ? vec3(1.0, 0.86, 0.60) : vec3(0.68, 0.82, 1.0));
                    float dk = 1.0 - 0.65 * smoothstep(0.45, 0.95, lum(t.rgb));      // рама и переплёт светятся слабее стекла
                    col = mix(col, lc * (0.45 + 0.5 * h2) * dk, mk.r * smoothstep(0.05, 0.5, night));
                }
            }
        }
        if (night > 0.0 && (mode & 128) != 0) col += alb * night * 1.3;   // вывески с подсветкой
    }
    if ((mode & 16384) != 0) col = waterCol;
    col = 1.0 - exp(-col * exposure);
    col = pow(col, vec3(1.0 / 2.2));
    // шаг 5.13: немного контраста и насыщенности (как "плёночная" кривая): тени глубже, свет чище
    col = mix(vec3(lum(col)), col, 1.14);
    col = clamp(mix(col, col * col * (3.0 - 2.0 * col), 0.26), 0.0, 1.0);
    // шаг 5.45: воздушная перспектива. Даль синеет постепенно (а не только у самой границы обзора), а дымка в сторону
    // солнца светлее и теплее - от этого дальние дома, лес и горы расходятся по планам.
    vec3 vdir = vRel / max(dist, 0.001);
    float dayF = clamp(sunDir.y * 5.0 + 0.2, 0.0, 1.0) * (1.0 - night);
    float sunA = pow(max(dot(vdir, sunDir), 0.0), 5.0) * dayF;
    vec3 fogC = mix(fogCol, min(fogCol * vec3(1.16, 1.05, 0.86) + vec3(0.07, 0.04, 0.0), vec3(1.0)), sunA);
    float aer = (1.0 - exp(-dist * 0.00060)) * 0.62 * dayF;
    float blueK = 1.0;
    if (vPos.z > 15000.0) {                                     // шаги 5.46-5.47: в горах даль не белеет, а синеет - чем дальше хребет, тем он голубее
        // шаг 5.47: в пасмурную погоду даль не синяя, а серая, как тучи; высокие стены тонут в цвете облаков, а не горизонта
        blueK = clamp((zenithCol.b - zenithCol.r - 0.05) * 3.5, 0.0, 1.0);
        fogC = mix(fogC, vec3(lum(fogC)) * vec3(0.78, 0.80, 0.86), (1.0 - blueK) * smoothstep(0.02, 0.22, vdir.y));
        float hz = clamp(aer * 0.50 + (1.0 - exp(-dist * dist * 3.0e-8)) * 0.80 * dayF, 0.0, 0.93);
        col = mix(col, mix(fogC, vec3(0.36, 0.52, 0.88), 0.78 * blueK), hz);
    }
    else col = mix(col, mix(fogC, vec3(0.46, 0.60, 0.84), 0.50), aer * (1.0 - oldLook));
    if (vPos.z > 15000.0 && surf == 1 && vPos.y > 700.0) {        // шаги 5.45-5.46: Швейцария - облака цепляются за стену: отдельные плотные клубы
        float band = smoothstep(720.0, 860.0, vPos.y) * (1.0 - smoothstep(1000.0, 1250.0, vPos.y));      // шаг 5.48: горы ниже - облака цепляются только за вершины
        vec2 cp = vPos.xz * 0.0030 + vec2(timeS * 0.0021, vPos.y * 0.0045);
        float bank = smoothstep(0.52, 0.70, vnoise(vPos.xz * 0.00085 + vec2(timeS * 0.0006, 4.0)));          // облачные гряды, между ними стена открыта
        float cn = vnoise(cp) * 0.55 + vnoise(cp * 2.7 + 3.1) * 0.30 + vnoise(cp * 6.3 - timeS * 0.004) * 0.15;
        float ck = band * bank * smoothstep(0.47, 0.60, cn);
        vec3 cc = mix(vec3(0.60, 0.65, 0.74), vec3(1.0), smoothstep(0.50, 0.72, cn) * 0.6 + 0.4 * smoothstep(580.0, 900.0, vPos.y));     // снизу клубы в тени
        col = mix(col, mix(fogC, cc, 0.80 * (0.2 + 0.8 * blueK)) * (0.30 + 0.70 * dayF), ck * 0.96);
    }
    col = mix(col, fogC, fog);
    col = mix(col, tint.rgb, tint.a);
    if (tint.a > 0.0) outA = 0.5;           // силуэт предмета, который ставят: наполовину прозрачный
    finalColor = vec4(col, outA);
}
)";

static const char* VS_DEPTH_INST = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord;
layout(location = 10) in mat4 instanceTransform;   // одинаковое место в обоих шейдерах: VAO у мешей общий
uniform mat4 mvp;
out vec2 vUV; out float vH;
void main() {
    vUV = vertexTexCoord;
    vH = fract(sin(dot(instanceTransform[3].xz, vec2(12.9898, 78.233))) * 43758.5453);
    gl_Position = mvp * instanceTransform * vec4(vertexPosition, 1.0);
}
)";
static const char* VS_DEPTH = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec2 vUV; out float vH;
void main() { vUV = vertexTexCoord; vH = 0.0; gl_Position = mvp * vec4(vertexPosition, 1.0); }
)";
static const char* FS_DEPTH = SHOPSIM_GLSL_FS R"(
in vec2 vUV; in float vH;
uniform sampler2D texture0;
uniform int mode;
uniform vec4 season;
out vec4 finalColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void main() {
    if ((mode & 1) != 0) {
        vec4 t = texture(texture0, vUV);
        if (t.a < 0.35) discard;
        if ((mode & 8) != 0 && season.w > 0.5 && season.y > 0.0 && ((t.g > t.b * 1.25 && t.g > t.r * 0.93) || (season.y > 0.97 && !(t.r > t.g * 1.10 && t.r + t.g + t.b < 1.05)))) {      // облетевшие листья тени не дают
            if (hash(floor(vUV * 28.0) + vH * 17.0) < clamp(season.y * 1.5 - vH * 0.5, 0.0, 1.0)) discard;
        }
    }
    finalColor = vec4(1.0);
}
)";

// шаг 5.28: море вокруг островов. Сетка - круги вокруг камеры (чем дальше, тем крупнее), высота - сумма слоёв волн;
// те же волны считает isl::waveH для качки лодок. Глубина берётся из карты дна: на мели волны гаснут, вода прозрачная
// и бирюзовая, у кромки пена и набегающие полосы; на глубине - тёмная, с отражением неба и солнечной дорожкой.
// шаг 5.42: волны и освещение воды написаны для игры заново (раньше здесь был шейдер с Shadertoy под некоммерческой
// лицензией) - теперь в коде воды нет чужих частей.
#define SEA_GLSL \
    "// ---- море (шаг 5.42): собственные волны игры. Высота - сумма бегущих волн: у каждой своё направление вокруг ветра,\n" \
    "// длина и скорость (чем короче волна, тем она медленнее - как на глубокой воде), форма exp(sin x - 1): острый гребень и\n" \
    "// пологая впадина. Точка сносится по наклону уже сложенных волн, поэтому мелкая рябь сгущается на гребнях крупных.\n" \
    "// Первые волны (до 14) лепят сетку, шесть самых крупных качают лодки (isl::waveH), все 26 дают нормаль в пикселе.\n" \
    "const float SEA_SCALE = 0.38, SEA_WMEAN = 0.4669;\n" \
    "vec2 seaDir(int i) { float a = 0.35 + 1.15 * (fract(float(i) * 0.618034) * 2.0 - 1.0); return vec2(cos(a), sin(a)); }\n" \
    "float whash(vec2 c) {\n" \
    "    uint x = uint(int(c.x)), y = uint(int(c.y));\n" \
    "    uint h = (x * 0x9E3779B1u) ^ (y * 0x85EBCA77u + 0x165667B1u);\n" \
    "    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;\n" \
    "    return float(h >> 8) * (1.0 / 16777216.0);\n" \
    "}\n" \
    "float wnoise(vec2 p) {\n" \
    "    vec2 i = floor(p), f = p - i;\n" \
    "    vec2 u = f * f * (3.0 - 2.0 * f);\n" \
    "    float a = whash(i), b = whash(i + vec2(1.0, 0.0)), c = whash(i + vec2(0.0, 1.0)), d = whash(i + vec2(1.0, 1.0));\n" \
    "    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);\n" \
    "}\n"
static const char* VS_WATER = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition;
uniform mat4 mvp;
uniform vec3 camPos; uniform vec2 org; uniform float time, sea;
uniform float flatK;            // шаг 5.35: 1 - вода в городе (река, пруд, канал): готовая плоская сетка, мелкая рябь
uniform sampler2D texture0; uniform vec4 hrect;
out vec3 wPos; out float vAtt;
)" SEA_GLSL R"(
void main() {
    if (flatK > 0.5) { wPos = vertexPosition; vAtt = 0.22; gl_Position = mvp * vec4(wPos - camPos, 0.0) + mvp * vec4(camPos, 1.0); return; }      // шаг 5.46: от камеры - берег не дрожит вдали от начала координат
    vec2 p = vertexPosition.xz + camPos.xz - org;
    vec4 hm = textureLod(texture0, clamp((p - hrect.xy) * hrect.zw, 0.0, 1.0), 0.0);
    float depth = mix(hm.r * 1.5, hm.g * 8.0, smoothstep(0.8, 1.0, hm.r));
    float k = clamp((depth - 0.2) / 3.0, 0.0, 1.0);
    float att = 0.12 + 0.88 * k * k * (3.0 - 2.0 * k);              // на мели волны гаснут
    float cell = 0.036 * (length(vertexPosition.xz) + 3.0);          // шаг сетки в этом месте: волны короче трёх шагов не лепим
    float f = 0.21, w = 1.0, h = 0.0, hm0 = 0.0;
    vec2 q = p;
    for (int i = 0; i < 14; i++) {
        vec2 dir = seaDir(i);
        float ph = dot(dir, q) * f + time * sqrt(9.8 * f) * 0.8 + float(i) * 1.7;
        float wave = exp(sin(ph) - 1.0);
        float keep = 1.0 - smoothstep(0.10, 0.30, cell * f * 0.159);      // волна короче трёх-четырёх шагов сетки заменяется средним
        h += mix(SEA_WMEAN, wave, keep) * w; hm0 += SEA_WMEAN * w;
        q += dir * (wave * cos(ph) * keep * w * 0.38 / f);
        w *= 0.87; f *= 1.20;
    }
    vAtt = att;
    wPos = vec3(p.x + org.x, sea + (h - hm0) * att * SEA_SCALE, p.y + org.y);
    gl_Position = mvp * vec4(wPos, 1.0);
}
)";
static const char* FS_WATER = SHOPSIM_GLSL_FS R"(
in vec3 wPos; in float vAtt;
uniform sampler2D texture0; uniform vec4 hrect;
uniform vec3 camPos, sunDir, sunCol, skyCol, zenith, horizon, fogCol;
uniform vec2 org;
uniform float time, sea, fogDensity, exposure, viewFar, iterF, flatK, underK;
uniform vec4 subHole;      // шаг 5.59: игрок внутри подводной лодки - в её корпусе воду не рисуем (x, z, sin, cos курса; z = 0 - нет)
out vec4 finalColor;
)" SEA_GLSL R"(
// высота воды над уровнем моря, м: 6 крупных волн и ещё до 20 мелких (на слабой графике меньше)
float seaH(vec2 p) {
    float f = 0.21, w = 1.0, h = 0.0, hm0 = 0.0;
    vec2 q = p;
    int n = 6 + int(clamp(iterF, 0.0, 5.0)) * 4;
    for (int i = 0; i < 26; i++) {
        if (i >= n) break;
        vec2 dir = seaDir(i);
        float ph = dot(dir, q) * f + time * sqrt(9.8 * f) * 0.8 + float(i) * 1.7;
        float wave = exp(sin(ph) - 1.0);
        h += wave * w; hm0 += SEA_WMEAN * w;
        q += dir * (wave * cos(ph) * w * 0.38 / f);
        w *= 0.87; f *= 1.20;
    }
    return (h - hm0) * vAtt * SEA_SCALE;
}
float vnoise(vec2 p) { return wnoise(p); }
vec3 skyDisp(vec3 e) { return mix(horizon, zenith, pow(clamp(e.y, 0.0, 1.0), 0.55)); }       // небо то же, что рисуется над морем
vec3 tone(vec3 c) { return pow(1.0 - exp(-c * exposure), vec3(1.0 / 2.2)); }
void main() {
    vec2 p = wPos.xz - org;
    if (dot(subHole.zw, subHole.zw) > 0.5) {
        vec2 sd = wPos.xz - subHole.xy;
        float al = sd.x * subHole.z + sd.y * subHole.w, ac = abs(sd.x * subHole.w - sd.y * subHole.z);
        float lim = al < 5.4 ? 1.78 : 1.78 * sqrt(max(1.0 - (al - 5.4) * (al - 5.4) / 5.0, 0.0));
        if (al > -5.7 && al < 7.65 && ac < lim) discard;
    }
    vec4 hm = texture(texture0, clamp((p - hrect.xy) * hrect.zw, 0.0, 1.0));
    float depth = max(mix(hm.r * 1.5, hm.g * 8.0, smoothstep(0.8, 1.0, hm.r)) + (wPos.y - sea), 0.0);
    if (flatK > 0.5) depth = 6.0;                              // вода в городе: глубокая, без прибоя
    vec3 dist = wPos - camPos;
    float dl = length(dist);
    vec3 eye = dist / dl;
    float foot = dl * 0.0016 / max(-eye.y, 0.06);
    // нормаль - по разности высот в соседних точках; шаг растёт с расстоянием, вдали поверхность сглаживается
    float eps = clamp(dl * dl * 0.00009, 0.004, 2.5);
    float h0 = seaH(p), hx = seaH(p + vec2(eps, 0.0)), hz = seaH(p + vec2(0.0, eps));
    vec3 n = normalize(vec3(h0 - hx, eps, h0 - hz));
    vec3 lightK = sunCol * max(sunDir.y, 0.0) * 0.6 + skyCol * 0.9;
    vec3 refW = tone(lightK);                                  // белое под нынешним светом - ночью море тёмное, на закате рыжее
    if (underK > 0.5) {                                        // шаг 5.58: вид из-под воды - зыбкое светлое зеркало, над головой круг неба
        float up = clamp(eye.y + (n.x + n.z) * 0.45, 0.0, 1.0);
        float win = smoothstep(0.50, 0.82, up);
        vec3 c = mix(fogCol * 1.25, refW * vec3(0.62, 0.98, 1.0), win * 0.9);
        c += refW * pow(max(dot(normalize(vec3(n.x * 2.0, 1.0, n.z * 2.0)), sunDir), 0.0), 90.0) * 0.6;
        float fu = 1.0 - exp(-pow(dl * fogDensity, 2.0));
        finalColor = vec4(mix(clamp(c, 0.0, 1.0), fogCol, fu), 1.0);
        return;
    }
    // отражение неба по Френелю (приближение Шлика)
    float cosV = clamp(dot(n, -eye), 0.0, 1.0);
    float fres = min(0.02 + 0.98 * pow(1.0 - cosV, 5.0), 0.55);
    vec3 R = reflect(eye, n); R.y = abs(R.y);
    vec3 reflected = skyDisp(R);
    // толща воды: тёмная сине-зелёная, гребни просвечивают - особенно если смотреть в сторону солнца
    float hn = h0 / (SEA_SCALE * max(vAtt, 0.05));
    float thru = clamp(0.30 + hn * 0.35, 0.0, 1.0) * (0.45 + 0.55 * pow(clamp(dot(eye, sunDir) * 0.5 + 0.5, 0.0, 1.0), 2.0));
    thru *= max(1.0 - dl * dl * 0.000004, 0.25);
    float lam = clamp(dot(n, normalize(sunDir + vec3(0.0, 0.35, 0.0))) * 0.5 + 0.5, 0.0, 1.0);
    vec3 body = mix(vec3(0.020, 0.185, 0.300), vec3(0.150, 0.500, 0.455), thru) * (0.66 + 0.46 * lam * lam) * refW;
    // мелководье прозрачное и бирюзовое
    float path = depth / max(-eye.y, 0.3);                     // сколько воды проходит луч взгляда
    body = mix(body, tone(vec3(0.09, 0.62, 0.58) * lightK), exp(-path * 0.40));
    vec3 col = mix(body, reflected, fres);
    // солнечная дорожка: блик тем шире, чем дальше вода
    float sunMax = max(sunCol.r, max(sunCol.g, sunCol.b));
    float shin = clamp(640.0 / dl, 2.5, 140.0);
    float glint = pow(max(dot(R, sunDir), 0.0), shin) * (shin + 7.0) * 0.04;
    col += (sunCol / max(sunMax, 0.001)) * glint * max(refW.r, max(refW.g, refW.b)) * smoothstep(-0.02, 0.06, sunDir.y);
    float alpha = mix(1.0 - exp(-path * 0.85), 1.0, min(fres * 1.6, 1.0));
    // пена - кромка прибоя, полосы, набегающие на берег, барашки на гребнях
    float gust = vnoise(p * 0.045 + vec2(time * 0.02, 0.0)) * vnoise(p * 0.11 - vec2(0.0, time * 0.03));
    float fn = mix(vnoise(p * 1.7 + vec2(time * 0.3, -time * 0.2)) * 0.6 + vnoise(p * 4.1 - vec2(time * 0.25)) * 0.4, 0.5, clamp(foot * 1.5, 0.0, 1.0));
    float edge = smoothstep(0.42, 0.0, depth) * smoothstep(0.20, 0.70, fn + 0.28);
    float lines = smoothstep(0.72, 1.0, sin(depth * 5.5 + time * 1.3 + fn * 2.2)) * smoothstep(1.7, 0.25, depth) * smoothstep(0.03, 0.2, depth);
    float crest = smoothstep(0.30, 0.52, h0) * smoothstep(0.40, 0.78, fn) * vAtt * smoothstep(0.10, 0.36, gust);
    float foam = clamp(edge + lines * 0.55 + crest * 0.8, 0.0, 1.0) * (1.0 - smoothstep(300.0, 700.0, dl));
    col = mix(col, tone(vec3(0.92) * (sunCol * max(sunDir.y, 0.0) * 0.55 + skyCol)), foam);
    alpha = max(alpha, foam * 0.92) * smoothstep(0.0, 0.035, depth);
    col = clamp(col, 0.0, 1.0);
    float fog = 1.0 - exp(-pow(dl * fogDensity, 2.0));
    if (viewFar > 1.0) fog = max(fog, smoothstep(viewFar * 0.70, viewFar * 0.98, dl));
    fog = max(fog, smoothstep(2300.0, 3100.0, dl));
    finalColor = vec4(mix(col, fogCol, fog), alpha);
}
)";

// шаг 5.34: дождь на стекле (капли, дорожки, запотевшее стекло). В автобусе и за рулём под дождём кадр рисуется в
// текстуру с уменьшенными копиями и выводится через этот шейдер; сила запотевания задаётся игрой (пассажиру стекло не
// протирают, водителю - дворники).
// шаг 5.42: капли написаны для игры заново (раньше здесь был шейдер с Shadertoy под некоммерческой лицензией).
// Стекло разбито на клетки. В высоких клетках живут бегущие капли: каждая сползает рывками по своей извилистой дорожке
// и оставляет за собой протёртый след с мелкими каплями; в мелких клетках - неподвижные капли, которые появляются и
// высыхают. Капля работает как линза: картинка за ней сдвигается от центра капли (без разностных нормалей).
static const char* FS_DROPS = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;
uniform float time, rainK, fogK, maskOn, glassOn, dropScale;
uniform vec3 camPos;
uniform sampler2D depthTex;
uniform mat4 invVP;
uniform vec4 boxA, boxB;      // салон автобуса: центр и полуширина; направление (x, z), полудлина, высота
uniform vec2 res;
out vec4 finalColor;
float rnd1(float n) { return fract(sin(n * 91.3458) * 47453.5453); }
vec3 rnd3(vec2 c) {
    float n = dot(c, vec2(41.37, 289.13));
    return fract(sin(vec3(n, n + 17.71, n + 53.19)) * vec3(43758.5453, 22578.1459, 19642.3490));
}
// извилистая дорожка: по ней идёт и капля, и её след
float track(float y, float seed) { return sin(y * 23.0 + seed * 40.0) * 0.07 + sin(y * 61.0 + seed * 17.0) * 0.025; }
// бегущие капли. Возвращает: xy - сдвиг картинки (линза), z - сила капли 0..1, w - протёртый след 0..1
vec4 runners(vec2 uv, float t, float cols, float amount) {
    const float TALL = 3.6;                                   // клетка в 3,6 раза выше своей ширины
    float cx = floor(uv.x * cols);
    float speed = 0.16 + 0.14 * rnd1(cx * 3.17 + cols);
    vec2 g = vec2(uv.x * cols, uv.y * cols / TALL + t * speed + rnd1(cx * 7.31 + cols) * 20.0);
    vec2 id = vec2(cx, floor(g.y));
    vec2 f = vec2(fract(g.x), fract(g.y));
    vec3 r = rnd3(id + cols);
    if (r.z > amount) return vec4(0.0);                        // в слабый дождь большинство клеток пустые
    // рывки: клетки ползут вниз равномерно, а капля четыре пятых времени висит на месте (в клетке она при этом
    // поднимается) и за оставшуюся пятую часть сползает
    float fq = 0.21 + 0.25 * r.y;
    float rise = min(speed * 0.8 / fq, 0.58);
    float ph = fract(t * fq + r.x);
    float yd = 0.2 + rise * (ph < 0.8 ? ph / 0.8 : 1.0 - (ph - 0.8) / 0.2);
    float base = 0.5 + (r.x - 0.5) * 0.36;
    float xd = base + track(uv.y, r.y);
    float size = 0.13 + 0.09 * r.y;
    vec2 dv = vec2(f.x - xd, (f.y - yd) * TALL);
    dv.y *= dv.y > 0.0 ? 0.72 : 1.0;                          // сверху капля вытянута
    float d = length(dv);
    float m = smoothstep(size, size * 0.35, d);
    vec2 lens = -dv / size * m;
    // след выше капли: полоса вдоль дорожки, чем дальше от капли, тем уже и слабее
    float up = (f.y - yd) * TALL;
    float fade = smoothstep(2.6, 0.0, up) * step(0.0, up);
    float trail = smoothstep(size * 0.75 * fade + 0.01, 0.0, abs(f.x - xd)) * fade;
    // мелкие капли, оставшиеся в следе
    float by = fract(uv.y * cols * 2.4 + r.x * 5.0) - 0.5;
    vec2 bd = vec2(f.x - xd - (r.y - 0.5) * 0.05, by / 2.4);
    float bead = smoothstep(0.05, 0.015, length(bd)) * fade * step(0.12, up);
    lens += -bd / 0.05 * bead;
    return vec4(lens, max(m, bead), trail);
}
// неподвижные капли: xy - сдвиг картинки, z - сила
vec3 beads(vec2 uv, float t, float cells, float amount) {
    vec2 g = uv * cells;
    vec2 id = floor(g), f = fract(g) - 0.5;
    vec3 r = rnd3(id + cells * 1.7);
    if (r.z > amount) return vec3(0.0);
    vec2 c = (r.xy - 0.5) * 0.56;
    float size = 0.10 + 0.16 * fract(r.z * 37.0);
    float life = fract(t * (0.35 + 0.5 * r.x) + r.y);         // появилась, повисела, высохла
    float k = smoothstep(0.0, 0.04, life) * smoothstep(1.0, 0.75, life);
    vec2 dv = f - c;
    float m = smoothstep(size, size * 0.4, length(dv)) * k;
    return vec3(-dv / size * m, m);
}
void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * res.xy) / res.y;
    vec2 UV = fragTexCoord;
    // шаг 5.37: капли привязаны к стеклу, а не к экрану. Луч из глаза через точку кадра пересекается со стенкой салона
    // (ящик в осях машины), и узор берётся по координатам точки на стенке: при повороте головы капли остаются на окне
    float glass = 1.0, nearK = 1.0;
    if (glassOn > 0.5) {
        vec4 fw = invVP * vec4(UV * 2.0 - 1.0, 1.0, 1.0);
        vec3 dw = normalize(fw.xyz / fw.w - camPos), ow = camPos - boxA.xyz;
        vec3 o = vec3(ow.x * boxB.y - ow.z * boxB.x, ow.y, ow.x * boxB.x + ow.z * boxB.y);      // поперёк, вверх, вдоль
        vec3 d = vec3(dw.x * boxB.y - dw.z * boxB.x, dw.y, dw.x * boxB.x + dw.z * boxB.y);
        float tx = abs(d.x) > 1e-4 ? ((d.x > 0.0 ? boxA.w : -boxA.w) - o.x) / d.x : 1e6;
        float tz = abs(d.z) > 1e-4 ? ((d.z > 0.0 ? boxB.z : -boxB.z) - o.z) / d.z : 1e6;
        float tt = min(tx, tz);
        vec3 h = o + d * tt;
        if (tt < 0.0 || h.y > boxB.w) glass = 0.0;                                             // крыша: стекла нет
        uv = tx < tz ? vec2(h.z + (d.x > 0.0 ? 17.3 : 41.7), h.y) : vec2(h.x + (d.z > 0.0 ? 71.1 : 93.9), h.y);
        uv *= dropScale;
        nearK = smoothstep(16.0, 6.0, tt);                                                     // дальнее стекло: капли слишком мелкие, остаётся одна муть
    } else uv *= 0.7;
    float t = time;
    float maxBlur = mix(0.9, 2.0, rainK) * fogK;           // шаг 5.36: стекло почти не мутное
    float minBlur = 0.3 * fogK;
    // три слоя: редкие крупные бегущие капли, частые мелкие бегущие, россыпь неподвижных
    vec4 a = runners(uv, t, 11.0, smoothstep(0.15, 0.85, rainK) * 0.75);
    vec4 b = runners(uv * 1.9 + 3.7, t * 1.15, 11.0, smoothstep(0.0, 0.6, rainK) * 0.65);
    vec3 s1 = beads(uv, t * 0.05, 34.0, 0.25 + 0.5 * rainK);
    vec3 s2 = beads(uv + 0.31, t * 0.08, 58.0, 0.20 + 0.4 * rainK);
    float trail = max(a.w, b.w);
    s1 *= 1.0 - trail; s2 *= 1.0 - trail;                   // бегущая капля смывает мелкие
    float drop = clamp(a.z + b.z + s1.z + s2.z, 0.0, 1.0);
    vec2 lens = (a.xy * 0.030 + b.xy * 0.018 + s1.xy * 0.012 + s2.xy * 0.008) * vec2(res.y / res.x, 1.0);
    float focus = mix(maxBlur - trail * fogK, minBlur, smoothstep(0.1, 0.25, drop));
    vec3 col = textureLod(texture0, UV + lens * nearK, max(focus, 0.0)).rgb;
    col += vec3(0.05) * smoothstep(0.5, 1.0, drop) * clamp(lens.y * 60.0, 0.0, 1.0) * nearK;      // блик у верхнего края капли
    // шаг 5.36: в автобусе капли только на стёклах: по глубине кадра находится точка мира, и если она внутри салона
    // (поручни, сиденья, пассажиры, стенки) - там кадр остаётся чистым
    vec4 plain = textureLod(texture0, UV, 0.0);
    if (maskOn > 0.5) {
        float d = texture(depthTex, UV).r;
        vec4 w = invVP * vec4(UV * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
        vec3 p = w.xyz / w.w - boxA.xyz;
        float lz = p.x * boxB.x + p.z * boxB.y, lx = p.x * boxB.y - p.z * boxB.x;
        if (abs(lx) < boxA.w && abs(lz) < boxB.z && p.y < boxB.w) glass = 0.0;
    }
    finalColor = vec4(mix(plain.rgb, col, glass), 1.0);
}
)";

// шаг 5.42: объёмный свет. Готовый кадр выводится на экран через этот шейдер: для каждой точки экрана луч взгляда
// проходится шагами от глаза до того, что видно в этой точке (расстояние - из глубины кадра), и на каждом шаге по карте
// теней проверяется, освещён ли воздух солнцем. Освещённый воздух светится (сильнее всего - если смотреть в сторону
// солнца), воздух в тени - нет: так получаются лучи между домами и сквозь кроны, а в дымку и туман - столбы света.
// Это трассировка лучей по карте теней (ray marching), а не аппаратная трассировка видеокарты.
static const char* FS_VOL = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;
uniform sampler2D depthTex;
uniform sampler2D shadowTex;
uniform mat4 invVP, lightVP;
uniform vec3 camPos, sunDir, shaftCol;
uniform vec4 volP;            // плотность воздуха, дальность прохода, число шагов, сила
out vec4 finalColor;
void main() {
    vec2 uv = fragTexCoord;
    vec3 base = texture(texture0, uv).rgb;
    float dz = texture(depthTex, uv).r;
    vec4 w = invVP * vec4(uv * 2.0 - 1.0, dz * 2.0 - 1.0, 1.0);
    vec3 ray = w.xyz / w.w - camPos;
    float len = length(ray);
    vec3 dir = ray / max(len, 1e-4);
    float far = min(len, volP.y);
    int n = int(volP.z);
    // сдвиг начала луча свой у каждой точки экрана (решётка 4x4 с перестановкой): полосы от редких шагов превращаются в мелкое зерно
    vec2 px = floor(mod(gl_FragCoord.xy, 4.0));
    float jit = fract((px.x * 5.0 + px.y * 11.0 + mod(px.x * px.y, 3.0) * 7.0) / 16.0 + 0.03125);
    float lit = 0.0;
    for (int i = 0; i < 32; i++) {
        if (i >= n) break;
        float u = (float(i) + jit) / float(n);
        float t = far * u * u;                              // шаги чаще вблизи: там тени деревьев и домов режут воздух на лучи
        vec4 lp = lightVP * vec4(camPos + dir * t, 1.0);
        vec3 q = lp.xyz / lp.w * 0.5 + 0.5;
        float s = 1.0;
        if (q.x > 0.002 && q.x < 0.998 && q.y > 0.002 && q.y < 0.998 && q.z < 1.0) s = step(q.z - 0.0015, texture(shadowTex, q.xy).r);
        lit += s * exp(-t * (volP.x * 0.6 + 0.0143)) * (2.0 * u * far / float(n));      // дальний воздух весит меньше ближнего
    }
    float depthLit = volP.x * lit;
    // рассеяние вперёд: в сторону солнца воздух светится во много раз сильнее (функция Хеньи - Гринстейна, g = 0.6)
    float c = dot(dir, sunDir);
    float hg = 0.64 / pow(1.36 - 1.2 * c, 1.5) / 10.0;
    float amount = (1.0 - exp(-depthLit)) * (0.26 + 1.6 * hg) * volP.w;
    vec3 add = shaftCol * clamp(amount, 0.0, 1.0);
    finalColor = vec4(base + add * (1.0 - base), 1.0);     // сложение «экраном»: белое не пересвечивается
}
)";

// ------------------------------------------------------------------ шаг 5.44: «улучшенная графика»
// Аппаратной трассировки лучей в OpenGL 3.3 / ES 3 нет, поэтому лучи пускаются по буферу глубины кадра:
// 1) FS_AO (в половину размера): затенение в углах и щелях и отсвет от соседних освещённых поверхностей (один отскок света);
// 2) FS_AOBLUR: размытие этого слоя с учётом глубины (зерно выборок уходит, края предметов остаются);
// 3) FS_BRIGHT (в четверть размера): яркие места кадра - заготовка для свечения;
// 4) FS_POST: сборка. Сглаживание лесенок (по перепадам яркости), резкость на ровных местах, затенение и отсвет,
//    контактная тень (короткий луч к солнцу по глубине: дотягивает тень до самого предмета), свечение, виньетка.
static const char* FS_AO = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;     // кадр
uniform sampler2D depthTex;
uniform vec4 prj;               // m10, m14, 1/m0, 1/m5 матрицы проекции
uniform vec4 aoP;               // радиус (м), сила отсвета, усиление затенения, число выборок
uniform vec2 texel;
out vec4 finalColor;
float lin(float d) { return prj.y / (d * 2.0 - 1.0 + prj.x); }
vec3 vpos(vec2 uv, float z) { return vec3((uv * 2.0 - 1.0) * z * prj.zw, -z); }
vec3 vposAt(vec2 uv) { return vpos(uv, lin(texture(depthTex, uv).r)); }
void main() {
    // слой вдвое меньше кадра: его точка лежит на стыке четырёх точек кадра. Берём одну из них, строго по центру,
    // иначе глубина читается «то слева, то справа» и на ровных стенах появляются полосы
    vec2 uv = (floor(fragTexCoord / texel) + 0.5) * texel;
    float d0 = texture(depthTex, uv).r;
    if (d0 > 0.99995) { finalColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
    float z = lin(d0);
    vec3 P = vpos(uv, z);
    // нормаль - по ближайшим по глубине соседям (иначе на краях предметов она ломается)
    vec3 Pl = vposAt(uv - vec2(texel.x, 0.0)), Pr = vposAt(uv + vec2(texel.x, 0.0));
    vec3 Pd = vposAt(uv - vec2(0.0, texel.y)), Pu = vposAt(uv + vec2(0.0, texel.y));
    vec3 dx = abs(Pl.z - P.z) < abs(Pr.z - P.z) ? P - Pl : Pr - P;
    vec3 dy = abs(Pd.z - P.z) < abs(Pu.z - P.z) ? P - Pd : Pu - P;
    vec3 N = normalize(cross(dx, dy));
    // радиус растёт с расстоянием: вблизи - щели и углы, вдали - дворы и подножия домов
    float rad = aoP.x * clamp(0.55 + z * 0.03, 0.55, 2.0);
    float rpx = min(rad / (z * prj.w) * 0.5, 0.11);         // радиус в долях высоты экрана
    rad = rpx * z * prj.w * 2.0;
    vec2 pp = floor(mod(gl_FragCoord.xy, 4.0));
    float jit = fract((pp.x * 5.0 + pp.y * 11.0 + mod(pp.x * pp.y, 3.0) * 7.0) / 16.0 + 0.03125);
    float ang = jit * 6.2831853;
    int n = int(aoP.w);
    float occ = 0.0;
    vec3 gi = vec3(0.0);
    float foot = z * prj.w * 2.0 * texel.y * 0.5;
    float aspect = texel.x / texel.y;
    for (int i = 0; i < 16; i++) {
        if (i >= n) break;
        float fi = (float(i) + 0.5) / float(n);
        float r = sqrt(fi) * rpx, a = ang + float(i) * 2.399963;
        vec2 suv = uv + vec2(cos(a) * aspect, sin(a)) * r;
        if (suv.x < 0.001 || suv.x > 0.999 || suv.y < 0.001 || suv.y > 0.999) continue;
        suv = (floor(suv / texel) + 0.5) * texel;
        vec3 v = vposAt(suv) - P;
        float dd = dot(v, v), dl = sqrt(dd) + 1e-4;
        float nv = (dot(N, v) - foot) / dl;                 // запас на размер точки экрана: глубина известна только в её центре
        float fall = clamp(1.0 - dd / (rad * rad * 1.6), 0.0, 1.0);
        float o = max(nv - 0.10, 0.0) * fall * step(0.015, dl);
        occ += o;
        // отсвет: то, что заслоняет небо, само светит своим цветом (чем ярче сосед, тем заметнее)
        if (aoP.y > 0.0 && o > 0.0) { vec3 c = textureLod(texture0, suv, 0.0).rgb; gi += c * c * o; }
    }
    float ao = clamp(1.0 - occ / float(n) * aoP.z, 0.30, 1.0);
    finalColor = vec4(clamp(gi / float(n) * aoP.y, 0.0, 1.0), ao);
}
)";

static const char* FS_AOBLUR = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;     // слой затенения (половина кадра)
uniform sampler2D depthTex;
uniform vec4 prj;
uniform vec2 texel;             // размер точки этого слоя
out vec4 finalColor;
float lin(float d) { return prj.y / (d * 2.0 - 1.0 + prj.x); }
void main() {
    vec2 uv = fragTexCoord;
    float z = lin(texture(depthTex, uv + texel * 0.25).r);
    // допуск по глубине растёт с наклоном поверхности: иначе на стенах, уходящих вдаль, размытие отключается и видно зерно
    float slope = (abs(dFdx(z)) + abs(dFdy(z))) * 2.5;
    vec4 acc = vec4(0.0); float ws = 0.0;
    // четыре выборки на стыках точек слоя: каждая усредняет 2x2 точки, вместе - ровно клетка 4x4, в которой повторяется зерно
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        vec2 o = (vec2(float(i), float(j)) * 2.0 - 1.5) * texel;
        float zs = lin(texture(depthTex, uv + o + texel * 0.25).r);
        float w = 1.0 / (0.03 + abs(zs - z) / (0.10 + z * 0.012 + slope));
        acc += texture(texture0, uv + o) * w; ws += w;
    }
    finalColor = acc / ws;
}
)";

static const char* FS_BRIGHT = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;     // кадр
uniform vec2 texel;
uniform float thr;
out vec4 finalColor;
void main() {
    vec2 uv = fragTexCoord;
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        vec2 o = (vec2(float(i & 1), float(i >> 1)) * 2.0 - 1.0) * texel;
        vec3 c = textureLod(texture0, uv + o, 0.0).rgb;
        float l = max(c.r, max(c.g, c.b));
        acc += c * smoothstep(thr, thr + 0.22, l);         // до усреднения: маленький яркий фонарь не тонет в тёмном окружении
    }
    finalColor = vec4(acc * 0.25, 1.0);
}
)";

static const char* FS_POST = SHOPSIM_GLSL_FS R"(
in vec2 fragTexCoord; in vec4 fragColor;
uniform sampler2D texture0;     // кадр
uniform sampler2D depthTex;
uniform sampler2D aoTex;        // rgb отсвет, a затенение
uniform sampler2D glowTex;      // яркие места с уменьшенными копиями
uniform vec4 prj;
uniform vec4 fxP;               // сила затенения, свечения, резкости, виньетки
uniform vec4 fxQ;               // сила контактной тени, сглаживание (0/1), длина контактной тени (м), туманность 0..1
uniform vec3 sunV;              // направление на солнце в осях камеры
uniform vec2 texel;             // размер точки кадра
uniform vec2 dbg;               // x: ослабление затенения на ярком (улица 0.4, помещение 0), y: показать слой (1 затенение, 2 отсвет)
uniform vec4 film;              // шаг 5.64: плёнка: сила зерна, тон (больше нуля - теплее, меньше - холоднее), номер кадра зерна, раздельный тон теней и светов
out vec4 finalColor;
float lin(float d) { return prj.y / (d * 2.0 - 1.0 + prj.x); }
vec3 vpos(vec2 uv, float z) { return vec3((uv * 2.0 - 1.0) * z * prj.zw, -z); }
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 uv = fragTexCoord;
    vec3 c0 = textureLod(texture0, uv, 0.0).rgb;
    // ---- сглаживание лесенок и резкость: одни и те же четыре соседа
    vec3 cN = textureLod(texture0, uv + vec2(0.0, texel.y), 0.0).rgb, cS = textureLod(texture0, uv - vec2(0.0, texel.y), 0.0).rgb;
    vec3 cE = textureLod(texture0, uv + vec2(texel.x, 0.0), 0.0).rgb, cW = textureLod(texture0, uv - vec2(texel.x, 0.0), 0.0).rgb;
    float l0 = luma(c0), lN = luma(cN), lS = luma(cS), lE = luma(cE), lW = luma(cW);
    float lMin = min(l0, min(min(lN, lS), min(lE, lW))), lMax = max(l0, max(max(lN, lS), max(lE, lW)));
    vec3 col = c0;
    if (fxQ.y > 0.5 && lMax - lMin > max(0.035, lMax * 0.14)) {
        // край: размываем вдоль него (направление - поперёк перепада яркости)
        float lNE = luma(textureLod(texture0, uv + texel, 0.0).rgb), lSW = luma(textureLod(texture0, uv - texel, 0.0).rgb);
        float lNW = luma(textureLod(texture0, uv + vec2(-texel.x, texel.y), 0.0).rgb), lSE = luma(textureLod(texture0, uv + vec2(texel.x, -texel.y), 0.0).rgb);
        vec2 dir = vec2((lSW + lSE) - (lNW + lNE), (lNE + lSE) - (lNW + lSW));
        float rd = 1.0 / (min(abs(dir.x), abs(dir.y)) + max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078));
        dir = clamp(dir * rd, vec2(-6.0), vec2(6.0)) * texel;
        vec3 a = 0.5 * (textureLod(texture0, uv + dir * (1.0 / 3.0 - 0.5), 0.0).rgb + textureLod(texture0, uv + dir * (2.0 / 3.0 - 0.5), 0.0).rgb);
        vec3 b = a * 0.5 + 0.25 * (textureLod(texture0, uv - dir * 0.5, 0.0).rgb + textureLod(texture0, uv + dir * 0.5, 0.0).rgb);
        float lb = luma(b);
        float mn = min(lMin, min(min(lNW, lNE), min(lSW, lSE))), mx = max(lMax, max(max(lNW, lNE), max(lSW, lSE)));
        col = (lb < mn || lb > mx) ? a : b;
    } else if (fxP.z > 0.0) {
        // ровное место: резкость с ограничением (чтобы не появлялись ореолы)
        float w = -fxP.z * 0.20 * clamp(min(lMin, 1.0 - lMax) / max(lMax, 0.001), 0.0, 1.0);
        col = clamp((c0 + (cN + cS + cE + cW) * w) / (1.0 + 4.0 * w), 0.0, 1.0);
    }
    float d0 = texture(depthTex, uv).r;
    if (d0 < 0.99995 && (fxP.x > 0.0 || fxQ.x > 0.0)) {
        float z = lin(d0);
        float fadeFar = (1.0 - smoothstep(110.0, 300.0, z)) * (1.0 - fxQ.w * 0.6);
        float slope = (abs(dFdx(z)) + abs(dFdy(z))) * 2.5;
        float l = luma(col);
        // ---- затенение и отсвет: слой вдвое меньше кадра, четыре ближайшие точки с весом по глубине
        if (fxP.x > 0.0) {
            vec4 acc = vec4(0.0); float ws = 0.0;
            for (int i = 0; i < 4; i++) {
                vec2 o = (vec2(float(i & 1), float(i >> 1)) * 2.0 - 1.0) * texel;
                float zs = lin(texture(depthTex, uv + o).r);
                float w = 1.0 / (0.02 + abs(zs - z) / (0.10 + z * 0.012 + slope));
                acc += texture(aoTex, uv + o) * w; ws += w;
            }
            acc /= ws;
            // затенение касается рассеянного света: на залитом солнцем оно слабее, в тени и в пасмурный день - в полную силу
            float ao = mix(1.0, acc.a, fxP.x * fadeFar * (1.0 - dbg.x * smoothstep(0.50, 0.92, l)));
            col = col * ao + col * acc.rgb * fadeFar * fxP.x;
            if (dbg.y > 1.5) col = acc.rgb * 3.0; else if (dbg.y > 0.5) col = vec3(acc.a);
        }
        // ---- контактная тень: короткий луч к солнцу по буферу глубины
        if (fxQ.x > 0.0 && z < 70.0 && l > 0.22) {
            vec3 P = vpos(uv, z);
            vec3 Px = vpos(uv + vec2(texel.x, 0.0), lin(texture(depthTex, uv + vec2(texel.x, 0.0)).r));
            vec3 Py = vpos(uv + vec2(0.0, texel.y), lin(texture(depthTex, uv + vec2(0.0, texel.y)).r));
            vec3 N = normalize(cross(Px - P, Py - P));
            if (dot(N, sunV) > 0.03) {
                float len = fxQ.z * clamp(0.45 + z * 0.035, 0.45, 2.2);
                vec2 pq = floor(mod(gl_FragCoord.xy, 2.0));
                float jit = (pq.x * 2.0 + pq.y * 3.0 - pq.x * pq.y * 4.0) * 0.25;       // 0, 0.5, 0.75, 0.25 в клетке 2x2
                float hit = 0.0;
                for (int i = 0; i < 10; i++) {
                    float t = len * (float(i) + 0.35 + jit * 0.6) / 10.0;
                    vec3 Q = P + N * (0.012 + z * 0.0025) + sunV * t;
                    if (Q.z > -0.05) break;
                    vec2 quv = Q.xy / (-Q.z * prj.zw) * 0.5 + 0.5;
                    if (quv.x < 0.0 || quv.x > 1.0 || quv.y < 0.0 || quv.y > 1.0) break;
                    float diff = -Q.z - lin(texture(depthTex, quv).r);       // > 0: луч ушёл за поверхность
                    if (diff > 0.012 + z * 0.004 + slope && diff < 0.30 + z * 0.03 + slope) { hit = 1.0 - float(i) / 10.0 * 0.6; break; }
                }
                col *= 1.0 - hit * fxQ.x * (1.0 - smoothstep(45.0, 70.0, z)) * smoothstep(0.22, 0.50, l);
            }
        }
    }
    // ---- свечение: яркие места из уменьшенных копий добавляются мягким ореолом
    if (fxP.y > 0.0) {
        vec3 gl = textureLod(glowTex, uv, 0.0).rgb * 0.30 + textureLod(glowTex, uv, 1.0).rgb * 0.30
                + textureLod(glowTex, uv, 2.0).rgb * 0.22 + textureLod(glowTex, uv, 3.5).rgb * 0.18;
        gl *= fxP.y;
        col = col + gl * (1.0 - col);                        // сложение «экраном»: белое не пересвечивается
    }
    // ---- виньетка: углы кадра чуть темнее
    vec2 q = uv - 0.5;
    col *= 1.0 - fxP.w * smoothstep(0.25, 0.95, dot(q, q) * 2.0);
    // ---- шаг 5.64: плёнка. Вечером кадр теплее, в пасмурный день и ночью холоднее; тени чуть уходят в синий, света - в жёлтый;
    // сверху мелкое зерно (в тенях заметнее), оно меняется 24 раза в секунду. Слишком ровная картинка выдаёт компьютер
    if (film.x > 0.0 || film.w > 0.0) {
        float l = luma(col);
        col *= mix(vec3(1.0), film.y > 0.0 ? vec3(1.07, 1.0, 0.88) : vec3(0.92, 0.99, 1.08), abs(film.y));
        col += (vec3(-0.012, 0.0, 0.016) * (1.0 - l) + vec3(0.014, 0.005, -0.014) * l) * film.w;
        vec2 gp = floor(gl_FragCoord.xy) + film.z * vec2(37.0, 91.0);
        float n = fract(sin(dot(gp, vec2(12.9898, 78.233))) * 43758.5453) + fract(sin(dot(gp, vec2(39.3468, 11.135))) * 24634.6345) - 1.0;
        col = clamp(col + n * film.x * (0.40 + 0.60 * (1.0 - l)), 0.0, 1.0);
    }
    finalColor = vec4(col, 1.0);
}
)";

static const char* VS_SKY = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition;
uniform mat4 mvp;
out vec3 vDir;
void main() { vDir = vertexPosition; gl_Position = mvp * vec4(vertexPosition, 1.0); }
)";
static const char* FS_SKY = SHOPSIM_GLSL_FS R"(
in vec3 vDir;
uniform vec3 sunDir, sunCol, zenith, horizon, cloudCol;
uniform float time, night;
uniform float cover, fogK;      // шаг 5.8: облачность 0..1, туман 0..1
uniform vec3 bolt;              // молния: азимут, случайное число, яркость
uniform float moonPh;           // шаг 5.19: фаза луны 0..1 (0.5 - полнолуние)
uniform vec3 glow, sunTrue;     // шаг 5.42: зарево зари и настоящее направление на солнце
uniform vec4 anti;              // полоса напротив солнца в сумерках: цвет и сила
uniform float rainbowK;         // радуга 0..1
uniform float cloudQ;           // 0 - плоский слой (отражения), 1 - плоские облака с рваными краями, 2 - объёмные облака в небе (высокая графика)
uniform vec3 camPos;
out vec4 finalColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// шаг 5.19: звёзды. Раньше небо делилось на клетки проекцией d.xz / d.y с числами в сотни тысяч под sin() - на телефонах
// точности не хватало и звёзды выстраивались в полосы. Теперь клетки - на гранях куба (числа до тысячи), хеш без sin().
float h21(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
vec3 starLayer(vec3 d, float N, float dens, float seed, float r0) {
    vec3 a = abs(d);
    vec2 uv; float face;
    if (a.y >= a.x && a.y >= a.z) { uv = d.xz / a.y; face = 0.0; }
    else if (a.x >= a.z) { uv = d.zy / a.x; face = d.x > 0.0 ? 1.0 : 2.0; }
    else { uv = d.xy / a.z; face = d.z > 0.0 ? 3.0 : 4.0; }
    vec2 g = (uv + 1.0) * 0.5 * N;
    vec2 id = floor(g) + vec2(face * 211.0 + seed, seed * 3.0);
    float h = h21(id);
    if (h > dens) return vec3(0.0);
    vec2 o = vec2(h21(id + 17.3), h21(id + 41.7)) * 0.5 + 0.25;
    float m = h21(id + 91.1);
    float br = 0.22 + 0.78 * m * m * m;                      // ярких мало, тусклых много
    float r = r0 * (0.75 + 0.9 * m * m);
    float core = smoothstep(r, r * 0.2, length(fract(g) - o));
    float tw = 0.80 + 0.20 * sin(time * (1.3 + 3.0 * h21(id + 5.5)) + h * 60.0);     // мерцание
    vec3 tint = mix(vec3(0.72, 0.82, 1.0), vec3(1.0, 0.84, 0.64), h21(id + 63.0));
    return mix(vec3(1.0), tint, 0.6) * core * br * tw;
}
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p) {
    float a = 0.5, s = 0.0;
    for (int i = 0; i < 5; i++) { s += a * noise(p); p = p * 2.03 + 11.7; a *= 0.5; }
    return s;
}
// шаг 5.42: плоские облака написаны для игры заново (раньше здесь был шейдер с Shadertoy без явной лицензии).
// Точка на плоскости облаков, куда смотрит луч, сдвигается шумом (от этого края рваные), плотность - сумма крупного и
// мелкого шума; порог задаёт облачность. Свет: плотность сравнивается с соседней точкой в сторону солнца - край,
// обращённый к солнцу, светлый, середина и дальняя сторона тёмные.
// p - точка на плоскости облаков; возвращает цвет облака (rgb) и долю неба, закрытую им (a)
vec4 cloudsFlat(vec2 p, float cov, float sunK) {
    vec2 wind = vec2(time * 0.0065, time * 0.0027);
    vec2 q = p * 1.9 + wind;
    vec2 warp = vec2(fbm(q * 0.55 + vec2(3.1, 8.4)), fbm(q * 0.55 + vec2(7.7, 1.3))) - 0.5;
    vec2 qq = q + warp * 1.3;
    float fine = fbm(q * 3.6 - wind * 2.0 + warp * 0.9);
    float dens = fbm(qq) * 0.72 + fine * 0.28;
    float thr = mix(0.66, 0.24, cov), soft = mix(0.075, 0.26, cov * cov);
    float a = smoothstep(thr, thr + soft, dens);
    if (a < 0.002) return vec4(0.0);
    vec2 sd = normalize(sunDir.xz + vec2(1e-4, 0.0)) * 0.09;
    float toSun = fbm(qq + sd) * 0.72 + fine * 0.28;
    float lit = clamp(0.5 + (dens - toSun) * 6.0, 0.0, 1.0);
    float thick = smoothstep(thr + soft * 0.3, thr + 0.30, dens);
    float shade = mix(1.10, mix(0.46, 0.84, lit), thick * mix(0.80, 1.0, cov));
    shade *= 0.88 + 0.24 * fine;
    vec3 c = cloudCol * shade + sunCol * sunK * (1.0 - thick) * 0.10;
    return vec4(c, a * mix(0.93, 1.0, cov));
}
// ---- шаг 5.35: объёмные облака - "study of volumetric clouds" из набора shaderbox,
// Copyright (c) 2017 Valentin Galea, лицензия MIT, https://github.com/valentingalea/shaderbox (src/app_clouds.h,
// volumetric.h, fbm.h, noise_iq.h; шум - Inigo Quilez, https://www.shadertoy.com/view/4sfGzS, MIT).
// Слой облаков лежит на настоящей высоте над городом (низ 900 м, толщина 750 м): луч взгляда идёт сквозь слой шагами,
// в каждой точке плотность берётся из шума, а свет - вторым коротким лучом к солнцу. Облака привязаны к миру, а не к
// экрану: если идти или ехать, они остаются на месте и медленно плывут по ветру.
#define VG_UNIT 6.0                 // метров в одной единице исходного шейдера
#define VG_STEPS 24
#define VG_LSTEPS 3
const float vg_thick = 125.0, vg_sigma = 0.15, vg_sun_power = 8.0, vg_g = 0.2;
float vg_hash(float n) { return fract(sin(n) * 753.5453123); }
float vg_noise(vec3 x) {
    vec3 p = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float n = p.x + p.y * 157.0 + 113.0 * p.z;
    return mix(mix(mix(vg_hash(n +   0.0), vg_hash(n +   1.0), f.x),
                   mix(vg_hash(n + 157.0), vg_hash(n + 158.0), f.x), f.y),
               mix(mix(vg_hash(n + 113.0), vg_hash(n + 114.0), f.x),
                   mix(vg_hash(n + 270.0), vg_hash(n + 271.0), f.x), f.y), f.z);
}
float vg_fbm(vec3 pos, float lacunarity, float init_gain, float gain, int oct) {
    vec3 p = pos; float H = init_gain; float t = 0.0;
    for (int i = 0; i < oct; i++) { t += vg_noise(p) * H; p *= lacunarity; H *= gain; }
    return t;
}
float vg_density(vec3 pos_in, float cov, int oct) {
    vec3 pos = pos_in * 0.001;
    float shape = vg_fbm(pos * 2.03, 2.64, 0.5, 0.5, oct);
    float cv = 1.0 - cov;
    return shape * smoothstep(cv, cv + 0.0135, shape);
}
float vg_hg(float mu) { return (1.0 - vg_g * vg_g) / ((4.0 + 3.14159265) * pow(1.0 + vg_g * vg_g - 2.0 * vg_g * mu, 1.5)); }
float vg_illum(vec3 origin, vec3 V, vec3 L, float cov) {
    float dt = vg_thick / float(VG_LSTEPS) * 0.22;
    vec3 pos = origin + L * dt;
    float tr = 1.0;
    for (int i = 0; i < VG_LSTEPS; i++) {
        float density = vg_density(pos, cov, 3);
        tr *= exp(-density * vg_sigma * dt);
        pos += L * dt;
    }
    return tr * vg_sun_power * vg_hg(clamp(dot(L, V), 0.0, 1.0));
}
// d - луч взгляда; возвращает яркость облака (r), запас (g, b) и непрозрачность (a)
vec4 cloudsVol(vec3 d, float cov) {
    vec3 projection = d / d.y;
    vec3 eye = vec3(camPos.x, 0.0, camPos.z) / VG_UNIT;
    vec3 origin = eye + projection * max(150.0 - camPos.y / VG_UNIT, 20.0);
    origin += vec3(0.6, 0.0, 0.25) * time * (8.0 / VG_UNIT);          // ветер 8 м/с
    float dt = vg_thick / float(VG_STEPS);
    float t = dt * fract(sin(dot(d.xz, vec2(12.9898, 78.233)) * 91.7) * 43758.5453);
    float tr = 1.0, radiance = 0.0, alpha = 0.0;
    vec3 L = normalize(vec3(sunDir.x, max(sunDir.y, 0.12), sunDir.z));
    for (int i = 0; i < VG_STEPS; i++) {
        vec3 pos = origin + t * projection;
        t += dt;
        float density = vg_density(pos, cov, 4);
        if (density < 0.005) continue;
        float T_i = exp(-density * vg_sigma * dt);
        tr *= T_i;
        radiance += (density * vg_sigma) * vg_illum(pos, d, L, cov) * tr * dt;
        alpha += (1.0 - T_i) * (1.0 - alpha);
        if (alpha > 0.985) break;
    }
    return vec4(radiance, 0.0, 0.0, alpha * smoothstep(0.0, 0.2, d.y));
}
// шаг 5.42: цвет радуги поперёк дуги: x = 0 - фиолетовый край (внутри), 1 - красный (снаружи)
vec3 bow(float x) {
    vec3 sp = vec3(smoothstep(0.30, 0.72, x) + 0.45 * smoothstep(0.22, 0.0, x), 1.0 - abs(x - 0.50) * 2.3, smoothstep(0.62, 0.18, x));
    return clamp(sp, 0.0, 1.0) * smoothstep(-0.20, 0.15, x) * smoothstep(1.20, 0.85, x);
}
void main() {
    vec3 d = normalize(vDir);
    float h = max(d.y, 0.0);
    vec3 col = mix(horizon, zenith, pow(h, 0.55));
    // шаг 5.42: заря - зарево у горизонта со стороны солнца, напротив - розовая полоса над тенью Земли
    float az = dot(normalize(d.xz + vec2(1e-5, 0.0)), normalize(sunTrue.xz + vec2(1e-5, 0.0)));
    float toSun = pow(clamp(az * 0.5 + 0.5, 0.0, 1.0), 2.5);
    col += glow * toSun * exp(-h * 4.5) * 0.55;
    col = mix(col, anti.rgb, anti.a * pow(clamp(-az, 0.0, 1.0), 1.5) * smoothstep(0.015, 0.09, h) * exp(-max(h - 0.09, 0.0) * 7.0));
    col = mix(col, col * vec3(0.72, 0.78, 0.92), anti.a * pow(clamp(-az, 0.0, 1.0), 1.5) * smoothstep(0.05, 0.0, h));
    vec3 glowC = glow * (0.30 + 0.70 * toSun) * 0.40;          // облака снизу подсвечены зарёй
    float s = max(dot(d, sunDir), 0.0);
    float moonK = smoothstep(0.86, 0.97, night);            // ночью на месте солнца - луна (шаг 5.19: диск с фазой)
    col += sunCol * (pow(s, 900.0) * 3.0 * (1.0 - moonK) + pow(s, 12.0) * 0.22 * mix(1.0, 0.22, moonK) + pow(s, 220.0) * 0.4 * moonK);
    col += sunCol * vec3(1.0, 0.86, 0.66) * pow(s, 3.0) * 0.07 * (1.0 - night);      // шаг 5.45: широкий тёплый ореол вокруг солнца
    col = mix(col, col * vec3(0.90, 0.97, 1.10), (1.0 - night) * 0.5 * smoothstep(0.10, 0.75, h));      // зенит чуть гуще и синее
    if (moonK > 0.0 && s > 0.99) {
        vec3 mr = normalize(cross(vec3(0.0, 1.0, 0.0), sunDir)), mu = cross(sunDir, mr);
        vec2 q = vec2(dot(d, mr), dot(d, mu)) / 0.026;
        float rr = dot(q, q);
        if (rr < 1.0) {
            vec3 n = vec3(q, sqrt(1.0 - rr));
            float a = moonPh * 6.2831853;
            float lit = smoothstep(-0.03, 0.12, dot(n, vec3(sin(a), 0.0, -cos(a))));
            float sea = smoothstep(0.42, 0.66, noise(q * 1.7 + 2.0));
            vec3 mc = vec3(1.0, 0.97, 0.88) * (0.80 + 0.20 * noise(q * 4.0 + 7.0) - 0.20 * sea) * (lit * 1.05 + 0.03);
            col = mix(col, mc, smoothstep(1.0, 0.84, rr) * moonK);
        }
    }
    if (d.y > 0.0) {
        vec2 uv = d.xz / (d.y + 0.10) * 0.55 + vec2(time * 0.004, time * 0.0015);
        float c;
        if (cloudQ > 1.5 && d.y > 0.04) {
            vec4 cv = cloudsVol(d, mix(0.37, 0.80, cover));
            c = cv.a;
            float lum = cv.r / max(cv.a, 0.02);                // яркость самого облака: тёмный низ, светлые бока к солнцу
            // шаг 5.45: облака объёмнее по цвету - освещённые бока тёплые и яркие, тень и низ синеватые (а не просто серые)
            float li = clamp(lum * 0.72, 0.0, 1.0);
            vec3 cc = mix(cloudCol * vec3(0.47, 0.55, 0.70), cloudCol * vec3(1.20, 1.12, 1.00), li * li * (3.0 - 2.0 * li)) * mix(1.0, 0.62, cover) + sunCol * pow(s, 6.0) * 0.14 + glowC;
            col = mix(col, cc, c);
        } else if (cloudQ > 0.5) {
            vec2 cp = d.xz / (d.y + 0.12) * 0.42 + vec2(3.7, 1.9);
            vec4 cm = cloudsFlat(cp, cover, pow(s, 6.0));
            float hz = smoothstep(0.0, mix(0.14, 0.03, cover), d.y);
            c = cm.a * hz;
            col = mix(col, cm.rgb + glowC, c);
        } else {
        float n = fbm(uv);
        c = smoothstep(mix(0.50, 0.06, cover), mix(0.80, 0.40, cover), n) * smoothstep(0.0, mix(0.16, 0.03, cover), d.y);
        float n2 = fbm(uv * 2.3 + 3.1);
        vec3 cc = cloudCol * mix(0.75 + 0.25 * smoothstep(0.5, 0.9, n), 0.50 + 0.50 * n2 + 0.12 * n, cover) + sunCol * pow(s, 6.0) * 0.15 + glowC;
        col = mix(col, cc, c * mix(0.9, 1.0, cover));
        }
        if (bolt.z > 0.01 && d.y < 0.8) {           // молния: ломаная линия от тучи до горизонта
            float da = atan(d.z, d.x) - bolt.x;
            da = mod(da + 3.14159265, 6.2831853) - 3.14159265;
            float y = d.y;
            float off = (noise(vec2(y * 16.0, bolt.y)) - 0.5) * 0.24 + (noise(vec2(y * 55.0, bolt.y * 3.0)) - 0.5) * 0.06;
            float w = abs(da - off * (0.4 + y));
            float br = abs(da - off * (0.4 + y) - (0.62 - y) * 0.55 - (noise(vec2(y * 40.0, bolt.y + 9.0)) - 0.5) * 0.08);     // ветка
            float core = smoothstep(0.0045, 0.0, w) + 0.6 * smoothstep(0.003, 0.0, br) * step(y, 0.62) * step(0.25, y);
            col += vec3(0.86, 0.90, 1.0) * (core * 4.0 + exp(-w * 26.0) * 0.55) * bolt.z * smoothstep(0.8, 0.62, y);
        }
        float starK = smoothstep(0.50, 0.95, night) * (1.0 - c) * smoothstep(0.02, 0.22, d.y) * (1.0 - 0.75 * moonK * pow(s, 40.0));
        if (starK > 0.003) {
            vec3 mwN = normalize(vec3(0.42, 0.40, -0.81));                       // Млечный Путь: полоса по большому кругу
            float mb = dot(d, mwN);
            float mw = exp(-mb * mb * 16.0) * (0.30 + 0.70 * fbm(d.xz * 3.1 + d.y * 2.3 + 4.0));
            vec3 st = starLayer(d, 40.0, 0.24, 3.0, 0.045) * 1.15 + starLayer(d, 100.0, 0.20 + 0.25 * mw, 57.0, 0.085) * 0.60 + starLayer(d, 210.0, 0.10 + 0.45 * mw, 121.0, 0.15) * 0.34;
            col += (st + vec3(0.050, 0.058, 0.082) * mw) * starK;
        }
    }
    if (rainbowK > 0.01) {             // шаг 5.42: радуга - дуга в 42 градусах от точки напротив солнца, вторая (слабая, цвета наоборот) - в 51
        float ang = acos(clamp(dot(d, -sunTrue), -1.0, 1.0));
        float up = smoothstep(-0.02, 0.07, d.y);
        col += bow((ang - 0.705) / 0.037) * rainbowK * 0.30 * up;
        col += bow((0.925 - ang) / 0.055) * rainbowK * 0.09 * up;
        col += vec3(0.035) * rainbowK * smoothstep(0.705, 0.60, ang) * up;      // внутри дуги небо светлее
    }
    col = mix(col, horizon, clamp(fogK, 0.0, 1.0));
    finalColor = vec4(col, 1.0);
}
)";

// ------------------------------------------------------------------ время суток
// Шаг 5.8: время суток больше не три готовых набора, а плавный расчёт по часам, дню года и погоде (env.cpp).
// gSky и gFx - то, чем сейчас рисуется кадр (для миникарты и меню подставляются свои значения).
struct Fx {
    float wet = 0, snow = 0, rain = 0, snowfall = 0, cover = 0.12f, fog = 0, flash = 0, wind = 0.2f;
    Vector3 bolt{0, 0, 0}, grass{1, 1, 1};
    float season[4] = {0, 0, 0, 1};
    bool trail = false;
};
static float gFrostArg = -1;      // ключ --frost (снимки)
static env::Sky gSky;
static float gFrost = 0;          // шаг 5.19: иней на стёклах 0..1 (мороз ниже -3, полностью к -16)
static Fx gFx;
static bool gXmasInit = false;
static void takeEnv() {
    const env::State& e = env::S;
    gSky = e.sky;
    gFx.wet = e.wet; gFx.snow = e.snow; gFx.rain = e.rain; gFx.snowfall = e.snowfall; gFx.cover = e.cloud; gFx.fog = e.fog; gFx.flash = e.flash; gFx.wind = e.wind;
    gFx.bolt = {e.boltAz, e.boltSeed, e.flash};
    gFx.grass = e.grass;
    gFrost = gFrostArg >= 0 ? gFrostArg : std::clamp((-3.0f - e.tempC) / 13.0f, 0.0f, 1.0f);
    { bool xm = e.month == 11 || e.month == 0; if (xm != City::xmasOn || !gXmasInit) { gXmasInit = true; City::xmasOn = xm; mdl::setVisible("xmas_tree", xm); } }
    gFx.season[0] = e.leafAutumn; gFx.season[1] = e.leafFall; gFx.season[2] = e.leafFresh; gFx.season[3] = 1.0f;
}

// ------------------------------------------------------------------ глобальное состояние рендера
struct Chunk { int layer, mat; Mesh mesh; BoundingBox bb; bool detail = false; };     // detail: мелочь, вдали не рисуется (шаг 5.20)

static std::vector<Chunk> gChunks;
static Texture2D gTex[M_COUNT];
static float gAvgLum[M_COUNT];
static Material gMaterial[M_COUNT];
static Material gDepthMaterial[M_COUNT];
static bool gPomOn = true;              // шаг 5.51: рельефные текстуры (на низкой графике и с ключом --nopom выключены)
static bool gPomArg = true;
static bool gOldLook = false;           // шаг 5.65: ключ --oldlook (см. uniform oldLook)
static Texture2D gPomTex;
static Texture2D gPbrTex;               // шаг 5.54: высоты асфальта и кирпича (pbr_heights.jpg)
static Texture2D gEnvTex;        // шаг 5.53: панорама неба (Poly Haven, CC0) - отражения в стёклах
static Texture2D gTerrTex;       // шаг 5.52: карта гор Швейцарии для шейдера (строится из карты высот при запуске)
static bool gGrassSet = true;           // то же из настроек
static bool gGrassOn = true;            // трава крестиками (ключ --nograss, настройка "Трава")
static Shader gShader, gDepthShader, gSkyShader, gShaderInst, gDepthShaderInst, gShaderSkin, gDepthShaderSkin;
static bool gPeopleOk = false;
static float gSitFwd = 0.0f, gSitY = 0.0f, gSitTurn = 0.0f;   // подгонка посадки (ключ --sit вперёд высота поворот)
static std::vector<ppl::Inst> gSitters;                    // шаг 5.7: пенсионеры на скамейках (место постоянное, сидят днём)
static const std::vector<ppl::Inst>* gPeople = nullptr;     // люди в кадре (задаётся перед отрисовкой)
static Texture2D gRoomsTex;
static bool gModels = false;
static int argTrees = -1;
static float gDetail = 1.0f;          // множитель дальности полных 3D-моделей
static int gCloudQ = 1;               // облака: 1 - плоские, 2 - объёмные в небе (высокая графика на компьютере)
static int gCloudUser = -1;           // ключ --clouds
static int gRainGlass = -1;           // шаг 5.33: капли на стекле: -1 сам (в транспорте под дождём), 0 нет, 1 всегда
static Shader gDropShader = {};
static Shader gVolShader = {};        // шаг 5.42: объёмный свет (лучи солнца в воздухе)
// шаг 5.44: улучшенная графика - затенение и отсвет по буферу глубины, контактные тени, свечение, сглаживание, рельеф поверхностей
static bool gPostMips = false;
static Shader gAoShader = {}, gAoBlurShader = {}, gBrightShader = {}, gPostShader = {};
static RenderTexture2D gAoRT = {}, gAoRT2 = {}, gGlowRT = {}, gPostRT = {};
static int gFxArg = -1;               // ключ --fx: 0 выключить, 1 включить, 2..31 - отдельные части (биты: 1 затенение, 2 свечение, 4 сглаживание и резкость, 8 рельеф, 16 контактные тени)
static bool gFxSet = true;            // настройка «Улучшенная графика»
static inline int gFxBits() { return gFxArg == 0 ? 0 : gFxArg == 1 ? 31 : gFxArg > 1 ? gFxArg : (gFxSet ? 31 : 0); }
static inline bool gFxOn() { return (gFxBits() & 8) != 0; }
static int gVolArg = -1;              // ключ --vol
static bool gVolOn = true;            // настройка «Объёмный свет»
static bool gSceneDepthTex = true;   // у буфера кадра глубина - текстура (иначе капли в автобусе идут по всему кадру)
static bool gFirstPerson = true;      // шаг 5.36: в транспорте - вид с места водителя (V - переключить на камеру сзади)
static bool gCabOn = false; static cabin::State gCabSt; static Rectangle gViewBtn = {0, 0, 0, 0}; static int argView = -1; static float argCabLook[2] = {0, 0};
static bool gSceneMips = false;        // шаг 5.34: у текстуры кадра включены уменьшенные копии (для капель на стекле)
static float gSeaIter = 5.0f;          // шаг 5.34: сколько слоёв волн считает шейдер моря (на телефоне 3)
// шаг 5.20: замер нагрузки (--perf): сколько треугольников и вызовов рисования ушло на каждую часть кадра
extern "C" { extern long shopsimStatTris; extern int shopsimStatDraws; }
static bool gPerfOn = false;
// шаг 5.34: сколько памяти занято на каждом шаге загрузки (SHOPSIM_MEMDBG=1; только Linux)
static void memMark(const char* what) {
#if defined(__linux__) && !defined(__ANDROID__)
    static int on = -1;
    if (on < 0) on = getenv("SHOPSIM_MEMDBG") ? 1 : 0;
    if (!on) return;
    long sz = 0, rss = 0;
    if (FILE* f = fopen("/proc/self/statm", "r")) { if (fscanf(f, "%ld %ld", &sz, &rss) != 2) rss = 0; fclose(f); }
    // шаг 5.68: в песочнице с 2 ГБ памяти часть данных уходит в подкачку - честная цифра «занято» = в памяти + в подкачке
    long swapKb = 0;
    if (FILE* f = fopen("/proc/self/status", "r")) { char ln[160]; while (fgets(ln, sizeof ln, f)) if (!strncmp(ln, "VmSwap:", 7)) swapKb = atol(ln + 7); fclose(f); }
    printf("MEMDBG %-28s %5ld MB (в памяти %ld + подкачка %ld)\n", what, rss * 4096 / (1024 * 1024) + swapKb / 1024, rss * 4096 / (1024 * 1024), swapKb / 1024);
#else
    (void)what;
#endif
}
static int gMemFrame = 0;
struct PerfRow { const char* name; long tris; int draws; };
static std::vector<PerfRow> gPerfRows;
static long gPerfT0 = 0; static int gPerfD0 = 0;
static long gPerfMat[256];
static void perfBegin() { memset(gPerfMat, 0, sizeof gPerfMat); gPerfRows.clear(); shopsimStatTris = 0; shopsimStatDraws = 0; gPerfT0 = 0; gPerfD0 = 0; }
static void perfMark(const char* name) {
    if (gMemFrame < 1) { rlDrawRenderBatchActive(); memMark(name); }
    if (!gPerfOn) return;
    for (PerfRow& r : gPerfRows) if (r.name == name) { r.tris += shopsimStatTris - gPerfT0; r.draws += shopsimStatDraws - gPerfD0; gPerfT0 = shopsimStatTris; gPerfD0 = shopsimStatDraws; return; }
    gPerfRows.push_back({name, shopsimStatTris - gPerfT0, shopsimStatDraws - gPerfD0});
    gPerfT0 = shopsimStatTris; gPerfD0 = shopsimStatDraws;
}
static void perfPrint() {
    if (!gPerfOn) return;
    printf("PERF2 total tris=%ld draws=%d |", shopsimStatTris, shopsimStatDraws);
    for (const PerfRow& r : gPerfRows) if (r.tris || r.draws) printf(" %s %ld/%d", r.name, r.tris, r.draws);
    printf("\nPERF3 world3d by material:");
    for (int i = 0; i < 256; i++) if (gPerfMat[i] > 2000) printf(" %d:%ld", i, gPerfMat[i]);
    printf("\n");
}
static Mesh gSkyMesh;
static Material gSkyMaterial;
struct SceneLocs {
    int lightVP, normalOffset, shadowMap, sunDir, sunCol, skyCol, gndCol, fogCol, camPos, fogDensity, shadowOn, shadowTexel,
        night, emissiveK, avgLum, exposure, mode, roomSet, intLight;
    int dMode;
    int sSunDir, sSunCol, sZenith, sHorizon, sCloud, sTime, sNight;
};
static int gCutLocC = -1; static float gCutC[4] = {0, 0, 0, 0};
static int gCutLocA = -1, gCutLocB = -1; static bool gCutOn = false; static float gCutA[4] = {0, 0, 1, 0}, gCutB[4] = {0, 0, 0, 0};      // шаг 5.57: вырез дома, в котором стоит игрок
static void cutSet(bool on, bool holeOnly = false) {       // holeOnly (шаг 5.62): для земли - вырезать только лестничную клетку
    if (!gCutOn || gCutLocB < 0) return;
    if (holeOnly && gCutC[2] <= 0) return;
    rlDrawRenderBatchActive();
    float b[4] = {gCutB[0], gCutB[1], holeOnly ? 1e9f : gCutB[2], on ? 1.0f : 0.0f};
    SetShaderValue(gShader, gCutLocA, gCutA, SHADER_UNIFORM_VEC4);
    SetShaderValue(gShader, gCutLocB, b, SHADER_UNIFORM_VEC4);
    if (gCutLocC >= 0) SetShaderValue(gShader, gCutLocC, gCutC, SHADER_UNIFORM_VEC4);
}
static SceneLocs U, UI, US;   // обычный шейдер, шейдер копий моделей, шейдер людей
static RenderTexture2D gShadowRT;
// шаг 5.8: адреса новых параметров шейдеров (0 общий, 1 копии моделей, 2 люди)
struct FxLocs { int wet, snow, rain, timeS, surf, season, matTint, zenith, trailMap, trailRect, snowMap, snowRect, snowAmt, snowGrid, snowHole, reflMap, reflInfo; };
static FxLocs FX[3];
static int gDepthSeason[2] = {-1, -1};
// шаг 5.13: сетка объёмного снега вокруг камеры - несколько вложенных уровней, каждый следующий вчетверо грубее
static Mesh gSnowMesh = {};
static int gSnowN = 0;                // клеток по стороне уровня (0 - сетки нет, снег рисуется плоским)
static int gSnowLevels = 3;
static float gSnowCell = 0.08f;       // шаг самого подробного уровня, м
static int gSnowWant = 2;             // 0 плоский снег, 1 сетка попроще, 2 подробная
static bool gReflOn = true;           // шаг 5.13: отражения на мокром асфальте (отдельный проход рисования)
static void snowMeshSetup(int quality) {
    int n = quality >= 2 ? 160 : quality == 1 ? 96 : 0;
    gSnowCell = quality >= 2 ? 0.08f : 0.11f;
    gSnowLevels = 3;
    if (n == gSnowN) return;
    if (gSnowN) UnloadMesh(gSnowMesh);
    gSnowMesh = Mesh{};
    gSnowN = n;
    if (!n) return;
    int vn = (n + 1) * (n + 1);
    gSnowMesh.vertexCount = vn; gSnowMesh.triangleCount = n * n * 2;
    gSnowMesh.vertices = (float*)MemAlloc(vn * 3 * sizeof(float));
    gSnowMesh.texcoords = (float*)MemAlloc(vn * 2 * sizeof(float));
    gSnowMesh.indices = (unsigned short*)MemAlloc(n * n * 6 * sizeof(unsigned short));
    for (int j = 0; j <= n; j++)
        for (int i = 0; i <= n; i++) {
            int v = j * (n + 1) + i;
            gSnowMesh.vertices[v * 3] = (float)(i - n / 2); gSnowMesh.vertices[v * 3 + 1] = 0; gSnowMesh.vertices[v * 3 + 2] = (float)(j - n / 2);
            gSnowMesh.texcoords[v * 2] = 0.5f; gSnowMesh.texcoords[v * 2 + 1] = 0.5f;
        }
    int k = 0;
    for (int j = 0; j < n; j++)
        for (int i = 0; i < n; i++) {
            int a = j * (n + 1) + i, b = a + 1, c = a + n + 1, d = c + 1;
            unsigned short q[6] = {(unsigned short)a, (unsigned short)c, (unsigned short)b, (unsigned short)b, (unsigned short)c, (unsigned short)d};
            for (int m = 0; m < 6; m++) gSnowMesh.indices[k++] = q[m];
        }
    UploadMesh(&gSnowMesh, false);
}
// следы на снегу: квадрат вокруг игрока, в текстуре - насколько снег примят
static RenderTexture2D gTrailRT[2];
static int gTrailCur = 0, gTrailRes = 1024;
static float gTrailSize = 51.2f, gTrailX = 0, gTrailZ = 0;
static bool gTrailReady = false, gPrecipOn = true;
static life::In gLifeIn;
static bool gIndoor = false;          // игрок под крышей: дождь и снег рядом с камерой не рисуем
// шаг 5.56: из помещения погоду видно в окно. Если задано, осадки рисуются и под крышей, а капли внутри самого помещения пропускаются
static std::function<bool(float, float, float)> gPrecipIn;
struct ViewParams;
static void drawPrecip(const ViewParams& vp, float timeSec);
static int gShadowSize = 4096;
static bool gShadows = true;
static int gTime = 0;                 // закреплённое время суток (ключ --time, клавиша T): -1 по часам, 0 день, 1 вечер, 2 ночь
static Font gFont, gFontBold;

static void begin3D(Matrix view, Matrix proj) {
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPushMatrix();
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloatV(proj).v);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloatV(view).v);
    rlEnableDepthTest();
}
static void end3D() {
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPopMatrix();
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlDisableDepthTest();
}

static Frustum makeFrustum(Matrix m) {
    Vector4 r0 = {m.m0, m.m4, m.m8, m.m12}, r1 = {m.m1, m.m5, m.m9, m.m13}, r2 = {m.m2, m.m6, m.m10, m.m14}, r3 = {m.m3, m.m7, m.m11, m.m15};
    Frustum f;
    auto add = [](Vector4 a, Vector4 b, float s) { return Vector4{a.x + b.x * s, a.y + b.y * s, a.z + b.z * s, a.w + b.w * s}; };
    f.p[0] = add(r3, r0, 1); f.p[1] = add(r3, r0, -1);
    f.p[2] = add(r3, r1, 1); f.p[3] = add(r3, r1, -1);
    f.p[4] = add(r3, r2, 1); f.p[5] = add(r3, r2, -1);
    return f;
}
// расстояние от точки до коробки (0 - внутри)
static float boxDist(const BoundingBox& b, Vector3 p) {
    float dx = std::max(std::max(b.min.x - p.x, 0.0f), p.x - b.max.x), dy = std::max(std::max(b.min.y - p.y, 0.0f), p.y - b.max.y);
    float dz = std::max(std::max(b.min.z - p.z, 0.0f), p.z - b.max.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}
static bool boxVisible(const Frustum& f, const BoundingBox& b) {
    for (int i = 0; i < 6; i++) {
        const Vector4& p = f.p[i];
        float x = p.x >= 0 ? b.max.x : b.min.x, y = p.y >= 0 ? b.max.y : b.min.y, z = p.z >= 0 ? b.max.z : b.min.z;
        if (p.x * x + p.y * y + p.z * z + p.w < 0) return false;
    }
    return true;
}

// шаг 5.36: буфер кадра с текстурой глубины (по ней шейдер капель отличает салон автобуса от улицы за стеклом)
// шаг 5.44: raylib на ПК заказывает текстуру глубины без указания разрядности, и драйвер вправе дать 16 бит.
// Для лучей по буферу глубины (затенение, контактные тени) этого мало: на ровных стенах появляются полосы. Просим 24 бита явно.
#if !defined(PLATFORM_ANDROID)
extern "C" {
    extern void (*glad_glBindTexture)(unsigned int, unsigned int);
    extern void (*glad_glTexImage2D)(unsigned int, int, int, int, int, int, unsigned int, unsigned int, const void*);
}
static void depthTex24(unsigned int id, int w, int h) {
    if (!id || !glad_glBindTexture || !glad_glTexImage2D) return;
    glad_glBindTexture(0x0DE1, id);
    glad_glTexImage2D(0x0DE1, 0, 0x81A6 /* GL_DEPTH_COMPONENT24 */, w, h, 0, 0x1902 /* GL_DEPTH_COMPONENT */, 0x1405 /* GL_UNSIGNED_INT */, nullptr);
    glad_glBindTexture(0x0DE1, 0);
}
#else
static void depthTex24(unsigned int, int, int) {}
#endif
static RenderTexture2D loadSceneRT(int w, int h) {
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    if (t.id > 0) {
        rlEnableFramebuffer(t.id);
        t.texture.id = rlLoadTexture(nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
        t.texture.width = w; t.texture.height = h; t.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8; t.texture.mipmaps = 1;
        t.depth.id = rlLoadTextureDepth(w, h, false);
        depthTex24(t.depth.id, w, h);
        t.depth.width = w; t.depth.height = h; t.depth.format = 19; t.depth.mipmaps = 1;
        rlFramebufferAttach(t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
        rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        const bool ok = rlFramebufferComplete(t.id);
        rlDisableFramebuffer();
        if (ok) return t;
        rlUnloadTexture(t.texture.id); rlUnloadTexture(t.depth.id); rlUnloadFramebuffer(t.id);
    }
    TraceLog(LOG_WARNING, "scene FBO with depth texture failed, using renderbuffer");
    gSceneDepthTex = false;
    return LoadRenderTexture(w, h);
}

static RenderTexture2D loadShadowRT(int size) {
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    t.texture.width = size; t.texture.height = size;
    if (t.id > 0) {
        rlEnableFramebuffer(t.id);
        t.depth.id = rlLoadTextureDepth(size, size, false);
        t.depth.width = size; t.depth.height = size; t.depth.format = 19; t.depth.mipmaps = 1;
        rlFramebufferAttach(t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(t.id)) TraceLog(LOG_WARNING, "shadow FBO incomplete");
        rlDisableFramebuffer();
    }
    return t;
}

static void set3(Shader s, int loc, Vector3 v) { SetShaderValue(s, loc, &v, SHADER_UNIFORM_VEC3); }
static void set1(Shader s, int loc, float v) { SetShaderValue(s, loc, &v, SHADER_UNIFORM_FLOAT); }
static void seti(Shader s, int loc, int v) { SetShaderValue(s, loc, &v, SHADER_UNIFORM_INT); }

// что рисовать кроме города
struct SceneExtra {
    std::vector<const std::vector<DynChunk>*> dyn;
    bool world = true;        // false = только динамические меши (редактор планировки)
    bool ceiling = true;      // потолок помещения
    bool items = false;       // предметы в помещении игрока
    bool people = true;       // люди
    bool refl = false;        // шаг 5.13: проход отражения - мир без земли, зеркально
};
static RenderTexture2D gReflRT = {};
// шаг 5.20: 3D-картинка может рисоваться в уменьшенный буфер и растягиваться на экран (интерфейс остаётся чётким)
static RenderTexture2D gSceneRT = {};
static int gViewW = 0, gViewH = 0;      // размер того, куда сейчас рисуется сцена
static const float SCALE_STEPS[5] = {1.0f, 0.85f, 0.72f, 0.6f, 0.5f};
static int gScaleStep = 0;              // текущая ступень (в режиме «авто» меняется сама)
static float gScaleArg = 0;             // --scale: принудительно
static float gReflK = 0;              // сила отражения в этом кадре (0 - прохода не было)

static Matrix gLightVP;
static const std::vector<const std::vector<DynChunk>*>* gShadowDyn = nullptr;    // стены помещений тоже отбрасывают тень

static void renderShadowMap(const ViewParams& vp) {
    Vector3 L = gSky.lightDir;
    float E = vp.shadowExtent;
    float D = E * 1.6f + 150.0f;
    Vector3 C = vp.shadowFocus;
    Vector3 up = {0, 1, 0};
    Matrix view = MatrixLookAt(Vector3Add(C, Vector3Scale(L, D)), C, up);
    // привязка к сетке текселей (тени не "плывут" при движении камеры)
    Vector3 rightL = {view.m0, view.m4, view.m8}, upL = {view.m1, view.m5, view.m9};
    float texel = 2 * E / gShadowSize;
    float cx = Vector3DotProduct(C, rightL), cy = Vector3DotProduct(C, upL);
    float dx = std::floor(cx / texel) * texel - cx, dy = std::floor(cy / texel) * texel - cy;
    C = Vector3Add(C, Vector3Add(Vector3Scale(rightL, dx), Vector3Scale(upL, dy)));
    view = MatrixLookAt(Vector3Add(C, Vector3Scale(L, D)), C, up);
    float range = E * 1.6f + 90.0f;
    Matrix proj = MatrixOrtho(-E, E, -E, E, D - range, D + range);
    gLightVP = MatrixMultiply(view, proj);

    rlDrawRenderBatchActive();
    rlEnableFramebuffer(gShadowRT.id);
    rlViewport(0, 0, gShadowSize, gShadowSize);
    rlClearScreenBuffers();
    begin3D(view, proj);
    Frustum fr = makeFrustum(gLightVP);
    int lastMat = -1;
    for (const Chunk& c : gChunks) {
        if (c.layer != L_3D) continue;
        int fl = MATDEFS[c.mat].flags;
        if (fl & F_NOSHADOW) continue;
        if (!boxVisible(fr, c.bb)) continue;
        if (c.detail && boxDist(c.bb, vp.camPos) > perf::T.detailShadow) continue;
        if (c.mat != lastMat) {
            seti(gDepthShader, U.dMode, fl & F_ALPHA);
            if (fl & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
            lastMat = c.mat;
        }
        DrawMesh(c.mesh, gDepthMaterial[c.mat], MatrixIdentity());
    }
    if (gShadowDyn) {
        rlDisableBackfaceCulling();
        seti(gDepthShader, U.dMode, 0);
        for (auto* list : *gShadowDyn)
            for (const DynChunk& c : *list) {
                if (c.layer != 0 || (MATDEFS[c.mat].flags & (F_NOSHADOW | F_INTERIOR | F_BLEND))) continue;
                DrawMesh(c.mesh, gDepthMaterial[c.mat], MatrixIdentity());
            }
    }
    rlEnableBackfaceCulling();
    {   // шаг 5.8: облетевшие листья тени не дают
        float none[4] = {0, 0, 0, 0};
        SetShaderValue(gDepthShader, gDepthSeason[0], none, SHADER_UNIFORM_VEC4);
        SetShaderValue(gDepthShaderInst, gDepthSeason[1], gFx.season, SHADER_UNIFORM_VEC4);
    }
    if (gModels) mdl::drawShadow(vp.shadowFocus, E, vp.camPos);
    if (gPeopleOk && gPeople && !gPeople->empty()) {
        rlDrawRenderBatchActive();
        ppl::drawShadow(*gPeople, vp.shadowFocus, E);
    }
    end3D();
    rlDisableFramebuffer();
    rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
}

// ---- шаг 5.28: море
static Shader gWaterShader;
static Mesh gWaterMesh;
static Material gWaterMat;
static bool gWaterOk = false;
static float gSeaOrg[2] = {0, 0};
static struct { int camPos, org, time, sea, hrect, wv, ws, sunDir, sunCol, skyCol, zenith, horizon, fogCol, fogDensity, exposure, viewFar; } UW;
static const float ISL_MAP[4] = {-440.0f, -300.0f, 640.0f, 300.0f};
static void waterInit() {
    gWaterShader = LoadShaderFromMemory(VS_WATER, FS_WATER);
    if (!gWaterShader.id) return;
    const Shader& S = gWaterShader;
    UW.camPos = GetShaderLocation(S, "camPos"); UW.org = GetShaderLocation(S, "org"); UW.time = GetShaderLocation(S, "time"); UW.sea = GetShaderLocation(S, "sea");
    UW.hrect = GetShaderLocation(S, "hrect"); UW.wv = GetShaderLocation(S, "wv"); UW.ws = GetShaderLocation(S, "ws");
    UW.sunDir = GetShaderLocation(S, "sunDir"); UW.sunCol = GetShaderLocation(S, "sunCol"); UW.skyCol = GetShaderLocation(S, "skyCol");
    UW.zenith = GetShaderLocation(S, "zenith"); UW.horizon = GetShaderLocation(S, "horizon"); UW.fogCol = GetShaderLocation(S, "fogCol");
    UW.fogDensity = GetShaderLocation(S, "fogDensity"); UW.exposure = GetShaderLocation(S, "exposure"); UW.viewFar = GetShaderLocation(S, "viewFar");
    const int NR = 200, NA = 224;
    Mesh m = {};
    m.vertexCount = (NR + 1) * NA; m.triangleCount = NR * NA * 2;
    m.vertices = (float*)MemAlloc(m.vertexCount * 3 * sizeof(float));
    m.indices = (unsigned short*)MemAlloc(m.triangleCount * 3 * sizeof(unsigned short));
    for (int i = 0; i <= NR; i++) {
        float r = 3.0f * (std::exp((float)i / NR * std::log(1067.7f)) - 1.0f);        // 0 ... 3200 м, у камеры ячейки по 10 см (шаг = 0.035 * (r + 3))
        for (int a = 0; a < NA; a++) { float* v = &m.vertices[(i * NA + a) * 3]; v[0] = std::cos(a * 2 * PI / NA) * r; v[1] = 0; v[2] = std::sin(a * 2 * PI / NA) * r; }
    }
    int k = 0;
    for (int i = 0; i < NR; i++)
        for (int a = 0; a < NA; a++) {
            unsigned short p00 = (unsigned short)(i * NA + a), p01 = (unsigned short)(i * NA + (a + 1) % NA), p10 = (unsigned short)(p00 + NA), p11 = (unsigned short)(p01 + NA);
            m.indices[k++] = p00; m.indices[k++] = p10; m.indices[k++] = p11; m.indices[k++] = p00; m.indices[k++] = p11; m.indices[k++] = p01;
        }
    UploadMesh(&m, false);
    gWaterMesh = m;
    std::vector<unsigned char> px;
    const int TW = 540, TH = 300;
    isl::heightMap(TW, TH, ISL_MAP[0], ISL_MAP[1], ISL_MAP[2], ISL_MAP[3], px);
    Image im = {px.data(), TW, TH, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    Texture2D t = LoadTextureFromImage(im);
    SetTextureFilter(t, TEXTURE_FILTER_BILINEAR); SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    gWaterMat = LoadMaterialDefault();
    gWaterMat.shader = gWaterShader;
    gWaterMat.maps[MATERIAL_MAP_DIFFUSE].texture = t;
    float wv[20], ws[20];
    for (int i = 0; i < isl::NWAVE; i++) {
        const isl::Wave& w = isl::WAVES[i];
        float kk = 2 * PI / w.len;
        wv[i * 4] = w.dx; wv[i * 4 + 1] = w.dz; wv[i * 4 + 2] = kk; wv[i * 4 + 3] = w.amp;
        ws[i * 4] = std::sqrt(9.81f * kk); ws[i * 4 + 1] = i * 1.7f; ws[i * 4 + 2] = ws[i * 4 + 3] = 0;
    }
    SetShaderValueV(S, UW.wv, wv, SHADER_UNIFORM_VEC4, isl::NWAVE);
    SetShaderValueV(S, UW.ws, ws, SHADER_UNIFORM_VEC4, isl::NWAVE);
    float hr[4] = {ISL_MAP[0], ISL_MAP[1], 1.0f / (ISL_MAP[2] - ISL_MAP[0]), 1.0f / (ISL_MAP[3] - ISL_MAP[1])};
    SetShaderValue(S, UW.hrect, hr, SHADER_UNIFORM_VEC4);
    float org[2] = {isl::IX, isl::IZ};
    SetShaderValue(S, UW.org, org, SHADER_UNIFORM_VEC2);
    gSeaOrg[0] = org[0]; gSeaOrg[1] = org[1];
    set1(S, UW.sea, isl::SEA);
    gWaterOk = true;
}
// шаг 5.30: миникарта Берлина (1,29 м на точку) и общий номер «дальней» зоны: 0 Самара, 1 острова, 2 Берлин
static const float BER_MAP[4] = {-640.0f, -560.0f, 680.0f, 760.0f};
static Texture2D gBerMini;
static void berlinMiniInit() {
    if (!ber::layout().ok) return;
    const int TW = 1024, TH = 1024;
    std::vector<Color> px;
    ber::miniImage(TW, TH, BER_MAP[0], BER_MAP[1], BER_MAP[2], BER_MAP[3], px);
    Image im = GenImageColor(TW, TH, BLACK);
    memcpy(im.data, px.data(), (size_t)TW * TH * 4);
    gBerMini = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(gBerMini, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gBerMini, TEXTURE_WRAP_CLAMP);
}
// шаг 5.32: миникарта Пекина (2,2 м на точку); zoneId: 0 Самара, 1 острова, 2 Берлин, 3 Пекин
static const float BJ_MAP[4] = {-1100.0f, -1300.0f, 1180.0f, 980.0f};
static Texture2D gBjMini;
static void beijingMiniInit() {
    if (!bj::layout().ok) return;
    const int TW = 1024, TH = 1024;
    std::vector<Color> px;
    bj::miniImage(TW, TH, BJ_MAP[0], BJ_MAP[1], BJ_MAP[2], BJ_MAP[3], px);
    Image im = GenImageColor(TW, TH, BLACK);
    memcpy(im.data, px.data(), (size_t)TW * TH * 4);
    gBjMini = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(gBjMini, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gBjMini, TEXTURE_WRAP_CLAMP);
}
static int gSnowPressed = 0;           // шаг 5.54: сколько раз колёса умяли снег на карте (для проверки)
static float gFarClip = 6000.0f;      // шаг 5.70: дальняя плоскость камеры игрока, м
static bool gInSwiss = false;          // шаг 5.45: камера в Швейцарии
// шаг 5.45: карта неровностей земли. Считается при запуске (файла в ресурсах нет): повторяющийся шум из трёх масштабов -
// пологие бугры, отдельные ямы, мелкие кочки. В текстуре: R, G - уклон по двум осям, B - высота.
static Texture2D gReliefTex;
static Texture2D gGroundTex;     // шаг 5.50: рисунок земли Швейцарии (assets/textures/swiss_ground.jpg)
static Texture2D gRockTex;       // шаг 5.49: скала гор (assets/textures/swiss_rock.jpg)
static bool gReliefOn = true;
// шаг 5.65: «как было» (ключ --oldlook, клавиша F9). Запоминает нынешние ключи и выключает всё, что добавили шаги графики;
// второй вызов возвращает как было настроено
static void setOldLook(bool on) {
    static int sFx = -1, sVol = -1, sFilm = -1; static float sWear = -1.0f; static bool sPom = true, sRel = true;
    if (on == gOldLook) return;
    if (on) {
        sFx = gFxArg; sVol = gVolArg; sFilm = gFilmArg; sWear = gWearArg; sPom = gPomArg; sRel = gReliefOn;
        gFxArg = 0; gVolArg = 0; gPomArg = false; gPomOn = false; gReliefOn = false; gWearArg = 0.0f; gFilmArg = 0;
    } else { gFxArg = sFx; gVolArg = sVol; gFilmArg = sFilm; gWearArg = sWear; gPomArg = sPom; gReliefOn = sRel; }
    gOldLook = on;
}
static void reliefInit() {
    const int N = 1024;
    auto hsh = [](int x, int y, int s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f; };
    auto pn = [&](float x, float y, int P, int s) {              // шум с периодом P клеток на всю текстуру
        const float gx = x * P, gy = y * P; const int xi = (int)std::floor(gx), yi = (int)std::floor(gy);
        float tx = gx - xi, ty = gy - yi; tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
        const int x0 = ((xi % P) + P) % P, y0 = ((yi % P) + P) % P, x1 = (x0 + 1) % P, y1 = (y0 + 1) % P;
        const float a = hsh(x0, y0, s), b = hsh(x1, y0, s), c = hsh(x0, y1, s), d = hsh(x1, y1, s);
        return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
    };
    std::vector<float> H((size_t)N * N);
    float lo = 1e9f, hi = -1e9f;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        const float x = (i + 0.5f) / N, y = (j + 0.5f) / N;
        float h = 0.50f * (pn(x, y, 5, 1) * 0.62f + pn(x, y, 11, 2) * 0.38f);                 // пологие бугры
        const float pit = pn(x, y, 7, 3) * 0.7f + pn(x, y, 17, 4) * 0.3f;
        h -= 0.30f * std::clamp((pit - 0.60f) / 0.22f, 0.0f, 1.0f);                             // отдельные ямы
        h += 0.20f * (pn(x, y, 37, 5) * 0.6f + pn(x, y, 83, 6) * 0.4f);                      // кочки
        h += 0.07f * (pn(x, y, 211, 7) * 0.6f + pn(x, y, 419, 8) * 0.4f);                    // зерно
        H[(size_t)j * N + i] = h; lo = std::min(lo, h); hi = std::max(hi, h);
    }
    std::vector<float> gx((size_t)N * N), gy((size_t)N * N);
    double sum = 0;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
        const float a = H[(size_t)j * N + (i + 1) % N] - H[(size_t)j * N + (i + N - 1) % N], b = H[(size_t)((j + 1) % N) * N + i] - H[(size_t)((j + N - 1) % N) * N + i];
        gx[(size_t)j * N + i] = a; gy[(size_t)j * N + i] = b; sum += (double)a * a + (double)b * b;
    }
    const float k = 0.30f / std::max(1e-6f, (float)std::sqrt(sum / ((double)N * N)));          // средний уклон приводится к 0,3
    Image im = GenImageColor(N, N, BLACK);
    Color* px = (Color*)im.data;
    for (size_t q = 0; q < (size_t)N * N; q++) {
        px[q].r = (unsigned char)std::clamp(127.5f + 127.5f * gx[q] * k, 0.0f, 255.0f);
        px[q].g = (unsigned char)std::clamp(127.5f + 127.5f * gy[q] * k, 0.0f, 255.0f);
        px[q].b = (unsigned char)std::clamp(255.0f * (H[q] - lo) / (hi - lo), 0.0f, 255.0f);
        px[q].a = 255;
    }
    gReliefTex = LoadTextureFromImage(im);
    UnloadImage(im);
    GenTextureMipmaps(&gReliefTex);
    SetTextureFilter(gReliefTex, TEXTURE_FILTER_TRILINEAR); SetTextureWrap(gReliefTex, TEXTURE_WRAP_REPEAT);
}
static const float SW_MAP[4] = {-520.0f, -470.0f, 520.0f, 570.0f};      // шаг 5.45: миникарта Швейцарии (2 м на точку)
static Texture2D gSwMini;
static void swissMiniInit() {
    const int TW = 520, TH = 520;
    std::vector<Color> px;
    sw::miniImage(TW, TH, SW_MAP[0], SW_MAP[1], SW_MAP[2], SW_MAP[3], px);
    Image im = GenImageColor(TW, TH, BLACK);
    memcpy(im.data, px.data(), (size_t)TW * TH * 4);
    gSwMini = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(gSwMini, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gSwMini, TEXTURE_WRAP_CLAMP);
}
static inline int zoneId(float x, float z) { return cq::zone(x, z) ? 5 : sw::zone(x, z) ? 4 : bj::zone(x, z) ? 3 : isl::zone(x, z) ? 1 : ber::zone(x, z) ? 2 : 0; }
// миникарта островов: суша, мели, дорожки, полоса, дома (2 м на точку, тот же прямоугольник, что у карты дна)
static Texture2D gIslMini;
static void islandMiniInit() {
    const int TW = 540, TH = 300;
    const isl::Layout& L = isl::layout();
    Image im = GenImageColor(TW, TH, {30, 96, 150, 255});
    Color* px = (Color*)im.data;
    auto U = [&](int i) { return ISL_MAP[0] + (i + 0.5f) * (ISL_MAP[2] - ISL_MAP[0]) / TW; };
    auto V = [&](int j) { return ISL_MAP[1] + (j + 0.5f) * (ISL_MAP[3] - ISL_MAP[1]) / TH; };
    for (int j = 0; j < TH; j++)
        for (int i = 0; i < TW; i++) {
            float u = U(i), v = V(j), g = isl::ground(u, v), sh = isl::shore(u, v);
            Color c;
            if (g > -0.45f) c = sh > 22.0f ? Color{112, 168, 84, 255} : Color{238, 224, 184, 255};
            else { float k = std::clamp((-0.5f - g) / 5.0f, 0.0f, 1.0f); c = {(unsigned char)(96 - 66 * k), (unsigned char)(206 - 110 * k), (unsigned char)(210 - 60 * k), 255}; }
            px[j * TW + i] = c;
        }
    auto rect = [&](float u0, float v0, float u1, float v1, Color c) {
        for (int j = 0; j < TH; j++) for (int i = 0; i < TW; i++) { float u = U(i), v = V(j); if (u >= u0 && u <= u1 && v >= v0 && v <= v1) px[j * TW + i] = c; }
    };
    auto obox = [&](float cu, float cv, float ang, float hd, float hw, Color c) {
        float fx = std::cos(ang), fz = std::sin(ang);
        for (int j = 0; j < TH; j++) for (int i = 0; i < TW; i++) { float du = U(i) - cu, dv = V(j) - cv; if (std::fabs(du * fx + dv * fz) <= hd + 0.8f && std::fabs(-du * fz + dv * fx) <= hw + 0.8f) px[j * TW + i] = c; }
    };
    rect(isl::RW_U0, isl::RW_V - isl::RW_HW, isl::RW_U1, isl::RW_V + isl::RW_HW, {120, 122, 128, 255});
    rect(isl::AP_U0, isl::AP_V0, isl::AP_U1, isl::AP_V1, {150, 150, 150, 255});
    for (const isl::Path& p : L.paths)
        for (size_t s = 0; s + 1 < p.pts.size(); s++) {
            V2 a = p.pts[s], b = p.pts[s + 1];
            float len = std::hypot(b.x - a.x, b.z - a.z), hw = std::max(1.3f, p.w * 0.5f);
            if (len < 0.01f) continue;
            for (int j = 0; j < TH; j++) for (int i = 0; i < TW; i++) {
                float du = U(i) - a.x, dv = V(j) - a.z, t = std::clamp((du * (b.x - a.x) + dv * (b.z - a.z)) / (len * len), 0.0f, 1.0f);
                if (std::hypot(du - (b.x - a.x) * t, dv - (b.z - a.z) * t) <= hw) px[j * TW + i] = p.kind == 1 ? Color{150, 108, 66, 255} : Color{222, 200, 170, 255};
            }
        }
    const Color roof = {214, 110, 70, 255}, shopC = {246, 190, 60, 255};
    rect(isl::TERM_U - isl::TERM_HU, isl::TERM_V - isl::TERM_HV, isl::TERM_U + isl::TERM_HU, isl::TERM_V + isl::TERM_HV, roof);
    for (const isl::ShopDef& sd : isl::SHOPS) rect(sd.u0 - 0.8f, sd.v0 - 0.8f, sd.u1 + 0.8f, sd.v1 + 0.8f, shopC);
    for (const isl::Villa& h : L.villas) obox(h.u, h.v, h.ang, h.hd, h.hw, roof);
    obox(L.hotelU, L.hotelV, L.hotelAng, L.hotelHD, L.hotelHW, roof);
    for (const isl::Bld& bb : L.blds) obox(bb.u, bb.v, bb.ang, bb.hd, bb.hw, bb.kind == isl::BK_HANGAR ? Color{176, 184, 192, 255} : roof);      // шаг 5.29
    gIslMini = LoadTextureFromImage(im);
    UnloadImage(im);
    SetTextureFilter(gIslMini, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gIslMini, TEXTURE_WRAP_CLAMP);
}
// шаг 5.47: на островах погода теперь настоящая - облака, дождь, гроза, туман, ветер. Только снега в тропиках не бывает:
// снегопад там идёт дождём, снег не лежит, стёкла не мёрзнут, зелень круглый год свежая
static void islandEnv() {
    gFx.rain = std::min(1.0f, gFx.rain + gFx.snowfall * 0.85f); gFx.snowfall = 0; gFx.snow = 0;
    gFx.wet = std::max(gFx.wet, gFx.rain * 0.9f);
    gFx.grass = {1, 1, 1};
    gFx.season[0] = gFx.season[1] = gFx.season[2] = 0; gFx.season[3] = 1;
    gFrost = 0;
}

// основной проход. Вызывать внутри BeginDrawing()/BeginTextureMode().
static void renderScene(const ViewParams& vp, float timeSec, const SceneExtra& ex = SceneExtra()) {
    // шаг 5.58: под водой у островов - свой свет: синяя толща вместо неба и дымки, видимость метров шестьдесят,
    // с глубиной темнеет, красный цвет гаснет первым
    env::Sky Tu = gSky;
    const bool under = ex.world && !ex.refl && isl::underwater(vp.camPos, timeSec);
    if (under) {
        const float dep = isl::SEA - vp.camPos.y, k = 0.30f + 0.70f * std::exp(-dep * 0.07f);
        const float day = std::clamp((gSky.horizon.x * 0.3f + gSky.horizon.y * 0.59f + gSky.horizon.z * 0.11f) / 0.62f, 0.06f, 1.0f);
        Tu.horizon = {0.035f * day * k, 0.33f * day * k, 0.47f * day * k};
        Tu.zenith = {0.10f * day * k, 0.52f * day * k, 0.62f * day * k};
        Tu.cloudCol = Tu.horizon; Tu.disk = 0; Tu.rainbow = 0; Tu.glow = {0, 0, 0}; Tu.antiK = 0;
        Tu.fogDensity = 0.021f;
        Tu.sunCol = {gSky.sunCol.x * 0.42f * k, gSky.sunCol.y * 0.86f * k, gSky.sunCol.z * k};
        Tu.skyCol = {gSky.skyCol.x * 0.50f * k, gSky.skyCol.y * 0.95f * k, gSky.skyCol.z * 1.10f * k};
    }
    const env::Sky& T = Tu;
    Vector3 L = T.lightDir;
    Matrix VP = MatrixMultiply(vp.view, vp.proj);
    Frustum fr = makeFrustum(VP);

    begin3D(vp.view, vp.proj);

    // --- небо
    rlDisableDepthTest(); rlDisableDepthMask(); rlDisableBackfaceCulling();
    set3(gSkyShader, U.sSunDir, T.sunDir);
    set3(gSkyShader, U.sSunCol, Vector3Scale(T.sunCol, T.disk));
    set1(gSkyShader, GetShaderLocation(gSkyShader, "cover"), under ? 0.0f : gFx.cover);
    set1(gSkyShader, GetShaderLocation(gSkyShader, "cloudQ"), ex.refl ? 0.0f : (float)gCloudQ);
    set3(gSkyShader, GetShaderLocation(gSkyShader, "camPos"), vp.camPos);
    set1(gSkyShader, GetShaderLocation(gSkyShader, "fogK"), std::min(1.0f, gFx.fog * 0.95f + gFx.rain * 0.22f + gFx.snowfall * 0.30f));
    set3(gSkyShader, GetShaderLocation(gSkyShader, "bolt"), gFx.bolt);
    set1(gSkyShader, GetShaderLocation(gSkyShader, "moonPh"), std::clamp(std::fmod(env::S.yearDay / 29.5f + 0.31f, 1.0f), 0.14f, 0.86f));
    set3(gSkyShader, U.sZenith, T.zenith); set3(gSkyShader, U.sHorizon, T.horizon); set3(gSkyShader, U.sCloud, T.cloudCol);
    set1(gSkyShader, U.sTime, timeSec); set1(gSkyShader, U.sNight, T.night);
    {   // шаг 5.42: заря и радуга
        static int lg = -2, la, ls, lr;
        if (lg == -2) { lg = GetShaderLocation(gSkyShader, "glow"); la = GetShaderLocation(gSkyShader, "anti"); ls = GetShaderLocation(gSkyShader, "sunTrue"); lr = GetShaderLocation(gSkyShader, "rainbowK"); }
        const float lh = (T.horizon.x * 0.3f + T.horizon.y * 0.59f + T.horizon.z * 0.11f) * 1.25f;
        float a4[4] = {T.anti.x * lh, T.anti.y * lh, T.anti.z * lh, T.antiK};
        set3(gSkyShader, lg, T.glow); set3(gSkyShader, ls, T.trueSun);
        SetShaderValue(gSkyShader, la, a4, SHADER_UNIFORM_VEC4);
        set1(gSkyShader, lr, ex.refl ? 0.0f : T.rainbow);
    }
    if (vp.fog && ex.world) DrawMesh(gSkyMesh, gSkyMaterial, MatrixTranslate(vp.camPos.x, vp.camPos.y, vp.camPos.z));
    rlDrawRenderBatchActive();
    rlEnableDepthMask(); rlEnableDepthTest(); rlEnableBackfaceCulling();

    // --- общие параметры (для обоих шейдеров)
    bool sh = vp.shadows && gShadows;
    for (int k = 0; k < 3; k++) {
        Shader S = k == 2 ? gShaderSkin : k ? gShaderInst : gShader;
        const SceneLocs& Q = k == 2 ? US : k ? UI : U;
        if (k == 1 && !gModels) continue;
        if (k == 2 && !gPeopleOk) continue;
        SetShaderValueMatrix(S, Q.lightVP, gLightVP);
        set1(S, Q.normalOffset, sh ? (2 * vp.shadowExtent / gShadowSize) * 1.6f : 0.0f);
        set3(S, Q.sunDir, L); set3(S, Q.sunCol, T.sunCol); set3(S, Q.skyCol, T.skyCol); set3(S, Q.gndCol, T.gndCol);
        set3(S, Q.fogCol, T.horizon); set3(S, Q.camPos, vp.camPos);
        set3(S, Q.intLight, {1.75f, 1.70f, 1.62f});
        {   // шаг 5.43: лампы и окна квартиры
            static int RL[3][6] = {{-2}, {-2}, {-2}};
            if (RL[k][0] == -2) { const char* nm[6] = {"rlN", "rlLamp", "rlCol", "rlBox", "rlO", "rlU"}; for (int q = 0; q < 6; q++) RL[k][q] = GetShaderLocation(S, nm[q]); }
            static hall::RoomLights rl;
            if (k == 0) { rl.n = 0; hall::roomLights(rl, T.night, timeSec); }
            seti(S, RL[k][0], rl.n);
            if (rl.n > 0) {
                SetShaderValueV(S, RL[k][1], rl.lamp, SHADER_UNIFORM_VEC4, 16);
                SetShaderValueV(S, RL[k][2], rl.col, SHADER_UNIFORM_VEC4, 16);
                SetShaderValueV(S, RL[k][3], rl.box, SHADER_UNIFORM_VEC4, 6);
                SetShaderValue(S, RL[k][4], rl.o, SHADER_UNIFORM_VEC4);
                SetShaderValue(S, RL[k][5], rl.u, SHADER_UNIFORM_VEC4);
            }
        }
        set1(S, Q.fogDensity, vp.fog ? T.fogDensity : 0.0f);
        set1(S, Q.shadowOn, sh ? 1.0f : 0.0f);
        set1(S, Q.shadowTexel, 1.0f / gShadowSize);
        set1(S, Q.night, T.night); set1(S, Q.emissiveK, T.emissiveK); set1(S, Q.exposure, T.exposure);
        // шаг 5.8: погода. Людям снег и сырость не нужны; времена года - только листве моделей (ёлки в общем шейдере остаются зелёными)
        bool out = ex.world;
        set1(S, FX[k].wet, out && k != 2 ? gFx.wet : 0.0f); set1(S, FX[k].snow, out && k != 2 ? gFx.snow : 0.0f);
        set1(S, FX[k].rain, gFx.rain); set1(S, FX[k].timeS, timeSec); seti(S, FX[k].surf, 0);
        { static int locD[3] = {-2, -2, -2}; if (locD[k] == -2) locD[k] = GetShaderLocation(S, "detailK");
          set1(S, locD[k], k != 2 && !ex.refl && gFxOn() ? 1.0f : 0.0f); }
        { static int locFrost[3] = {-2, -2, -2}; if (locFrost[k] == -2) locFrost[k] = GetShaderLocation(S, "frost");
          set1(S, locFrost[k], out ? gFrost : 0.0f); }
        { static int locQ[3] = {-2, -2, -2}; if (locQ[k] == -2) locQ[k] = GetShaderLocation(S, "shQ");
          seti(S, locQ[k], perf::T.shaderQ);
          static int locOld[3] = {-2, -2, -2}; if (locOld[k] == -2) locOld[k] = GetShaderLocation(S, "oldLook");
          set1(S, locOld[k], gOldLook ? 1.0f : 0.0f);
          static int locLeaf[3] = {-2, -2, -2}; if (locLeaf[k] == -2) locLeaf[k] = GetShaderLocation(S, "leafFall");
          // шаг 5.65: листья лежат, когда кроны желтеют и облетают; к зиме буреют. В помещениях и там, где времён года нет, season = 0
          { const float lf[2] = {std::max(gFx.season[0] * 0.7f, gFx.season[1]), std::clamp((gFx.season[1] - 0.6f) / 0.4f, 0.0f, 1.0f)};
            SetShaderValue(S, locLeaf[k], lf, SHADER_UNIFORM_VEC2); }
          static int locVF[3] = {-2, -2, -2}; if (locVF[k] == -2) locVF[k] = GetShaderLocation(S, "viewFar");
          set1(S, locVF[k], perf::viewFarNow < 1e8f ? perf::viewFarNow : 0.0f); }
        set3(S, FX[k].matTint, {1, 1, 1}); set3(S, FX[k].zenith, T.zenith);
        float noSeason[4] = {0, 0, 0, 0};
        SetShaderValue(S, FX[k].season, k == 1 ? gFx.season : noSeason, SHADER_UNIFORM_VEC4);
        float tr[4] = {gTrailX, gTrailZ, gFx.trail && out && k == 0 ? 1.0f / gTrailSize : 0.0f, 1.0f / (float)gTrailRes};
        SetShaderValue(S, FX[k].trailRect, tr, SHADER_UNIFORM_VEC4);
        if (k == 0) {                   // шаг 5.13: карта снега
            float sr[4] = {0, 0, 1, 1};
            if (snow::ready()) snow::rect(sr);
            float sn = out ? gFx.snow : 0.0f;
            float far = gSnowN ? gSnowN * 0.5f * gSnowCell * 16.0f : 0.0f;
            float sa[4] = {snow::DEPTH * sn, snow::PILE * std::min(1.0f, sn * 2.5f), far, (snow::ready() ? snow::cell() : 0.5f) * (gSnowWant >= 2 ? 1.0f : -1.0f)};      // знак: сглаживать ли карту (4 выборки)
            SetShaderValue(S, FX[k].snowRect, sr, SHADER_UNIFORM_VEC4);
            SetShaderValue(S, FX[k].snowAmt, sa, SHADER_UNIFORM_VEC4);
            float ri[4] = {1.0f / std::max(1, gViewW > 0 ? gViewW : GetRenderWidth()), 1.0f / std::max(1, gViewH > 0 ? gViewH : GetRenderHeight()), ex.refl ? 0.0f : gReflK,
                           out ? std::clamp(gFx.snowfall * (0.45f + std::fabs(gFx.wind)) * 1.3f, 0.0f, 1.0f) * (gFx.snow > 0.2f ? 1.0f : 0.0f) : 0.0f};
            SetShaderValue(S, FX[k].reflInfo, ri, SHADER_UNIFORM_VEC4);
        }
        rlEnableShader(S.id);
        {   // шаг 5.45: карта неровностей земли
            static int locRM[3] = {-2, -2, -2}, locRK[3] = {-2, -2, -2};
            if (locRM[k] == -2) { locRM[k] = GetShaderLocation(S, "reliefMap"); locRK[k] = GetShaderLocation(S, "reliefK"); }
            int es = 14;
            rlActiveTextureSlot(es);
            if (gReliefTex.id) rlEnableTexture(gReliefTex.id); else rlDisableTexture();
            rlSetUniform(locRM[k], &es, SHADER_UNIFORM_INT, 1);
            float rk = (gReliefTex.id && gReliefOn && !ex.refl && k != 2 && ex.world) ? 1.0f : 0.0f;
            rlSetUniform(locRK[k], &rk, SHADER_UNIFORM_FLOAT, 1);
        }
        {   // шаг 5.49: текстура скалы для гор
            static int locRock[3] = {-2, -2, -2};
            if (locRock[k] == -2) locRock[k] = GetShaderLocation(S, "rockMap");
            int rs9 = 9;
            rlActiveTextureSlot(rs9);
            if (gRockTex.id) rlEnableTexture(gRockTex.id); else rlDisableTexture();
            rlSetUniform(locRock[k], &rs9, SHADER_UNIFORM_INT, 1);
            static int locPom[3] = {-2, -2, -2};                    // шаг 5.51: карта высот рельефных текстур
            if (locPom[k] == -2) locPom[k] = GetShaderLocation(S, "pomMap");
            static int locPbr[3] = {-2, -2, -2};                    // шаг 5.54: высоты асфальта и кирпича
            if (locPbr[k] == -2) locPbr[k] = GetShaderLocation(S, "pomMap2");
            if (locPbr[k] >= 0) {
                int ps4 = 4;
                rlActiveTextureSlot(ps4);
                if (gPbrTex.id) rlEnableTexture(gPbrTex.id); else rlDisableTexture();
                rlSetUniform(locPbr[k], &ps4, SHADER_UNIFORM_INT, 1);
            }
            int ps7 = 7;
            rlActiveTextureSlot(ps7);
            if (gPomTex.id) rlEnableTexture(gPomTex.id); else rlDisableTexture();
            rlSetUniform(locPom[k], &ps7, SHADER_UNIFORM_INT, 1);
            static int locTerr[3] = {-2, -2, -2}, locTerrR[3] = {-2, -2, -2};      // шаг 5.52: карта гор
            if (locTerr[k] == -2) { locTerr[k] = GetShaderLocation(S, "terrMap"); locTerrR[k] = GetShaderLocation(S, "terrRect"); }
            int ts15 = 15;
            rlActiveTextureSlot(ts15);
            if (gTerrTex.id) rlEnableTexture(gTerrTex.id); else rlDisableTexture();
            rlSetUniform(locTerr[k], &ts15, SHADER_UNIFORM_INT, 1);
            const float trc[4] = {sw::TU0, sw::TV0, gTerrTex.id ? 1.0f / (sw::TU1 - sw::TU0) : 0.0f, 1.0f / (sw::TV1 - sw::TV0)};
            rlSetUniform(locTerrR[k], trc, SHADER_UNIFORM_VEC4, 1);
            { static int locSki[3] = {-2, -2, -2}; if (locSki[k] == -2) locSki[k] = GetShaderLocation(S, "skiZone"); float sz[4]; sw::skiZone(sz); rlSetUniform(locSki[k], sz, SHADER_UNIFORM_VEC4, 1); }
            static int locEnv[3] = {-2, -2, -2}, locEnvOn[3] = {-2, -2, -2};      // шаг 5.53: панорама неба для отражений
            if (locEnv[k] == -2) { locEnv[k] = GetShaderLocation(S, "envMap"); locEnvOn[k] = GetShaderLocation(S, "envOn"); }
            int es6 = 6;
            rlActiveTextureSlot(es6);
            if (gEnvTex.id) rlEnableTexture(gEnvTex.id); else rlDisableTexture();
            rlSetUniform(locEnv[k], &es6, SHADER_UNIFORM_INT, 1);
            const float eon = (gEnvTex.id && k != 2 && !gOldLook) ? 1.0f : 0.0f;
            rlSetUniform(locEnvOn[k], &eon, SHADER_UNIFORM_FLOAT, 1);
            static int locGnd[3] = {-2, -2, -2};                    // шаг 5.50: рисунок земли
            if (locGnd[k] == -2) locGnd[k] = GetShaderLocation(S, "groundMap");
            int gs8 = 8;
            rlActiveTextureSlot(gs8);
            if (gGroundTex.id) rlEnableTexture(gGroundTex.id); else rlDisableTexture();
            rlSetUniform(locGnd[k], &gs8, SHADER_UNIFORM_INT, 1);
        }
        {   static int locSH[3] = {-2, -2, -2}, locSHOn[3] = {-2, -2, -2};      // шаг 5.54: высота земли под снегом
            if (locSH[k] == -2) { locSH[k] = GetShaderLocation(S, "snowHgt"); locSHOn[k] = GetShaderLocation(S, "snowHgtOn"); }
            const Texture2D ht = snow::ready() ? snow::hgtTex() : Texture2D{};
            int hs5 = 5;
            if (locSH[k] >= 0) {
                rlActiveTextureSlot(hs5);
                if (ht.id) rlEnableTexture(ht.id); else rlDisableTexture();
                rlSetUniform(locSH[k], &hs5, SHADER_UNIFORM_INT, 1);
            }
            const float hon = ht.id ? 1.0f : 0.0f;
            rlSetUniform(locSHOn[k], &hon, SHADER_UNIFORM_FLOAT, 1);
        }
        if (k == 0) {
            int ts = 11;
            rlActiveTextureSlot(ts);
            rlEnableTexture(gTrailRT[gTrailCur].texture.id);
            rlSetUniform(FX[k].trailMap, &ts, SHADER_UNIFORM_INT, 1);
            if (snow::ready()) {
                int ss = 12;
                rlActiveTextureSlot(ss);
                rlEnableTexture(snow::tex().id);
                rlSetUniform(FX[k].snowMap, &ss, SHADER_UNIFORM_INT, 1);
            }
            int rs = 13;
            rlActiveTextureSlot(rs);
            if (!ex.refl && gReflK > 0 && gReflRT.id) rlEnableTexture(gReflRT.texture.id); else rlDisableTexture();
            rlSetUniform(FX[k].reflMap, &rs, SHADER_UNIFORM_INT, 1);
        }
        int slot = 10;
        rlActiveTextureSlot(slot);
        rlEnableTexture(gShadowRT.depth.id);
        rlSetUniform(Q.shadowMap, &slot, SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
    }
    rlEnableShader(gShader.id);

    const bool viewLim = perf::viewFarNow < 1e8f;
    int lastMat = -1, lastLayer = -1;
    auto useMat = [&](int m) {
        if (m == lastMat) return;
        lastMat = m;
        int fl = MATDEFS[m].flags;
        seti(gShader, U.mode, fl);
        if (fl & F_WINDOWS) seti(gShader, U.roomSet, roomSetFor(m));
        set1(gShader, U.avgLum, gAvgLum[m]);
        {   // шаг 5.51: рельефные текстуры - кладка из дикого камня, брусчатка, плитка
            static int locPS = -2; if (locPS == -2) locPS = GetShaderLocation(gShader, "pomSel");
            float ps[2] = {0.0f, 0.0f};
            if (gPomOn && gPomTex.id) {
                if (m == M_SW_STONE) { ps[0] = 1.0f; ps[1] = 0.075f; }
                else if (m == M_ROCK) { ps[0] = 9.0f; ps[1] = 0.11f; }      // шаг 5.57: камень - рельеф по рисунку самой текстуры, вчетверо сильнее обычного
                else if (m == M_PAVERS) { ps[0] = 2.0f; ps[1] = 0.035f; }
                else if (m == M_PAVING) { ps[0] = 3.0f; ps[1] = 0.028f; }
                else if (gPbrTex.id && (m == M_ASPHALT || m == M_ASPHALT_YARD)) { ps[0] = 4.0f; ps[1] = 0.009f; }      // шаг 5.54
                else if (gPbrTex.id && m == M_BRICK_RED) { ps[0] = 5.0f; ps[1] = 0.050f; }
                else if (gPbrTex.id && m == M_BRICK_WHITE) { ps[0] = 6.0f; ps[1] = 0.050f; }
                else if (gPbrTex.id && m == M_FAC_BRICK_RED) { ps[0] = 7.0f; ps[1] = 0.050f; }
                else if (gPbrTex.id && m == M_FAC_BRICK_WHITE) { ps[0] = 8.0f; ps[1] = 0.050f; }
            }
            SetShaderValue(gShader, locPS, ps, SHADER_UNIFORM_VEC2);
        }
        {   // шаг 5.64: следы времени
            static int locW = -2; if (locW == -2) locW = GetShaderLocation(gShader, "wear");
            float w[4] = {0, ex.world ? gWearK : 0.0f, 0, gWearFlat ? 1.0f : 0.0f};
            wearFor(m, w[0], w[2]);
            SetShaderValue(gShader, locW, w, SHADER_UNIFORM_VEC4);
        }
        set3(gShader, FX[0].matTint, m == M_GRASS ? Vector3{gFx.grass.x * 0.86f, gFx.grass.y * 0.88f, gFx.grass.z * 0.84f} : Vector3{1, 1, 1});   // шаг 5.53: трава чуть темнее       // трава меняет цвет по временам года
        if (fl & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
    };

    // --- плоские слои (земля, газоны, дороги, разметка): по порядку, без теста глубины
    const float farCut = cq::zone(vp.camPos.x, vp.camPos.z) ? gFarClip + 60.0f : 1e9f;   // шаг 5.70: дальняя плоскость камеры - 4,5-6 км (в горах 15-16 км); из Чунцина при взгляде на юг рисовались Пекин и Самара
    if (ex.world && !ex.refl) cutSet(true, true);          // шаг 5.62: в лестничной клетке дома земли нет - иначе в пролёте в подвал видна трава
    for (const Chunk& c : gChunks) {
        if (!ex.world || ex.refl) break;
        if (c.layer == L_3D || c.layer == L_GLOW) continue;
        if (!boxVisible(fr, c.bb)) continue;
        if (viewLim && boxDist(c.bb, vp.camPos) > perf::viewFarNow) continue;
        if (boxDist(c.bb, vp.camPos) > farCut) continue;   // шаг 5.70: за дальней плоскостью камеры всё равно ничего не видно
        if (c.mat == M_BER_WATER && gWaterOk) {             // шаг 5.35: вода в городах - тот же шейдер моря, что у моря
            rlDrawRenderBatchActive();
            if (c.layer == L_GROUND) { rlEnableDepthTest(); rlEnableDepthMask(); } else { rlDisableDepthTest(); rlDisableDepthMask(); }
            lastLayer = -1;
            const Shader& S = gWaterShader;
            set3(S, UW.camPos, vp.camPos); set1(S, UW.time, (float)std::fmod(timeSec, 7200.0));
            set1(S, GetShaderLocation(S, "iterF"), gSeaIter); set1(S, GetShaderLocation(S, "flatK"), 1.0f);
            Vector2 o0 = {0, 0}; SetShaderValue(S, UW.org, &o0, SHADER_UNIFORM_VEC2);
            set3(S, UW.sunDir, T.sunDir); set3(S, UW.sunCol, T.sunCol); set3(S, UW.skyCol, T.skyCol);
            set3(S, UW.zenith, T.zenith); set3(S, UW.horizon, T.horizon); set3(S, UW.fogCol, T.horizon);
            set1(S, UW.fogDensity, vp.fog ? T.fogDensity : 0.0f); set1(S, UW.exposure, T.exposure);
            set1(S, UW.viewFar, perf::viewFarNow < 1e8f ? perf::viewFarNow : 0.0f);
            DrawMesh(c.mesh, gWaterMat, MatrixIdentity());
            rlDrawRenderBatchActive();
            set1(S, GetShaderLocation(S, "flatK"), 0.0f);
            SetShaderValue(S, UW.org, gSeaOrg, SHADER_UNIFORM_VEC2);
            rlEnableShader(gShader.id);
            lastMat = -1;
            continue;
        }
        if (c.layer != lastLayer) {
            rlDrawRenderBatchActive();
            if (c.layer == L_GROUND) { rlEnableDepthTest(); rlEnableDepthMask(); }
            else { rlDisableDepthTest(); rlDisableDepthMask(); }
            lastLayer = c.layer;
            int sf = (c.layer == L_GROUND || c.layer == L_GREEN) ? 1 : (c.layer == L_ROAD || c.layer == L_YARD || c.layer == L_TRAM) ? 2 :
                     (c.layer == L_MARK || c.layer == L_ZEBRA) ? 4 : 3;
            seti(gShader, FX[0].surf, sf);
        }
        if (c.mat == M_SHADOW && gWearK <= 0.001f) continue;        // шаг 5.64: тень вдоль стен - вместе со следами времени
        useMat(c.mat);
        DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
    }
    if (!ex.refl) perfMark("ground");
    if (ex.world && !ex.refl) cutSet(true);
    // шаг 5.13: объёмный снег - вложенные сетки вокруг камеры, высота берётся из карты снега прямо в шейдере
    if (ex.world && !ex.refl && vp.fog && gSnowN > 0 && gFx.snow > 0.03f && snow::ready() && (!gInSwiss || snow::hgtTex().id)) {
        rlDrawRenderBatchActive();
        rlEnableDepthTest(); rlEnableDepthMask();
        useMat(M_WHITE);
        rlEnableBackfaceCulling();
        seti(gShader, FX[0].surf, 5);
        float c = gSnowCell, half = gSnowN * 0.5f;
        float hole[4] = {1, 1, -1, -1};
        for (int lv = 0; lv < gSnowLevels; lv++) {
            float cc = c * 4.0f;
            float ox = std::floor(vp.camPos.x / cc + 0.5f) * cc, oz = std::floor(vp.camPos.z / cc + 0.5f) * cc;
            float grid[4] = {ox, oz, c, lv + 1 < gSnowLevels ? half : -half};
            SetShaderValue(gShader, FX[0].snowGrid, grid, SHADER_UNIFORM_VEC4);
            SetShaderValue(gShader, FX[0].snowHole, hole, SHADER_UNIFORM_VEC4);
            DrawMesh(gSnowMesh, gMaterial[M_WHITE], MatrixIdentity());
            float ext = (half - 2.0f) * c;
            hole[0] = ox - ext; hole[1] = oz - ext; hole[2] = ox + ext; hole[3] = oz + ext;
            c = cc;
        }
        rlDrawRenderBatchActive();
        seti(gShader, FX[0].surf, 0);
        lastLayer = -1;
    }
    // пятна света фонарей на земле
    if (T.night > 0.0f && ex.world && !ex.refl) {
        rlDisableDepthTest(); rlDisableDepthMask();
        rlSetBlendMode(BLEND_ADDITIVE);
        set1(gShader, U.emissiveK, T.night * 0.55f);
        for (const Chunk& c : gChunks) {
            if (c.layer != L_GLOW || !boxVisible(fr, c.bb)) continue;
            useMat(c.mat);
            DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
        }
        rlDrawRenderBatchActive();
        rlSetBlendMode(BLEND_ALPHA);
        set1(gShader, U.emissiveK, T.emissiveK);
    }
    rlEnableDepthTest(); rlEnableDepthMask();
    rlDrawRenderBatchActive();
    seti(gShader, FX[0].surf, 0);

    // --- объёмная геометрия
    for (const Chunk& c : gChunks) {
        if (!ex.world) break;
        if (c.layer != L_3D || c.mat == M_GLOW || c.mat == M_GLASS) continue;      // стёкла города - после людей и моделей (шаг 5.27)
        if (c.mat == M_WIRE && gOldLook) continue;
        if (c.mat == M_GRAFFITI && gWearK <= 0.001f) continue;      // шаг 5.64: надписи на стенах выключаются вместе со следами времени
        if (!boxVisible(fr, c.bb)) continue;
        if (c.detail && boxDist(c.bb, vp.camPos) > perf::T.detailFar) continue;
        if (viewLim && boxDist(c.bb, vp.camPos) > perf::viewFarNow) continue;
        if (boxDist(c.bb, vp.camPos) > farCut) continue;   // шаг 5.70
        useMat(c.mat);
        DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
        if (gPerfOn && !ex.refl) gPerfMat[c.mat] += c.mesh.triangleCount;
    }
    if (!ex.refl) perfMark("world3d");
    // --- 3D-модели (деревья, кусты, скамейки, урны...)
    if (gModels && ex.world) {
        rlDrawRenderBatchActive();
        mdl::draw(vp.camPos, fr, gDetail);
        if (!ex.refl) perfMark("models");
        if (gGrassOn && gGrassSet && !ex.refl) mdl::drawGrass(vp.camPos, fr, gDetail, std::clamp(1.0f - gFx.snow * 1.6f, 0.0f, 1.0f), gFx.grass);     // шаг 5.9: трава крестиками
        rlEnableBackfaceCulling();
        lastMat = -1;
    }
    if (!ex.refl) perfMark("grass");
    cutSet(false);
    // --- динамические меши: интерьер помещения, вывески игрока
    for (auto* list : ex.dyn) {
        for (const DynChunk& c : *list) {
            if (c.layer == 2 || (c.layer == 1 && !ex.ceiling)) continue;
            useMat(c.mat);
            DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
        }
    }
    // --- предметы в помещении игрока
    if (gModels && ex.items) {
        rlDrawRenderBatchActive();
        rlEnableShader(gShaderInst.id);
        mdl::drawDyn(vp.camPos, fr, gDetail);
        rlEnableBackfaceCulling();
        lastMat = -1;
    }
    if (!ex.refl) perfMark("dyn+items");
    // --- люди: на улице - под солнцем, в помещении - под лампами
    if (gPeopleOk && gPeople && !gPeople->empty() && ex.people) {
        rlDrawRenderBatchActive();
        rlEnableShader(gShaderSkin.id);
        set1(gShaderSkin, US.avgLum, 1.0f);
        if (ex.world) {
            seti(gShaderSkin, US.mode, F_TWOSIDED);
            ppl::draw(*gPeople, vp.camPos, fr, false);
        }
        seti(gShaderSkin, US.mode, F_INTERIOR | F_TWOSIDED);
        ppl::draw(*gPeople, vp.camPos, fr, true);
        rlEnableShader(gShader.id);
        rlEnableBackfaceCulling();
        lastMat = -1;
    }
    // --- шаг 5.28: море у островов - после всего непрозрачного, с прозрачностью на мелководье
    if (ex.world && !ex.refl && gWaterOk && isl::zone(vp.camPos.x, vp.camPos.z)) {
        rlDrawRenderBatchActive();
        rlDisableDepthMask(); rlDisableBackfaceCulling();
        rlSetBlendMode(BLEND_ALPHA);
        const Shader& S = gWaterShader;
        set3(S, UW.camPos, vp.camPos); set1(S, UW.time, (float)std::fmod(timeSec, 7200.0));
        set1(S, GetShaderLocation(S, "iterF"), gSeaIter);
        { float sh[4] = {0, 0, 0, 0}; isl::subInside(sh); SetShaderValue(S, GetShaderLocation(S, "subHole"), sh, SHADER_UNIFORM_VEC4); }
        set3(S, UW.sunDir, T.sunDir); set3(S, UW.sunCol, T.sunCol); set3(S, UW.skyCol, T.skyCol);
        set3(S, UW.zenith, T.zenith); set3(S, UW.horizon, T.horizon); set3(S, UW.fogCol, T.horizon);
        set1(S, UW.fogDensity, vp.fog ? T.fogDensity : 0.0f); set1(S, UW.exposure, T.exposure);
        set1(S, UW.viewFar, perf::viewFarNow < 1e8f ? perf::viewFarNow : 0.0f);
        set1(S, GetShaderLocation(S, "underK"), under ? 1.0f : 0.0f);
        DrawMesh(gWaterMesh, gWaterMat, MatrixIdentity());
        rlDrawRenderBatchActive();
        rlEnableDepthMask(); rlEnableBackfaceCulling();
        rlEnableShader(gShader.id);
        lastMat = -1;
        if (gPerfOn) perfMark("water");
    }
    // --- шаг 5.27: стёкла зданий города - после всего непрозрачного и без записи глубины: за ними видны люди, самолёты и вывески
    if (ex.world && !ex.refl) cutSet(true);
    if (ex.world) {
        rlDrawRenderBatchActive();
        rlDisableDepthMask();
        for (const Chunk& c : gChunks) {
            if (c.layer != L_3D || c.mat != M_GLASS) continue;
            if (!boxVisible(fr, c.bb)) continue;
            if (c.detail && boxDist(c.bb, vp.camPos) > perf::T.detailFar) continue;
            if (viewLim && boxDist(c.bb, vp.camPos) > perf::viewFarNow) continue;
            useMat(c.mat);
            DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
        }
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        rlEnableBackfaceCulling();
    }
    if (!ex.refl) perfMark("people");
    // ореолы фонарей
    if (T.night > 0.0f && ex.world) {
        rlDisableDepthMask();
        rlSetBlendMode(BLEND_ADDITIVE);
        rlDisableBackfaceCulling();
        set1(gShader, U.emissiveK, T.night * (0.5f + 0.9f * std::min(1.0f, gFx.fog + gFx.snowfall * 0.8f + gFx.rain * 0.5f)));      // в тумане и снегопаде ореолы ярче
        for (const Chunk& c : gChunks) {
            if (c.layer != L_3D || c.mat != M_GLOW || !boxVisible(fr, c.bb)) continue;
            lastMat = -1; useMat(c.mat);
            rlDisableBackfaceCulling();
            DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
        }
        rlDrawRenderBatchActive();
        rlSetBlendMode(BLEND_ALPHA);
        rlEnableDepthMask();
    }
    cutSet(false);
    // --- стёкла помещения (полупрозрачные, после всего)
    {
        bool any = false;
        for (auto* list : ex.dyn)
            for (const DynChunk& c : *list) {
                if (c.layer != 2) continue;
                if (!any) { rlDrawRenderBatchActive(); rlDisableDepthMask(); rlSetBlendMode(BLEND_ALPHA); any = true; }
                useMat(c.mat);
                DrawMesh(c.mesh, gMaterial[c.mat], MatrixIdentity());
            }
        if (any) { rlDrawRenderBatchActive(); rlEnableDepthMask(); }
    }
    rlEnableBackfaceCulling();
    if (ex.world && vp.fog && gPrecipOn && !ex.refl) drawPrecip(vp, timeSec);
    if (!ex.refl) perfMark("glass+precip");
    end3D();
}

// ------------------------------------------------------------------ шаг 5.8: дождь и снег в воздухе
static float wrapf(float v, float s) { return v - std::floor(v / s) * s; }
static float h01(unsigned n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (n & 0xFFFFFF) / 16777216.0f; }
static float gPrecipK = 1.0f;         // плотность осадков (настройка графики)

static Texture2D gDropTex{}, gSplashTex{};
static void rainTexInit();                                     // картинки капли и всплеска (после того как известна папка ресурсов)
static bool precipGround(float x, float z, float t, float& y);  // высота земли или воды под каплей; false - капле здесь падать некуда
static bool precipDry(float x, float z);
static bool precipSloped(float x, float z);                     // место, где высоту земли считать дорого (горы)
static void drawPrecip(const ViewParams& vp, float t) {
    const bool cull = gIndoor;
    if (cull && !gPrecipIn) return;
    auto hidden = [&](const Vector3& p) { return gPrecipIn(p.x, p.y, p.z) || precipDry(p.x, p.z); };
    float rain = gFx.rain, snow = gFx.snowfall;
    if (rain < 0.03f && snow < 0.03f) return;
    rlDrawRenderBatchActive();
    rlDisableDepthMask(); rlDisableBackfaceCulling();
    rlSetBlendMode(BLEND_ALPHA);
    rlSetTexture(0);
    Vector3 c = vp.camPos;
    float light = std::clamp((gSky.skyCol.x + gSky.skyCol.y + gSky.skyCol.z) * 0.85f + 0.22f, 0.25f, 1.0f);
    if (rain >= 0.03f) {
        // шаг 5.47: дождь по мотивам raindrops-v2 (Rain3D.js, MIT, см. LICENSES.md): капли - вытянутые «слёзки», повёрнутые к камере
        // вокруг направления падения и светящиеся на фоне (сложение цветов); там, где капля падает на землю, - всплеск-корона
        // из 20 кадров. Гроза и ливень заметно сильнее обычного дождя: капель втрое больше, они длиннее, быстрее и летят косо,
        // дождь идёт волнами (порывы), всплески крупнее и чаще.
        rainTexInit();
        const float base = std::clamp(rain / 0.72f, 0.0f, 1.0f);                 // морось 0,4 .. обычный дождь 1
        const float storm = std::clamp((rain - 0.72f) / 0.28f, 0.0f, 1.0f);      // 0 - дождь, 1 - гроза или ливень
        const float gust = storm * (0.5f + 0.5f * std::sin(t * 0.83f) * std::sin(t * 0.31f + 1.7f));
        const float lean = 3.6f + 6.5f * storm + 3.0f * gust;
        const float fall = 13.0f + 5.0f * base + 12.0f * storm;
        const Vector3 vel = {gFx.wind * lean, -fall, gFx.wind * lean * 0.45f};
        const Vector3 dir = Vector3Normalize(vel);
        const Vector3 wdir = Vector3Normalize(Vector3{vel.x, 0, vel.z + 1e-4f});
        rlSetBlendMode(BLEND_ADDITIVE);
        rlSetTexture(gDropTex.id);
        {   // ближний слой: капли-слёзки
            const int n = (int)((2600.0f * base + 7400.0f * storm) * gPrecipK);
            const float BX = 30.0f, BY = 18.0f;
            const float op = (0.20f + 0.16f * base + 0.34f * storm) * light;
            const float stretch = 1.0f + 1.5f * storm;
            rlBegin(RL_QUADS);
            for (int i = 0; i < n; i++) {
                rlCheckRenderBatchLimit(4);
                const float hx = h01(i * 3u + 1u), hy = h01(i * 3u + 2u), hz = h01(i * 3u + 3u);
                const float sp = 0.62f + 0.38f * hy;                             // у каждой капли своя скорость
                const Vector3 p = {c.x + wrapf(hx * BX + vel.x * t * sp - c.x, BX) - BX / 2, c.y + wrapf(hy * BY + vel.y * t * sp - c.y, BY) - BY * 0.4f,
                                   c.z + wrapf(hz * BX + vel.z * t * sp - c.z, BX) - BX / 2};
                Vector3 toCam = {c.x - p.x, c.y - p.y, c.z - p.z};
                const float dc = Vector3Length(toCam);
                if (dc < 0.35f) continue;
                if (cull && hidden(p)) continue;
                Vector3 right = Vector3CrossProduct(dir, toCam);
                const float rl = Vector3Length(right);
                if (rl < 1e-4f) continue;
                const float sc = 0.5f + 0.8f * hz;
                // порыв: полосы более густого дождя идут по ветру
                const float wave = storm > 0.01f ? 0.55f + 0.9f * (0.5f + 0.5f * std::sin((p.x * wdir.x + p.z * wdir.z) * 0.16f - t * 2.6f + std::sin(p.x * 0.05f) * 2.0f)) * storm + (1.0f - storm) * 0.45f : 1.0f;
                const float w = (0.026f * sc + dc * 0.0016f) / rl, len = 0.26f * sc * stretch * (0.75f + 0.5f * hx);       // вдали капля не уже экранной точки
                const float fade = std::clamp((dc - 0.35f) / 1.2f, 0.0f, 1.0f);
                const unsigned char a = (unsigned char)std::min(255.0f, 255.0f * op * wave * fade * (0.55f + 0.45f * hx));
                rlColor4ub(204, 230, 255, a);
                const Vector3 r = {right.x * w, right.y * w, right.z * w}, tl = {p.x - dir.x * len, p.y - dir.y * len, p.z - dir.z * len};
                rlTexCoord2f(0, 1); rlVertex3f(p.x - r.x, p.y - r.y, p.z - r.z);
                rlTexCoord2f(1, 1); rlVertex3f(p.x + r.x, p.y + r.y, p.z + r.z);
                rlTexCoord2f(1, 0); rlVertex3f(tl.x + r.x, tl.y + r.y, tl.z + r.z);
                rlTexCoord2f(0, 0); rlVertex3f(tl.x - r.x, tl.y - r.y, tl.z - r.z);
            }
            rlEnd();
        }
        {   // дальний слой: длинные струи - дождь виден и вдали; в грозу это сплошная косая пелена
            const int n = (int)((1500.0f * base + 4200.0f * storm) * gPrecipK);
            const float BX = 76.0f, BY = 30.0f;
            const float op = (0.10f + 0.06f * base + 0.09f * storm) * light;
            rlBegin(RL_QUADS);
            for (int i = 0; i < n; i++) {
                rlCheckRenderBatchLimit(4);
                const float hx = h01(i * 3u + 7001u), hy = h01(i * 3u + 7002u), hz = h01(i * 3u + 7003u);
                const float sp = 0.8f + 0.4f * hy;
                const Vector3 p = {c.x + wrapf(hx * BX + vel.x * t * sp - c.x, BX) - BX / 2, c.y + wrapf(hy * BY + vel.y * t * sp - c.y, BY) - BY * 0.35f,
                                   c.z + wrapf(hz * BX + vel.z * t * sp - c.z, BX) - BX / 2};
                if (std::fabs(p.x - c.x) + std::fabs(p.z - c.z) < 15.0f) continue;
                Vector3 toCam = {c.x - p.x, c.y - p.y, c.z - p.z};
                const float dc = Vector3Length(toCam);
                Vector3 right = Vector3CrossProduct(dir, toCam);
                const float rl = Vector3Length(right);
                if (rl < 1e-4f) continue;
                const float w = (0.02f + dc * 0.0011f) / rl, len = (1.5f + 1.6f * hz) * (1.0f + 0.9f * storm);
                const float wave = storm > 0.01f ? 0.5f + 1.0f * (0.5f + 0.5f * std::sin((p.x * wdir.x + p.z * wdir.z) * 0.16f - t * 2.6f + std::sin(p.x * 0.05f) * 2.0f)) * storm + (1.0f - storm) * 0.5f : 1.0f;
                const unsigned char a = (unsigned char)std::min(255.0f, 255.0f * op * wave * (0.5f + 0.5f * hx));
                rlColor4ub(200, 224, 250, a);
                const Vector3 r = {right.x * w, right.y * w, right.z * w}, tl = {p.x - dir.x * len, p.y - dir.y * len, p.z - dir.z * len};
                rlTexCoord2f(0, 1); rlVertex3f(p.x - r.x, p.y - r.y, p.z - r.z);
                rlTexCoord2f(1, 1); rlVertex3f(p.x + r.x, p.y + r.y, p.z + r.z);
                rlTexCoord2f(1, 0); rlVertex3f(tl.x + r.x, tl.y + r.y, tl.z + r.z);
                rlTexCoord2f(0, 0); rlVertex3f(tl.x - r.x, tl.y - r.y, tl.z - r.z);
            }
            rlEnd();
        }
        if (gSplashTex.id) {
            // всплески: земля вокруг камеры разбита на клетки, в каждой время от времени падает капля - корона из 20 кадров за 0,4 с.
            // Клетки привязаны к миру: всплески не едут за камерой
            rlDrawRenderBatchActive();
            rlSetTexture(gSplashTex.id);
            const float G = 0.85f, R = precipSloped(c.x, c.z) ? 11.0f : 15.0f * std::min(1.0f, 0.6f + 0.4f * gPrecipK);
            const float period = 2.3f - 0.9f * base - 0.95f * storm, life = 0.40f;       // гроза: всплеск в клетке каждые 0,45 с
            const float op = (0.14f + 0.16f * base + 0.22f * storm) * light;
            const Vector3 camR = {vp.view.m0, vp.view.m4, vp.view.m8}, camU = {vp.view.m1, vp.view.m5, vp.view.m9};
            const int i0 = (int)std::floor((c.x - R) / G), i1 = (int)std::floor((c.x + R) / G), j0 = (int)std::floor((c.z - R) / G), j1 = (int)std::floor((c.z + R) / G);
            rlBegin(RL_QUADS);
            for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
                const unsigned key = (unsigned)(i * 73856093) ^ (unsigned)(j * 19349663);
                const float tt = t / period + h01(key);
                const float cyc = std::floor(tt), age = (tt - cyc) * period;
                if (age >= life) continue;
                const unsigned k2 = key ^ ((unsigned)(int)cyc * 83492791u);
                if (h01(k2 + 5u) > 0.35f + 0.65f * base) continue;                 // в морось капли падают редко
                const float x = (i + h01(k2 + 1u)) * G, z = (j + h01(k2 + 2u)) * G;
                const float dx = x - c.x, dz = z - c.z, d2 = dx * dx + dz * dz;
                if (d2 > R * R) continue;
                float y;
                if (!precipGround(x, z, t, y) || y > c.y + 0.5f) continue;
                if (cull && gPrecipIn(x, y + 0.3f, z)) continue;
                rlCheckRenderBatchLimit(4);
                const int fr = std::min(19, (int)(age / life * 20.0f));
                const float u0 = (fr % 4) * 0.25f, v0 = (fr / 4) * 0.2f;
                const float s = (0.15f * (0.4f + 0.3f * h01(k2 + 3u))) * (1.0f + 0.6f * storm) * 1.25f;      // половина ширины
                const float h = s * 0.70f;                                         // кадр 256 x 144
                const float fd = 1.0f - std::sqrt(d2) / R;
                const unsigned char a = (unsigned char)std::min(255.0f, 255.0f * op * std::min(1.0f, fd * 3.0f));
                rlColor4ub(214, 232, 255, a);
                const Vector3 o = {x, y + h * 0.92f + 0.01f, z};
                rlTexCoord2f(u0, v0 + 0.2f); rlVertex3f(o.x - camR.x * s - camU.x * h, o.y - camR.y * s - camU.y * h, o.z - camR.z * s - camU.z * h);
                rlTexCoord2f(u0 + 0.25f, v0 + 0.2f); rlVertex3f(o.x + camR.x * s - camU.x * h, o.y + camR.y * s - camU.y * h, o.z + camR.z * s - camU.z * h);
                rlTexCoord2f(u0 + 0.25f, v0); rlVertex3f(o.x + camR.x * s + camU.x * h, o.y + camR.y * s + camU.y * h, o.z + camR.z * s + camU.z * h);
                rlTexCoord2f(u0, v0); rlVertex3f(o.x - camR.x * s + camU.x * h, o.y - camR.y * s + camU.y * h, o.z - camR.z * s + camU.z * h);
            }
            rlEnd();
        }
        rlDrawRenderBatchActive();
        rlSetBlendMode(BLEND_ALPHA);
        rlSetTexture(0);
    }
    if (snow >= 0.03f) {
        // шаг 5.19: снежинки - картинки (хлопья, звёздочки, крупа) из своего атласа, три слоя по дальности:
        // у самой камеры - редкие крупные размытые хлопья, вокруг - основной слой, вдали - мелкая "пелена".
        static Texture2D flakeTex{};
        if (!flakeTex.id) {
            const int C = 64, W = C * 4;
            std::vector<unsigned char> px((size_t)W * C * 4, 255);
            for (int k = 0; k < 4; k++)
                for (int y = 0; y < C; y++)
                    for (int x = 0; x < C; x++) {
                        float u = (x + 0.5f) / C * 2 - 1, v = (y + 0.5f) / C * 2 - 1, r = std::sqrt(u * u + v * v), a = 0;
                        float ang = std::atan2(v, u);
                        if (k == 0) a = std::min(1.0f, std::exp(-r * r * 2.2f) * 1.25f) * (1.0f - std::clamp((r - 0.8f) / 0.2f, 0.0f, 1.0f));                         // мягкий комочек
                        else if (k == 1) {                                                              // звёздочка с шестью лучами и веточками
                            float sec = std::fmod(ang + PI * 2 + PI / 6, PI / 3) - PI / 6;
                            float al = r * std::cos(sec), ac = std::fabs(r * std::sin(sec));
                            float arm = std::clamp(1.0f - ac / 0.075f, 0.0f, 1.0f) * std::clamp((0.92f - al) / 0.1f, 0.0f, 1.0f);
                            float tw = 0;
                            for (float s0 : {0.38f, 0.62f}) {                                           // веточки под 60 градусов
                                float dx = al - s0, dy = ac;
                                float tAl = dx * 0.5f + dy * 0.866f, tAc = std::fabs(-dx * 0.866f + dy * 0.5f);
                                if (tAl > 0 && tAl < 0.24f - (s0 - 0.38f) * 0.3f) tw = std::max(tw, std::clamp(1.0f - tAc / 0.06f, 0.0f, 1.0f));
                            }
                            a = std::max(std::max(arm, tw * 0.9f), std::clamp(1.0f - r / 0.2f, 0.0f, 1.0f));
                        } else if (k == 2) {                                                            // слипшийся хлопок неровной формы
                            float n = 0.72f + 0.20f * std::sin(ang * 3.0f + 1.0f) + 0.12f * std::sin(ang * 7.0f + 2.0f);
                            a = std::clamp((n - r) / 0.30f, 0.0f, 1.0f);
                            a *= 0.80f + 0.20f * std::sin(u * 9.0f) * std::sin(v * 8.0f + 1.0f);
                        } else {                                                                        // крупа: маленькая плотная точка с ореолом
                            a = std::clamp((0.42f - r) / 0.12f, 0.0f, 1.0f) * 0.95f + std::exp(-r * r * 6.0f) * 0.25f;
                        }
                        size_t o = ((size_t)y * W + k * C + x) * 4;
                        px[o + 3] = (unsigned char)(std::clamp(a, 0.0f, 1.0f) * 255);
                    }
            Image im{px.data(), W, C, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
            Image cp = ImageCopy(im);
            flakeTex = LoadTextureFromImage(cp);
            GenTextureMipmaps(&flakeTex);
            SetTextureFilter(flakeTex, TEXTURE_FILTER_TRILINEAR);
            SetTextureWrap(flakeTex, TEXTURE_WRAP_CLAMP);
            UnloadImage(cp);
        }
        Vector3 right = {vp.view.m0, vp.view.m4, vp.view.m8}, up = {vp.view.m1, vp.view.m5, vp.view.m9};
        Vector3 fwd = Vector3CrossProduct(up, right);                 // от камеры в сцену
        const float wind = gFx.wind, wa = std::fabs(wind);
        const float gust = 0.75f + 0.45f * std::sin(t * 0.37f) + 0.25f * std::sin(t * 1.13f + 2.0f);     // порывы
        float nightK = std::clamp(gSky.night, 0.0f, 1.0f);
        float lr = std::max(light, 0.66f), lg = std::max(light, 0.66f), lb = std::max(light, 0.70f); (void)nightK;     // ночью снег подсвечен городом
        rlSetTexture(flakeTex.id);
        rlBegin(RL_QUADS);
        auto layer = [&](int n, unsigned seed, float SX, float SY, float rMin, float rMax, float dMin, float dMax, float alpha, int kindMode) {
            for (int i = 0; i < n; i++) {
                rlCheckRenderBatchLimit(4);
                unsigned b = seed + (unsigned)i * 7u;
                float hx = h01(b + 1u), hy = h01(b + 2u), hz = h01(b + 3u), hs = h01(b + 4u), hk = h01(b + 5u);
                float sp = 0.75f + 0.75f * hs;                                  // крупные падают быстрее
                float ph = t * (0.7f + hs * 0.9f) + hx * 40.0f;
                float flx = std::sin(ph) * 0.30f + std::sin(ph * 0.37f + hz * 9.0f) * 0.55f * (0.3f + wa);
                float flz = std::cos(ph * 0.83f) * 0.26f + std::cos(ph * 0.29f + hy * 7.0f) * 0.40f * (0.3f + wa);
                Vector3 vel = {wind * 2.6f * gust, -1.15f * sp - 0.5f * wa, wind * 1.1f * gust};
                Vector3 p = {c.x + wrapf(hx * SX + wind * 2.6f * t + flx - c.x, SX) - SX / 2, c.y + wrapf(hy * SY + vel.y * t - c.y, SY) - SY * 0.4f,
                             c.z + wrapf(hz * SX + wind * 1.1f * t + flz - c.z, SX) - SX / 2};
                if (p.y < 0.02f) continue;
                Vector3 rel = Vector3Subtract(p, c);
                float depth = Vector3DotProduct(rel, fwd);
                if (depth < dMin * 0.6f) continue;
                float dist = Vector3Length(rel);
                if (dist < dMin || dist > dMax) continue;
                if (cull && dist < 24.0f && hidden(p)) continue;
                float fade = std::min(1.0f, (dist - dMin) / (dMin * 0.5f + 0.01f)) * std::min(1.0f, (dMax - dist) / (dMax * 0.25f));
                float r = rMin + (rMax - rMin) * hs * (0.4f + 0.6f * hs);
                int kind = kindMode >= 0 ? kindMode : (hk < 0.34f ? 0 : hk < 0.56f ? 1 : hk < 0.84f ? 2 : 3);
                if (kind == 3 && kindMode < 0) r *= 0.7f;
                r = std::max(r, dist * 0.0026f);                               // вдали не меньше пары точек экрана, иначе снег пропадает
                unsigned char av = (unsigned char)(std::clamp(alpha * fade * (0.62f + 0.38f * hk), 0.0f, 1.0f) * 255);
                if (av < 6) continue;
                rlColor4ub((unsigned char)(252 * lr), (unsigned char)(252 * lg), (unsigned char)std::min(255.0f, 262 * lb), av);
                Vector3 ax, ay;
                if (wa > 0.4f && kindMode != 0) {                               // метель: хлопья вытянуты вдоль полёта
                    Vector3 vs = Vector3Subtract(vel, Vector3Scale(fwd, Vector3DotProduct(vel, fwd)));
                    float vl = Vector3Length(vs);
                    ax = vl > 0.01f ? Vector3Scale(vs, 1.0f / vl) : right;
                    ay = Vector3CrossProduct(fwd, ax);
                    float st = 1.0f + 2.6f * (wa - 0.4f);
                    ax = Vector3Scale(ax, r * st); ay = Vector3Scale(ay, r);
                } else {                                                        // тихо: снежинка кружится
                    float an = hk * 6.28f + t * (hs - 0.5f) * 2.4f, cs = std::cos(an) * r, sn = std::sin(an) * r;
                    ax = Vector3Add(Vector3Scale(right, cs), Vector3Scale(up, sn));
                    ay = Vector3Add(Vector3Scale(right, -sn), Vector3Scale(up, cs));
                }
                float u0 = kind * 0.25f + 0.004f, u1 = kind * 0.25f + 0.246f;
                rlTexCoord2f(u0, 1); rlVertex3f(p.x - ax.x - ay.x, p.y - ax.y - ay.y, p.z - ax.z - ay.z);
                rlTexCoord2f(u1, 1); rlVertex3f(p.x + ax.x - ay.x, p.y + ax.y - ay.y, p.z + ax.z - ay.z);
                rlTexCoord2f(u1, 0); rlVertex3f(p.x + ax.x + ay.x, p.y + ax.y + ay.y, p.z + ax.z + ay.z);
                rlTexCoord2f(u0, 0); rlVertex3f(p.x - ax.x + ay.x, p.y - ax.y + ay.y, p.z - ax.z + ay.z);
            }
        };
        layer((int)(7000 * snow * gPrecipK), 9001u, 72.0f, 30.0f, 0.060f, 0.110f, 12.0f, 36.0f, 0.70f, 3);       // вдали: пелена
        layer((int)(7000 * snow * gPrecipK), 11u, 26.0f, 13.0f, 0.022f, 0.058f, 1.6f, 13.0f, 0.97f, -1);          // основной слой
        layer((int)(60 * snow * gPrecipK), 5003u, 5.0f, 4.0f, 0.022f, 0.040f, 0.55f, 1.6f, 0.36f, 0);            // у лица: размытые хлопья
        rlEnd();
        rlSetTexture(0);
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask(); rlEnableBackfaceCulling();
}

// ------------------------------------------------------------------ шаг 5.8: следы на снегу
// Квадрат 51 x 51 м вокруг игрока; в текстуре записано, насколько снег примят (следы ног и колёс).
// Шейдер земли по этой текстуре темнит снег и наклоняет нормаль по краю следа - след выглядит вдавленным.
struct Stamp { float x, z, ang, w, l; unsigned char a; };
static std::vector<Stamp> gStamps;
static bool gTrailDirty = false;
static float gTrailFade = 0;
static void trailStamp(float x, float z, float ang, float w, float l, int a) { if (gStamps.size() < 4000) gStamps.push_back({x, z, ang, w, l, (unsigned char)a}); }

static void trailUpdate(Vector3 centre, float dt) {
    if (!gTrailReady) {
        for (int i = 0; i < 2; i++) {
            gTrailRT[i] = LoadRenderTexture(gTrailRes, gTrailRes);
            SetTextureFilter(gTrailRT[i].texture, TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(gTrailRT[i].texture, TEXTURE_WRAP_CLAMP);
            BeginTextureMode(gTrailRT[i]); ClearBackground(BLACK); EndTextureMode();
        }
        gTrailX = centre.x - gTrailSize / 2; gTrailZ = centre.z - gTrailSize / 2;
        gTrailReady = true;
    }
    bool active = gFx.snow > 0.04f;
    gFx.trail = active;
    if (!active) {
        if (gTrailDirty) {
            for (int i = 0; i < 2; i++) { BeginTextureMode(gTrailRT[i]); ClearBackground(BLACK); EndTextureMode(); }
            gTrailDirty = false;
        }
        gStamps.clear();
        return;
    }
    float texel = gTrailSize / gTrailRes;
    float cx = gTrailX + gTrailSize / 2, cz = gTrailZ + gTrailSize / 2;
    if (std::fabs(centre.x - cx) > gTrailSize * 0.2f || std::fabs(centre.z - cz) > gTrailSize * 0.2f) {       // игрок отошёл: сдвигаем квадрат
        float nx = std::floor((centre.x - gTrailSize / 2) / texel) * texel, nz = std::floor((centre.z - gTrailSize / 2) / texel) * texel;
        float dxp = std::round((nx - gTrailX) / texel), dzp = std::round((nz - gTrailZ) / texel);
        if (std::fabs(dxp) >= gTrailRes || std::fabs(dzp) >= gTrailRes) {
            BeginTextureMode(gTrailRT[gTrailCur]); ClearBackground(BLACK); EndTextureMode();
        } else {
            BeginTextureMode(gTrailRT[1 - gTrailCur]);
            ClearBackground(BLACK);
            DrawTextureRec(gTrailRT[gTrailCur].texture, {0, 0, (float)gTrailRes, -(float)gTrailRes}, {-dxp, dzp}, WHITE);
            EndTextureMode();
            gTrailCur = 1 - gTrailCur;
        }
        gTrailX += dxp * texel; gTrailZ += dzp * texel;
    }
    gTrailFade += dt * gFx.snowfall;
    bool fade = gTrailFade > 1.6f;
    if (gStamps.empty() && !fade) return;
    BeginTextureMode(gTrailRT[gTrailCur]);
    if (fade) {                                   // идёт снег - следы понемногу заметает
        gTrailFade = 0;
        rlDrawRenderBatchActive();
        rlSetBlendFactors(1, 1, 0x800B);          // GL_ONE, GL_ONE, GL_FUNC_REVERSE_SUBTRACT: было минус новое
        rlSetBlendMode(BLEND_CUSTOM);
        DrawRectangle(0, 0, gTrailRes, gTrailRes, {3, 3, 3, 255});
        rlDrawRenderBatchActive();
        rlSetBlendMode(BLEND_ALPHA);
    }
    for (const Stamp& st : gStamps) {
        float px = (st.x - gTrailX) / texel, py = gTrailRes - (st.z - gTrailZ) / texel;
        if (px < 2 || py < 2 || px > gTrailRes - 2 || py > gTrailRes - 2) continue;
        float w = std::max(1.6f, st.w / texel), l = std::max(2.0f, st.l / texel);
        DrawRectanglePro({px, py, w, l}, {w / 2, l / 2}, st.ang * RAD2DEG, {255, 255, 255, st.a});
    }
    EndTextureMode();
    gTrailDirty = true;
    gStamps.clear();
}

// ------------------------------------------------------------------ загрузка ресурсов
#if defined(PLATFORM_ANDROID)
#define SHOPSIM_VERSION "0.5.86-android1"
static std::string gAssets = "";               // внутри APK ресурсы лежат прямо в корне папки assets
#else
#define SHOPSIM_VERSION "0.5.86"
static std::string gAssets = "assets/";
#endif

// шаг 5.47: картинки дождя. Капля - «слёзка» (неровная капсула: круглая головка, хвост сходит на нет), считается здесь же;
// всплеск - лента из 20 кадров (4 x 5) из проекта raindrops-v2 (MIT); если файла нет - простые расходящиеся кольца
static void rainTexInit() {
    if (gDropTex.id) return;
    {
        const int W = 32, H = 128;
        std::vector<unsigned char> px((size_t)W * H * 4, 255);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            // как в Rain3D.js: sdUnevenCapsule(p, 0.4, 0.0, 3.5), прозрачность 1 - smoothstep(0, 0.15, d)
            const float px_ = std::fabs(((x + 0.5f) / W - 0.5f) * 2.4f), py = (1.0f - (y + 0.5f) / H) * 4.8f - 0.6f;
            const float r1 = 0.4f, r2 = 0.0f, h = 3.5f, b = (r1 - r2) / h, a = std::sqrt(1.0f - b * b), k = -px_ * b + py * a;
            float d;
            if (k < 0) d = std::hypot(px_, py) - r1; else if (k > a * h) d = std::hypot(px_, py - h) - r2; else d = px_ * a + py * b - r1;
            float al = 1.0f - std::clamp(d / 0.15f, 0.0f, 1.0f); al = al * al * (3 - 2 * al);
            al *= 0.45f + 0.55f * std::clamp(1.0f - py / 3.6f, 0.0f, 1.0f);       // хвост бледнее головки
            px[((size_t)y * W + x) * 4 + 3] = (unsigned char)(255 * al);
        }
        Image im = {px.data(), W, H, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
        Image cp = ImageCopy(im);
        gDropTex = LoadTextureFromImage(cp);
        GenTextureMipmaps(&gDropTex);
        SetTextureFilter(gDropTex, TEXTURE_FILTER_TRILINEAR); SetTextureWrap(gDropTex, TEXTURE_WRAP_CLAMP);
        UnloadImage(cp);
    }
    Image sp = LoadImage((gAssets + "textures/rain_splash.png").c_str());
    if (!sp.data) {
        const int C = 64;
        sp = GenImageColor(C * 4, C * 5, {255, 255, 255, 0});
        Color* q = (Color*)sp.data;
        for (int f = 0; f < 20; f++) for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) {
            const float u = (x + 0.5f) / C * 2 - 1, v = ((y + 0.5f) / C * 2 - 1) * 2.6f + 1.4f, r = std::hypot(u, v), rr = 0.15f + 0.75f * f / 19.0f;
            const float al = std::clamp(1.0f - std::fabs(r - rr) / 0.07f, 0.0f, 1.0f) * (1.0f - f / 19.0f);
            q[(size_t)((f / 4) * C + y) * (C * 4) + (f % 4) * C + x].a = (unsigned char)(255 * al);
        }
    }
    ImageFormat(&sp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    gSplashTex = LoadTextureFromImage(sp);
    SetTextureFilter(gSplashTex, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gSplashTex, TEXTURE_WRAP_CLAMP);
    UnloadImage(sp);
}
static bool precipSloped(float x, float z) { return sw::zone(x, z); }
static bool (*gPrecipDry)(float, float) = nullptr;         // точка под крышей (внутри дома): там капли не падают
static bool precipDry(float x, float z) {                   // ответ запоминается по клеткам 0,85 м - дома не двигаются
    if (!gPrecipDry) return false;
    static std::unordered_map<unsigned long long, bool> memo;
    if (memo.size() > 40000) memo.clear();
    const unsigned long long key = ((unsigned long long)(unsigned)(int)std::floor(x / 0.85f) << 32) | (unsigned)(int)std::floor(z / 0.85f);
    auto it = memo.find(key);
    if (it != memo.end()) return it->second;
    const bool d = gPrecipDry(x, z);
    memo[key] = d;
    return d;
}
static bool precipGround(float x, float z, float t, float& y) {
    y = 0.02f;
    if (precipDry(x, z)) return false;
    if (sw::zone(x, z)) {
        const float u = x - sw::SX, v = z - sw::SZ;
        if (std::fabs(v - sw::riverV(u)) < sw::RIVER_W) { y = sw::waterY(u) + 0.02f; return true; }      // на реке - круги на воде
        y = sw::floorY(x, z) + 0.02f;
        return true;
    }
    if (isl::zone(x, z)) {
        const float fy = isl::floorY(x, z), wy = isl::waveH(x, z, t);
        y = std::max(fy, wy) + 0.02f;
        return true;
    }
    return true;
}
static Shop* gShopForPause = nullptr;

static int gMaxTex = 0;        // 0 - без ограничения; на телефоне 1024 (память видеокарты)
static void capImage(Image& im) {
    if (gMaxTex <= 0 || !im.data) return;
    int m = std::max(im.width, im.height);
    if (m <= gMaxTex) return;
    float k = (float)gMaxTex / (float)m;
    ImageResize(&im, std::max(1, (int)std::lround(im.width * k)), std::max(1, (int)std::lround(im.height * k)));
}

static Texture2D loadTex(const char* file, int flags, float* avgLum) {
    Image im = LoadImage((gAssets + "textures/" + file).c_str());
    if (!im.data) {
        TraceLog(LOG_WARNING, "нет текстуры %s", file);
        im = GenImageChecked(64, 64, 8, 8, MAGENTA, BLACK);
    }
    capImage(im);
    if (avgLum) {
        Image small = ImageCopy(im);
        ImageResize(&small, 16, 16);
        Color* px = LoadImageColors(small);
        double s = 0;
        for (int i = 0; i < 256; i++) s += 0.299 * px[i].r + 0.587 * px[i].g + 0.114 * px[i].b;
        *avgLum = (float)(s / 256.0 / 255.0);
        if (*avgLum < 0.02f) *avgLum = 0.02f;
        UnloadImageColors(px);
        UnloadImage(small);
    }
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    if (!(flags & F_ALPHA)) SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_8X);   // + анизотропия поверх трилинейной
    SetTextureWrap(t, (flags & F_CLAMP) ? TEXTURE_WRAP_CLAMP : TEXTURE_WRAP_REPEAT);
    return t;
}

// ------------------------------------------------------------------ шаг 5.8: настройки игры (меню)
struct Settings {
    int gfx = 2;              // 0 низкая, 1 средняя, 2 высокая
    bool shadows = true;
    int precip = 2;           // осадки в воздухе: 0 нет, 1 мало, 2 много
    float sens = 1.0f;        // чувствительность обзора
    bool invY = false;        // обзор по вертикали наоборот
    bool mini = true;         // миникарта
    bool grass = true;        // трава крестиками на газонах
    int trees = 0;            // шаг 5.47: деревья вдали: 0 - обычные (вдали плоские), 1 - ультра (объёмные на сотни метров)
    int snow3d = 2;           // шаг 5.13: снег: 0 плоский, 1 объёмный, 2 объёмный подробный
    bool refl = true;         // отражения на мокром асфальте
    int scale = 1;            // шаг 5.20: разрешение 3D-картинки: 0 авто (под скорость), 1 - 100 %, 2 - 75 %, 3 - 50 %
    bool lan = false;         // шаг 5.56: игра по локальной сети
    int name = 0;             // имя в сети (номер в списке mp::NAMES)
    int voiceKey = KEY_V;     // шаг 5.58: клавиша голосового чата (держать и говорить)
    int voiceVol = 2;         // громкость чужих голосов: 0 выкл, 1 тише, 2 обычная, 3 громче
    std::string nick; unsigned av = 0, av2 = 0;      // шаг 5.57: своё имя (если задано в телефоне) и внешность из редактора
    bool vol = true;          // шаг 5.42: объёмный свет (лучи солнца в воздухе)
    bool fx = true;           // шаг 5.44: улучшенная графика (затенение, отсвет, контактные тени, свечение, сглаживание, рельеф)
    bool wear = true;         // шаг 5.64: следы времени (потёки, грязь, ржавчина, мох, пятна на асфальте, пыль на машинах)
    bool film = true;         // шаг 5.64: плёнка - зерно и тёплый / холодный тон кадра (работает вместе с улучшенной графикой)
    int lowpc = -1;           // шаг 5.68: лёгкий режим для слабого ПК: -1 ещё не предлагался, 1 - настройки уже были сброшены на лёгкие (один раз)
    int ver = 0;              // версия файла настроек (2 = шаг 5.20: новые значения для телефона)
    bool fromFile = false;    // настройки уже были сохранены
};
static Settings gSet;
static const char* settingsPath() {
#if defined(PLATFORM_ANDROID)
    return "shopsim_settings.txt";
#else
    return "save/settings.txt";
#endif
}
static void loadSettings() {
    std::string st;
    if (!plat::readText(settingsPath(), st)) return;
    std::istringstream f(st);
    std::string tag;
    while (f >> tag) {
        if (tag == "gfx") { f >> gSet.gfx; gSet.gfx = std::clamp(gSet.gfx, 0, 2); gSet.fromFile = true; }
        else if (tag == "shadows") { int v = 1; f >> v; gSet.shadows = v != 0; }
        else if (tag == "precip") { f >> gSet.precip; gSet.precip = std::clamp(gSet.precip, 0, 2); }
        else if (tag == "sens") { f >> gSet.sens; gSet.sens = std::clamp(gSet.sens, 0.3f, 3.0f); }
        else if (tag == "invy") { int v = 0; f >> v; gSet.invY = v != 0; }
        else if (tag == "mini") { int v = 1; f >> v; gSet.mini = v != 0; }
        else if (tag == "grass") { int v = 1; f >> v; gSet.grass = v != 0; }
        else if (tag == "trees") { int v = 0; f >> v; gSet.trees = std::clamp(v, 0, 1); }
        else if (tag == "snow3d") { f >> gSet.snow3d; gSet.snow3d = std::clamp(gSet.snow3d, 0, 2); }
        else if (tag == "refl") { int v = 1; f >> v; gSet.refl = v != 0; }
        else if (tag == "scale") { f >> gSet.scale; gSet.scale = std::clamp(gSet.scale, 0, 3); }
        else if (tag == "vol") { int v = 1; f >> v; gSet.vol = v != 0; }
        else if (tag == "fx") { int v = 1; f >> v; gSet.fx = v != 0; }
        else if (tag == "wear") { int v = 1; f >> v; gSet.wear = v != 0; }
        else if (tag == "film") { int v = 1; f >> v; gSet.film = v != 0; }
        else if (tag == "ver") { f >> gSet.ver; }
        else if (tag == "lowpc") { f >> gSet.lowpc; gSet.lowpc = std::clamp(gSet.lowpc, -1, 1); }
        else if (tag == "lan") { int v = 0; f >> v; gSet.lan = v != 0; }
        else if (tag == "name") { f >> gSet.name; if (gSet.name < 0) gSet.name = 0; }
        else if (tag == "voicekey") { f >> gSet.voiceKey; if (gSet.voiceKey < 32 || gSet.voiceKey > 348) gSet.voiceKey = KEY_V; }
        else if (tag == "voicevol") { f >> gSet.voiceVol; gSet.voiceVol = std::clamp(gSet.voiceVol, 0, 3); }
        else if (tag == "av") { f >> gSet.av >> gSet.av2; }
        else if (tag == "nick") { std::string r; std::getline(f, r); const size_t a = r.find_first_not_of(' '); gSet.nick = a == std::string::npos ? "" : r.substr(a, 22); while (!gSet.nick.empty() && (gSet.nick.back() == '\r' || gSet.nick.back() == ' ')) gSet.nick.pop_back(); }
    }
}
static void saveSettings() {
    gSet.fromFile = true; gSet.ver = 2;
    plat::writeText(settingsPath(), TextFormat("lowpc %d\nwear %d\nfilm %d\nlan %d\nname %d\ngfx %d\nshadows %d\nprecip %d\nsens %.2f\ninvy %d\nmini %d\ngrass %d\nsnow3d %d\nrefl %d\nscale %d\nvol %d\nfx %d\ntrees %d\nver 3\nav %u %u\nvoicekey %d\nvoicevol %d\nnick %s\n", gSet.lowpc, gSet.wear ? 1 : 0, gSet.film ? 1 : 0, gSet.lan ? 1 : 0, gSet.name, gSet.gfx, gSet.shadows ? 1 : 0, gSet.precip, gSet.sens, gSet.invY ? 1 : 0, gSet.mini ? 1 : 0, gSet.grass ? 1 : 0, gSet.snow3d, gSet.refl ? 1 : 0, gSet.scale, gSet.vol ? 1 : 0, gSet.fx ? 1 : 0, gSet.trees, gSet.av, gSet.av2, gSet.voiceKey, gSet.voiceVol, gSet.nick.c_str()));
}

static std::vector<int> makeCodepoints() {
    std::vector<int> cp;
    for (int c = 32; c < 127; c++) cp.push_back(c);
    for (int c = 0x400; c <= 0x45F; c++) cp.push_back(c);
    for (int c = 0xC0; c <= 0xFF; c++) if (c != 0xD7 && c != 0xF1) cp.push_back(c);      // шаг 5.30: немецкие названия на карте Берлина (ä ö ü ß é)
    const int extra[] = {0xB2, 0x2212, 0xA9, 0xAB, 0xBB, 0xB7, 0xB0, 0xD7, 0x2013, 0x2014, 0x2116, 0x2026, 0x201C, 0x201D, 0x201E, 0x2022, 0x20BD, 0x2191, 0x2193, 0x2190, 0x2192, 0x25B2, 0x25BC, 0x21BB, 0x2033, 0xF1, 0x2708};
    for (int c : extra) cp.push_back(c);
    return cp;
}

// шаг 5.35: запасные ячейки атласа вывесок - в них рисуются свои названия магазинов игрока
static Rectangle gOwnSign[8];
static int gSignW = 1, gSignH = 1;
static SignCell paintOwnSign(Texture2D tex, int slot, const std::string& text, int style) {
    static const Color BG[11] = {{24, 132, 84, 255}, {196, 30, 40, 255}, {24, 120, 60, 255}, {20, 80, 170, 255}, {235, 235, 230, 255}, {240, 170, 20, 255}, {60, 60, 66, 255},
                                 {120, 40, 140, 255}, {0, 140, 150, 255}, {214, 90, 30, 255}, {150, 30, 60, 255}};
    slot = std::clamp(slot, 0, 7); style = std::clamp(style, 0, 10);
    const Rectangle r = gOwnSign[slot];
    const int CW = (int)r.width, CH = (int)r.height;
    const Color bg = BG[style], fg = (style == 4 || style == 5) ? Color{30, 30, 30, 255} : WHITE;
    Image im = GenImageColor(CW, CH, {40, 42, 46, 255});
    float fs = 38.0f;
    Vector2 sz = MeasureTextEx(gFontBold, text.c_str(), fs, 1);
    if (sz.x > CW - 28) { fs *= (CW - 28) / sz.x; sz = MeasureTextEx(gFontBold, text.c_str(), fs, 1); }
    int used = std::min(CW, (int)sz.x + 28);
    ImageDrawRectangle(&im, 0, 0, used, CH, bg);
    ImageDrawRectangleLines(&im, {2, 2, (float)used - 4, (float)CH - 4}, 2, Fade(fg, 0.55f));
    ImageDrawTextEx(&im, gFontBold, text.c_str(), {14, (CH - sz.y) / 2}, fs, 1, fg);
    ImageFormat(&im, tex.format);
    UpdateTextureRec(tex, r, im.data);
    UnloadImage(im);
    GenTextureMipmaps(&tex);
    SignCell c;
    c.u0 = (r.x + 0.5f) / gSignW; c.u1 = (r.x + used - 0.5f) / gSignW;
    c.v0 = (r.y + 0.5f) / gSignH; c.v1 = (r.y + CH - 0.5f) / gSignH;
    c.aspect = (float)used / CH;
    return c;
}

// атлас вывесок магазинов: по ячейке на каждое уникальное название
static Texture2D buildSignAtlas(const City& city, std::map<std::string, SignCell>& cells) {
    std::vector<std::string> texts;
    {
        std::set<std::string> seen;
        for (const Sign& s : city.signs)
            if (seen.insert(s.text).second) texts.push_back(s.text);
        if (seen.insert("МОЙ МАГАЗИН").second) texts.push_back("МОЙ МАГАЗИН");
        for (int i = 0; i < 8; i++) texts.push_back(TextFormat("@own%d", i));      // шаг 5.35: запасные ячейки под свои названия магазинов
    }
    const int CW = 384, CH = 56, COLS = 5;
    int rows = std::max(1, (int)((texts.size() + COLS - 1) / COLS));
    int W = CW * COLS, H = rows * CH;
    Image atlas = GenImageColor(W, H, {40, 42, 46, 255});
    struct Style { Color bg, fg; };
    static const Style pal[] = {
        {{196, 30, 40, 255}, WHITE}, {{24, 120, 60, 255}, WHITE}, {{20, 80, 170, 255}, WHITE}, {{235, 235, 230, 255}, {30, 30, 30, 255}},
        {{240, 170, 20, 255}, {30, 30, 30, 255}}, {{60, 60, 66, 255}, {245, 245, 240, 255}}, {{120, 40, 140, 255}, WHITE},
        {{230, 100, 20, 255}, WHITE}, {{16, 130, 140, 255}, WHITE}, {{250, 245, 225, 255}, {150, 30, 30, 255}},
    };
    auto has = [](const std::string& s, const char* sub) { return s.find(sub) != std::string::npos; };
    for (size_t i = 0; i < texts.size(); i++) {
        const std::string& t = texts[i];
        unsigned h = 2166136261u;
        for (unsigned char ch : t) h = (h ^ ch) * 16777619u;
        Style st = pal[h % 10];
        if (t == "АРЕНДА") st = {{250, 208, 44, 255}, {30, 30, 30, 255}};
        else if (t == "МОЙ МАГАЗИН") st = {{24, 132, 84, 255}, WHITE};
        else if (has(t, "Притяжение")) st = {{214, 30, 37, 255}, WHITE};
        else if (has(t, "Копеечка")) st = {{22, 140, 62, 255}, WHITE};
        else if (has(t, "Посылторг")) st = {{0, 91, 255, 255}, WHITE};
        else if (has(t, "Вишня")) st = {{140, 30, 170, 255}, WHITE};
        else if (has(t, "Гранат")) st = {{200, 20, 30, 255}, WHITE};
        else if (has(t, "Маркет-Экспресс")) st = {{255, 204, 0, 255}, {20, 20, 20, 255}};
        else if (has(t, "Аптека") || has(t, "Здравница") || has(t, "Волжский")) st = {{30, 150, 80, 255}, WHITE};
        else if (has(t, "Почта")) st = {{0, 85, 166, 255}, WHITE};
        else if (has(t, "Барахолка")) st = {{245, 245, 245, 255}, {20, 20, 20, 255}};
        float fs = 38.0f;
        Vector2 sz = MeasureTextEx(gFontBold, t.c_str(), fs, 1);
        if (sz.x > CW - 28) { fs *= (CW - 28) / sz.x; sz = MeasureTextEx(gFontBold, t.c_str(), fs, 1); }
        int used = std::min(CW, (int)sz.x + 28);
        int cx = (int)(i % COLS) * CW, cy = (int)(i / COLS) * CH;
        if (t.rfind("@own", 0) == 0) { gOwnSign[t[4] - '0'] = {(float)cx, (float)cy, (float)CW, (float)CH}; gSignW = W; gSignH = H; continue; }
        ImageDrawRectangle(&atlas, cx, cy, used, CH, st.bg);
        ImageDrawRectangleLines(&atlas, {(float)cx + 2, (float)cy + 2, (float)used - 4, (float)CH - 4}, 2, Fade(st.fg, 0.55f));
        ImageDrawTextEx(&atlas, gFontBold, t.c_str(), {(float)cx + 14, cy + (CH - sz.y) / 2}, fs, 1, st.fg);
        SignCell c;
        c.u0 = (cx + 0.5f) / W; c.u1 = (cx + used - 0.5f) / W;
        c.v0 = (cy + 0.5f) / H; c.v1 = (cy + CH - 0.5f) / H;
        c.aspect = (float)used / CH;
        cells[t] = c;
    }
    Texture2D tex = LoadTextureFromImage(atlas);
    UnloadImage(atlas);
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(tex, TEXTURE_FILTER_ANISOTROPIC_8X);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

// шаг 5.20: объёмная геометрия делится на «крупное» (стены, крыши - рисуется всегда) и «мелочь» (балконы, перила,
// столбы, скамейки): мелкие треугольники раскладываются по клеткам 100 м и вдали не рисуются совсем.
static void uploadBatchPart(int layer, int mat, const Batch& b, const std::vector<int>& tris, bool detail) {
    if (tris.empty()) return;
    std::vector<float> pos(tris.size() * 9), uv(tris.size() * 6), nrm(tris.size() * 9);
    std::vector<unsigned char> col(tris.size() * 12);
    Vector3 mn = {1e9f, 1e9f, 1e9f}, mx = {-1e9f, -1e9f, -1e9f};
    for (size_t k = 0; k < tris.size(); k++) {
        int t = tris[k];
        memcpy(&pos[k * 9], &b.pos[(size_t)t * 9], 9 * sizeof(float));
        memcpy(&uv[k * 6], &b.uv[(size_t)t * 6], 6 * sizeof(float));
        memcpy(&nrm[k * 9], &b.nrm[(size_t)t * 9], 9 * sizeof(float));
        memcpy(&col[k * 12], &b.col[(size_t)t * 12], 12);
        for (int v = 0; v < 3; v++) {
            const float* p = &pos[k * 9 + v * 3];
            mn.x = std::min(mn.x, p[0]); mn.y = std::min(mn.y, p[1]); mn.z = std::min(mn.z, p[2]);
            mx.x = std::max(mx.x, p[0]); mx.y = std::max(mx.y, p[1]); mx.z = std::max(mx.z, p[2]);
        }
    }
    Chunk c;
    c.layer = layer; c.mat = mat; c.bb = {mn, mx}; c.detail = detail;
    Mesh m = {};
    m.vertexCount = (int)tris.size() * 3;
    m.triangleCount = (int)tris.size();
    m.vertices = pos.data(); m.texcoords = uv.data(); m.normals = nrm.data(); m.colors = col.data();
    UploadMesh(&m, false);
    m.vertices = nullptr; m.texcoords = nullptr; m.normals = nullptr; m.colors = nullptr;
    c.mesh = m;
    gChunks.push_back(c);
}
static void uploadWorld(MeshBuilder& mb) {
    for (auto& kv : mb.batches) {
        Batch& b = kv.second;
        if (b.pos.empty()) continue;
        const int nt = (int)(b.pos.size() / 9);
        const bool split = kv.first.layer == L_3D && kv.first.mat != M_GLOW && nt > 600;
        if (split) {
            std::vector<int> big;
            std::map<int, std::vector<int>> cells;
            for (int t = 0; t < nt; t++) {
                const float* p = &b.pos[(size_t)t * 9];
                float e = 0;
                for (int i = 0; i < 3; i++) {
                    const float* a = p + i * 3; const float* c = p + ((i + 1) % 3) * 3;
                    e = std::max(e, (a[0] - c[0]) * (a[0] - c[0]) + (a[1] - c[1]) * (a[1] - c[1]) + (a[2] - c[2]) * (a[2] - c[2]));
                }
                if (e > 5.0f * 5.0f) { big.push_back(t); continue; }
                int cx = (int)std::floor((p[0] + p[3] + p[6]) / 300.0f), cz = (int)std::floor((p[2] + p[5] + p[8]) / 300.0f);     // клетка 100 м по центру
                cells[cx * 4096 + cz].push_back(t);
            }
            uploadBatchPart(kv.first.layer, kv.first.mat, b, big, false);
            for (auto& ck : cells) uploadBatchPart(kv.first.layer, kv.first.mat, b, ck.second, true);
        } else {
            Chunk c;
            c.layer = kv.first.layer; c.mat = kv.first.mat;
            c.bb = {b.mn, b.mx};
            Mesh m = {};
            m.vertexCount = (int)(b.pos.size() / 3);
            m.triangleCount = m.vertexCount / 3;
            m.vertices = b.pos.data(); m.texcoords = b.uv.data(); m.normals = b.nrm.data(); m.colors = b.col.data();
            UploadMesh(&m, false);
            m.vertices = nullptr; m.texcoords = nullptr; m.normals = nullptr; m.colors = nullptr;   // данные уже в видеопамяти
            c.mesh = m;
            gChunks.push_back(c);
        }
        std::vector<float>().swap(b.pos); std::vector<float>().swap(b.uv); std::vector<float>().swap(b.nrm);
        std::vector<unsigned char>().swap(b.col);
    }
    mb.batches.clear();
}

void rUpload(MeshBuilder& mb, std::vector<DynChunk>& out) {
    for (auto& kv : mb.batches) {
        Batch& b = kv.second;
        if (b.pos.empty()) continue;
        Mesh m = {};
        m.vertexCount = (int)(b.pos.size() / 3);
        m.triangleCount = m.vertexCount / 3;
        m.vertices = b.pos.data(); m.texcoords = b.uv.data(); m.normals = b.nrm.data(); m.colors = b.col.data();
        UploadMesh(&m, false);
        m.vertices = nullptr; m.texcoords = nullptr; m.normals = nullptr; m.colors = nullptr;
        out.push_back({kv.first.layer, kv.first.mat, m});
    }
    mb.batches.clear();
}

void rFree(std::vector<DynChunk>& v) {
    for (DynChunk& c : v) UnloadMesh(c.mesh);
    v.clear();
}

const char* fmtMoney(long long v) {
    static char buf[4][40];
    static int bi = 0;
    char* out = buf[bi = (bi + 1) % 4];
    char tmp[32];
    bool neg = v < 0;
    if (neg) v = -v;
    snprintf(tmp, sizeof(tmp), "%lld", v);
    int n = (int)strlen(tmp), o = 0;
    if (neg) out[o++] = '-';
    for (int i = 0; i < n; i++) {
        out[o++] = tmp[i];
        if ((n - 1 - i) % 3 == 0 && i != n - 1) out[o++] = ' ';
    }
    out[o] = 0;
    return out;
}

// ------------------------------------------------------------------ интерфейс
static bool gAdmin = false;           // шаг 5.35: открыто меню администратора (F3)
static void text(const char* s, float x, float y, float size, Color c, bool bold = false, bool shadow = true) {
    Font& f = bold ? gFontBold : gFont;
    if (shadow) DrawTextEx(f, s, {x + 1.5f, y + 1.5f}, size, 0, Fade(BLACK, 0.75f * c.a / 255.0f));
    DrawTextEx(f, s, {x, y}, size, 0, c);
}
static void textCentered(const char* s, float x, float y, float size, Color c, bool bold = false) {
    Vector2 m = MeasureTextEx(bold ? gFontBold : gFont, s, size, 0);
    text(s, x - m.x / 2, y - m.y / 2, size, c, bold);
}
static void textOutlined(const char* s, float x, float y, float size, Color c, Color oc, bool bold = false) {
    Font& f = bold ? gFontBold : gFont;
    Vector2 m = MeasureTextEx(f, s, size, 0);
    x -= m.x / 2; y -= m.y / 2;
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx || dy) DrawTextEx(f, s, {x + dx * 1.5f, y + dy * 1.5f}, size, 0, oc);
    DrawTextEx(f, s, {x, y}, size, 0, c);
}

void uiText(const char* s, float x, float y, float size, Color c, bool bold, bool shadow) { text(s, x, y, size, c, bold, shadow); }
void uiTextC(const char* s, float x, float y, float size, Color c, bool bold) { textCentered(s, x, y, size, c, bold); }
Vector2 uiMeasure(const char* s, float size, bool bold) { return MeasureTextEx(bold ? gFontBold : gFont, s, size, 0); }

struct Label { float x, z; std::string text; int cls; };

enum Mode { MODE_WALK = 0, MODE_FLY = 1, MODE_MAP = 2 };

#include "voice.h"
#include "mp.inc"

// шаг 5.71: несколько снимков Чунцина за один запуск (под Xvfb одна загрузка идёт минуты). SHOPSIM_CQSHOTS="x z lx lz час наклон [высота];..." -
// после снимка --shot камера встаёт в следующую точку (метры от памятника, взгляд на точку lx lz), снимки пишутся рядом: имя_1.png, имя_2.png ...
static float gCqShotLift = 0;      // шаг 5.73: подъём камеры для снимков сверху (только SHOPSIM_CQSHOTS)
static bool cqNextShot(Vector3& pl, float& yw, float& pt, float& clockMin, std::string& path, const char* first) {
    static std::vector<std::string> q; static size_t i = 0; static bool init = false; static std::string base;
    if (!init) { init = true; base = first ? first : ""; const char* e = getenv("SHOPSIM_CQSHOTS"); if (e) { std::istringstream ss(e); std::string t; while (std::getline(ss, t, ';')) if (!t.empty()) q.push_back(t); } }
    if (i >= q.size() || !cq::ok()) return false;
    float v[7] = {0, 0, 0, 0, -1, 0, 0}; std::istringstream ss(q[i]); ss >> v[0] >> v[1] >> v[2] >> v[3] >> v[4] >> v[5] >> v[6]; i++;      // шаг 5.73: седьмое число - высота камеры над землёй (снимки сверху)
    gCqShotLift = v[6] > 0 ? v[6] - 1.7f : 0.0f;
    pl = {cq::CX + v[0], 1.7f + gCqShotLift + cq::floorY(cq::CX + v[0], cq::CZ + v[1]), cq::CZ + v[1]}; yw = std::atan2(v[2] - v[0], -(v[3] - v[1])); pt = v[5] * 3.14159265f / 180.0f;
    if (v[4] >= 0) clockMin = v[4] * 60.0f;
    const size_t dot = base.rfind('.'); path = base.substr(0, dot) + "_" + std::to_string(i) + (dot == std::string::npos ? "" : base.substr(dot));
    return true;
}

int main(int argc, char** argv) {
    // --- аргументы (для автотестов и скриншотов)
    const char* shotPath = nullptr;
    int shotFrames = 4, startMode = MODE_WALK, winW = 1600, winH = 900;
    bool touchUI = false, argPos = false, noMsaa = false, argLook = false, verbose = false, argMobile = false, argBModels = false, argClouds = false; int argGfx = -1;
    float aX = 0, aY = 0, aZ = 0, aYaw = 0, aPitch = 0, aMapSize = 0;
    int argPremise = -1, argEdit = 0;       // argEdit: 1 = редактор 2D, 2 = 3D
    float argBack = 0, argSide = 0;
    int argStarter = -1;
    bool argOut = false, argNoStart = false; long long argMoney = -1;
    std::string argOrder, argHold; bool argOrderHere = false, argHoldOpen = false, argFreeBuy = false; float argPitch = 1e9f; int argUnload = 0; bool argAtTruck = false, argTruckPlan = false;
    bool argEnter = false, argRent = false, argBuy = false, argDemo = false, newGame = false, noModels = false, argNoTraffic = false;
    float argTrafficSim = 0, argFlowSim = 0;
    int argWheel = -1;
    float argStBack = 15.0f, argStSide = 7.0f, argStAim = 0.0f;     // шаг 5.14: --stview назад вбок прицел_вбок
    bool argIslTest = false, argIsl = false; float argIslV[4] = {0, 0, 0, 0}; int argIslFly = 0, argIslOwn = -1;     // шаг 5.28
    bool argMgrTest = false, argBerBus = false; int argPlanTest = 0; float argLoadTest = 0;
    bool argHomeTest = false; int argHomeIn = -1; int argHomeView = -1; float argHomeBack = 15.0f; int argHomeYard = -1;
    bool argSw = false, argSwTest = false; float argSwV[4] = {0, 0, 0, 0};       // шаг 5.45: встать в Швейцарии (u, v), смотреть на точку; автотест
    int argLowPc = -1; bool argLowTest = false;      // шаг 5.68: режим для слабого ПК: -1 сам (по видеокарте), 0 нет, 1 да; автотест распознавания
    bool argCq = false, argCqTest = false; float argCqV[4] = {0, 0, 0, 0};       // шаг 5.67: встать в Чунцине (x, z от памятника), смотреть на точку; автотест
    bool argBj = false, argBjTest = false; float argBjV[4] = {0, 0, 0, 0};       // шаг 5.32: встать в Пекине (x, z), смотреть на точку; автотест         // шаг 5.31: автотест управляющего
    bool argOnlyBer = false;          // шаг 5.87: --onlyber - тестовый режим Берлина: без мешей и моделей Пекина, Швейцарии и острова (память)
    bool argBer = false, argBerTest = false; float argBerV[4] = {0, 0, 0, 0};      // шаг 5.30: встать в Берлине (x, z) и смотреть на точку; автотест
    bool argVoiceTone = false; bool argVoiceHud = false;                                             // шаг 5.58: --voicehud - показать кнопку и надпись голосового чата без сети
    int argCamShot = 0;                                                   // шаг 5.58: --camshot N - снимок камерой телефона на кадре N
    int argSwTour = 0; float argSwTourT = 0;                              // шаг 5.58: проверка горных туров (--swtour вид секунда)
    float argSubWalk[3] = {0, 0, 0}; float argSubDive = 0, argSwimDive = 0, argSubPos[3] = {0, 0, 0}; bool argSubAt = false, argSeaShow = false;     // шаг 5.58: проверка подлодки и ныряния
    int argIslRide = -1, argIslFloor = 0; bool argIslRooms = false, argIslLift = false;     // шаг 5.29: сразу за рулём проката; этаж отеля; все номера свои
    bool argAirTest = false, argAir = false; float argAirPhase = -1, argAirV[4] = {0, 0, 0, 0};
    bool argBank = false, argBankUi = false; float argBankBack = 14, argBankSide = 0; int argLoan = -1, argDays = 0; float argTheft = -1; bool argBroke = false, argDemoGate = false, argBankWalk = false, argPropTest = false; float argBankAim = 0;
    int argSvcTest = 0, argStation = -1; float argSvcSec = 0, argSvcView = 0;      // шаг 5.12: автотест экстренных служб
    int argBusStop = -1;                  // встать у остановки с этим номером
    float argBusOpen = 0;                 // отладка: на этой остановке сразу стоит автобус с открытыми дверями (сколько секунд)
    float argBusIn[4] = {99, 0, 0, 0};          // отладка: сразу оказаться в салоне (вдоль, поперёк)
    bool argBusShadows = true;
    int argBusTest = 0;              // автотест: сесть в первый подошедший автобус, проехать и выйти
    int argResto = -1; int argDept = 0, argFin[3] = {-1, -1, -1}, argFac[4] = {-1, 0, 0, 0}, argExtend = 0, argMgrFit = -1, argDirt = 0, argHire = 0; bool argBakeTest = false, argFinTab = false; int argMcat = -1; int argKiosk = 0; bool argAutoCook = false;
    bool argItems = false; int argCat = -1; std::string argPick; bool argDiag = false;
    int argSimTest = 0, argAds = 0, argThiefHold = -1;
    bool argOpen = false; float argSim = 0, argMarkup = -1;   // автотесты торговли
    bool argTrailTest = false;
    int argNetSeed = -1; long long argLanPay = 0; bool argAvatar = false;
    bool argLan = false, argNetTest = false, argLanDbg = false, argLanPax = false; int argLanPort = net::PORT; std::string argName; std::vector<std::string> argPeers;      // шаг 5.56: сеть
    float argPlowTest = 0; int argShovel = 0; bool argPlowView = false;      // шаг 5.13: автотест снегоуборщиков (секунд); сколько раз копнуть лопатой перед снимком
    bool argNoShadows = false; int wantMenu = 1, argMenuPage = 0, argDiff = -1;
    int argWeather = -1, argSeason = -1, argDay = -1; float argSnow = -1, argWet = -1; bool argFlash = false;
    float argClock = -1; int argXp = -1, argGroups = -1, argPc = 0, timeMode = -1; bool argPanel = false, argMenu = false;   // шаг 5.3: часы, уровень, договоры, экран компьютера
    bool argMonument = false, argZones = false, argJobTest = false, argPhone = false;
    int argJobTake = -1, argHallTest = 0, argHall = -1, argHallFloor = 0;
    std::vector<std::string> argHome;       // шаг 5.15: --home "cat 0" | "own" | "ghost <id>"
    int argDemoTill = 0;
    bool argShopTest = false;
    bool argAutoTill = false, argTillTest = false; int argTillStop = -1;      // шаг 5.16: касса
    const char* argSndDump = nullptr; int argLife = 0, argApp = -1; bool argNoSound = false; float argDrive = -1; bool argAppTest = false;
    int argPeople = 0;                    // проверка моделей людей: выставить N человек перед камерой
    bool argLpos = false, argLat = false; float aLx = 0, aLy = 0, aTx = 0, aTy = 0;   // место внутри помещения (вдоль фасада, вглубь) и точка, куда смотреть
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto nextf = [&]() { return i + 1 < argc ? (float)atof(argv[++i]) : 0.0f; };
        if (a == "--shot" && i + 1 < argc) shotPath = argv[++i];
        else if (a == "--frames") shotFrames = (int)nextf();
        else if (a == "--mode") startMode = (int)nextf();
        else if (a == "--time") { gTime = std::clamp((int)nextf(), 0, 2); timeMode = gTime; }
        else if (a == "--weather") argWeather = std::clamp((int)nextf(), 0, (int)env::KIND_COUNT - 1);       // 0 ясно 1 облачно 2 пасмурно 3 дождь 4 гроза 5 туман 6 снег 7 морось 8 ливень 9 метель 10 дымка 11 грибной дождь
        else if (a == "--sunset") env::forceSunset((int)nextf());                 // шаг 5.42: вид зари 0..5
        else if (a == "--wear") gWearArg = nextf();                               // шаг 5.64: следы времени: 0 выключить, 1 обычная сила (до 1.5)
        else if (a == "--film") gFilmArg = (int)nextf();                          // шаг 5.64: плёнка (зерно и тон): 0 выключить, 1 включить
        else if (a == "--fx") gFxArg = (int)nextf();                              // шаг 5.44: улучшенная графика: 0 выключить, 1 включить, иначе биты частей
        else if (a == "--vol") gVolArg = (int)nextf();                            // шаг 5.42: объёмный свет: 1 включить, 0 выключить
        else if (a == "--season") argSeason = std::clamp((int)nextf(), 0, 3);         // 0 лето 1 осень 2 зима 3 весна (для новой игры)
        else if (a == "--snow") argSnow = nextf();                                    // снежный покров 0..1
        else if (a == "--wet") argWet = nextf();                                      // сырость 0..1
        else if (a == "--gday") argDay = (int)nextf();                                // номер игрового дня
        else if (a == "--flash") argFlash = true;
        else if (a == "--plowtest") argPlowTest = nextf();
        else if (a == "--plowview") argPlowView = true;
        else if (a == "--shovel") argShovel = (int)nextf();
        else if (a == "--trailtest") argTrailTest = true;                             // проверка следов: дорожка шагов и колея перед игроком                                     // снимок в момент молнии
        else if (a == "--clock") argClock = nextf();
        else if (a == "--xp") argXp = (int)nextf();
        else if (a == "--groups") argGroups = (int)nextf();
        else if (a == "--pc") argPc = (int)nextf();
        else if (a == "--panel") argPanel = true;
        else if (a == "--menu") argMenu = true;
        else if (a == "--pos") { aX = nextf(); aY = nextf(); aZ = nextf(); argPos = true; }
        else if (a == "--look") { aYaw = nextf(); aPitch = nextf(); argLook = true; }
        else if (a == "--lpos") { aLx = nextf(); aLy = nextf(); argLpos = true; }
        else if (a == "--lat") { aTx = nextf(); aTy = nextf(); argLat = true; }
        else if (a == "--mapsize") aMapSize = nextf();
        else if (a == "--size") { winW = (int)nextf(); winH = (int)nextf(); }
        else if (a == "--touch") touchUI = true;
        else if (a == "--noshadows") { gShadows = false; argNoShadows = true; }
        else if (a == "--mainmenu") { argMenuPage = (int)nextf(); wantMenu = 2; }           // показать меню даже с ключами: 0 главное, 1 новая игра, 2 настройки, 3 пауза
        else if (a == "--nomenu") wantMenu = 0;
        else if (a == "--difficulty") argDiff = std::clamp((int)nextf(), 0, 2);
        else if (a == "--shadowsize") gShadowSize = (int)nextf();
        else if (a == "--nomsaa") noMsaa = true;
        else if (a == "--premise") argPremise = (int)nextf();
        else if (a == "--enter") argEnter = true;
        else if (a == "--out") argOut = true;                 // после --enter/--demo выйти на улицу (снимки магазина снаружи)
        else if (a == "--starter" && i + 1 < argc) argStarter = atoi(argv[++i]);   // автотесты: стартовый магазин в этом помещении
        else if (a == "--nostart") argNoStart = true;         // новая игра без стартового магазина (автотесты)
        else if (a == "--money") argMoney = (long long)nextf();
        else if (a == "--back") { argBack = nextf(); argSide = nextf(); }
        else if (a == "--rent") argRent = true;
        else if (a == "--buy") argBuy = true;
        else if (a == "--demo") argDemo = true;
        else if (a == "--shoptest") argShopTest = true;
        else if (a == "--demotill" && i + 1 < argc) argDemoTill = atoi(argv[++i]);
        else if (a == "--autotill") argAutoTill = true;
        else if (a == "--tilltest") argTillTest = true;
        else if (a == "--tillstop" && i + 1 < argc) { argTillTest = true; argTillStop = atoi(argv[++i]); }
        else if (a == "--snddump" && i + 1 < argc) argSndDump = argv[++i];
        else if (a == "--nosound") argNoSound = true;
        else if (a == "--life" && i + 1 < argc) argLife = atoi(argv[++i]);
        else if (a == "--app" && i + 1 < argc) argApp = atoi(argv[++i]);
        else if (a == "--drive" && i + 1 < argc) argDrive = (float)atof(argv[++i]);
        else if (a == "--apptest") argAppTest = true;
        else if (a == "--items") argItems = true;
        else if (a == "--dept") argDept = (int)nextf();                                // шаг 5.5: обставить помещение новым отделом (1 пекарня и мясо, 2 одежда, 3 стеллажи)
        else if (a == "--restodemo") argResto = (int)nextf();                                    // шаг 5.38: превратить помещение в ресторан и обставить (0..2, +10 - сразу 10 уровень)
        else if (a == "--mgrfit") argMgrFit = (int)nextf();                                       // шаг 5.36: управляющий обставляет магазин по плану 0..2
        else if (a == "--dirt") argDirt = (int)nextf();                                           // шаг 5.36: N пятен грязи на полу
        else if (a == "--extend") argExtend = (int)nextf();                                       // шаг 5.35: расширить свой магазин N раз
        else if (a == "--facade") { for (int q = 0; q < 4; q++) argFac[q] = (int)nextf(); }      // шаг 5.35: вывеска, маркиза, облицовка, украшения
        else if (a == "--finish") { argFin[0] = (int)nextf(); argFin[1] = (int)nextf(); argFin[2] = (int)nextf(); }   // пол, плинтус, краска
        else if (a == "--baketest") argBakeTest = true;
        else if (a == "--kiosk") argKiosk = (int)nextf();                              // шаг 5.6: обставить киоск (2 - с автотестом готовки, 3 - с готовыми блюдами)
        else if (a == "--autocook") argAutoCook = true;
        else if (a == "--fintab") argFinTab = true;
        else if (a == "--mcat") argMcat = (int)nextf();                                // раздел рынка
        else if (a == "--hire") argHire = (int)nextf();                                // биты персонала: 1 кассир, 2 зал, 4 пекарь, 8 повар, 16 охранник
        else if (a == "--diag") argDiag = true;             // сразу открыть окно диагностики
        else if (a == "--people" && i + 1 < argc) argPeople = atoi(argv[++i]);
        else if (a == "--open") argOpen = true;
        else if (a == "--sim" && i + 1 < argc) argSim = (float)atof(argv[++i]);
        else if (a == "--sit" && i + 3 < argc) { gSitFwd = (float)atof(argv[i + 1]); gSitY = (float)atof(argv[i + 2]); gSitTurn = (float)atof(argv[i + 3]); i += 3; }
        else if (a == "--simtest" && i + 1 < argc) argSimTest = atoi(argv[++i]);
        else if (a == "--holdtest") argThiefHold = 0;                         // шаг 5.59: автотест задержания воров
        else if (a == "--holddemo" && i + 1 < argc) argThiefHold = atoi(argv[++i]);
        else if (a == "--ads" && i + 1 < argc) argAds = atoi(argv[++i]);          // шаг 5.59: автотест рекламы (1 листовки, 2 радио, 3 обе)
        else if (a == "--markup" && i + 1 < argc) argMarkup = (float)atof(argv[++i]);
        else if (a == "--cat" && i + 1 < argc) argCat = atoi(argv[++i]);
        else if (a == "--pick" && i + 1 < argc) argPick = argv[++i];
        else if (a == "--edit" && i + 1 < argc) argEdit = std::string(argv[++i]) == "3d" ? 2 : 1;
        else if (a == "--newgame") newGame = true;
        else if (a == "--order" && i + 1 < argc) argOrder = argv[++i];                 // заказ "id:штук,id:штук" без денег, грузовик едет (автотесты)
        else if (a == "--orderhere" && i + 1 < argc) { argOrder = argv[++i]; argOrderHere = true; }   // то же, грузовик сразу у входа
        else if (a == "--unload" && i + 1 < argc) argUnload = atoi(argv[++i]);         // перенести столько коробок из кузова в магазин
        else if (a == "--hold" && i + 1 < argc) argHold = argv[++i];                   // закрытая коробка с предметом в руках
        else if (a == "--holdopen" && i + 1 < argc) { argHold = argv[++i]; argHoldOpen = true; }   // открытая коробка: виден силуэт
        else if (a == "--freebuy") argFreeBuy = true;                                  // каталог редактора продаёт сразу, без доставки
        else if (a == "--pitch") argPitch = nextf();
        else if (a == "--attruck") argAtTruck = true;
        else if (a == "--truckplan") argTruckPlan = true;                             // напечатать стоянку грузовика для всех помещений                                 // встать за кузовом грузовика (вместе с --orderhere)
        else if (a == "--nomodels") noModels = true;
        else if (a == "--notraffic") argNoTraffic = true;         // пустые улицы: без машин и прохожих
        else if (a == "--flowsim") argFlowSim = nextf();          // автотест: улица и торговля вместе - покупатели из потока прохожих
        else if (a == "--bustest") argBusTest = 1;
        else if (a == "--busshot" && i + 1 < argc) argBusTest = 1 + atoi(argv[++i]);      // 1 - снимок подошедшего автобуса, 2 - из салона на остановке, 3 - из салона в пути
        else if (a == "--busstop" && i + 1 < argc) argBusStop = atoi(argv[++i]);
        else if (a == "--busopen" && i + 1 < argc) argBusOpen = (float)atof(argv[++i]);
        else if (a == "--busin" && i + 4 < argc) { for (int k = 0; k < 4; k++) argBusIn[k] = (float)atof(argv[++i]); }      // вдоль, поперёк, поворот°, наклон°
        else if (a == "--nograss") gGrassOn = false;
        else if (a == "--nopom") gPomArg = false;
        // шаг 5.65: «как было». Выключает всё, что добавили шаги графики 5.44-5.64: затенение в углах, контактные тени, свечение,
        // объёмный свет, рельефные текстуры, неровности земли, отсвет земли в тенях, тёплый край тени, воздушную дымку, глубину окон,
        // небо в отражениях, следы времени, плёнку, провода. Текстуры, модели и облака остаются нынешними - это приближение
        else if (a == "--oldlook") setOldLook(true);
        else if (a == "--swdump" && i + 2 < argc) { const char* f = argv[i + 1]; return sw::dumpAnalytic(f, atoi(argv[i + 2])) ? 0 : 1; }   // шаг 5.52: высоты по формулам в файл
        else if (a == "--halltest") { argHallTest = 1; if (i + 1 < argc && argv[i + 1][0] != '-') argHallTest = std::max(1, atoi(argv[++i])); }   // пройти каждый n-й подъезд
        else if (a == "--hall" && i + 1 < argc) argHall = atoi(argv[++i]);            // начать внутри подъезда n
        else if (a == "--home" && i + 1 < argc) argHome.push_back(argv[++i]);
        else if (a == "--hallfloor" && i + 1 < argc) argHallFloor = atoi(argv[++i]);  // ... на площадке этажа k
        else if (a == "--jobtest") argJobTest = true;            // автотест подработки
        else if (a == "--jobtake" && i + 1 < argc) argJobTake = atoi(argv[++i]);      // взять заказ n и встать у первой точки
        else if (a == "--phone") argPhone = true;                // открыть телефон сразу (для снимков)
        else if (a == "--zones") argZones = true;                // отладка: таблица зон спроса по всем помещениям
        else if (a == "--monument") argMonument = true;          // поставить камеру перед памятником в парке
        else if (a == "--svctest") { argSvcTest = (int)nextf(); argSvcSec = nextf(); }   // автотест служб: 1 авария, 2 авария с пожаром, 3 погоня, 4 пожар в доме; сколько секунд считать
        else if (a == "--svcview") argSvcView = nextf();
        else if (a == "--wheel") argWheel = (int)nextf();           // шаг 5.14: показать колесо выбора с выделенным сектором
        else if (a == "--stview") { argStBack = nextf(); argStSide = nextf(); argStAim = nextf(); }
        else if (a == "--demogate") argDemoGate = true;                 // демо-магазин с антикражными рамками
        else if (a == "--broke") argBroke = true;                       // автотест: денег на платежи нет
        else if (a == "--proptest") argPropTest = true;                 // автотест хитбоксов: ничего не отрезано
        else if (a == "--isltest") argIslTest = true;                   // шаг 5.28: автотест островов
        else if (a == "--isl" && i + 4 < argc) { argIsl = true; for (int k = 0; k < 4; k++) argIslV[k] = (float)atof(argv[++i]); }     // встать на острове (u, v) и смотреть на точку (u, v)
        else if (a == "--ber" && i + 4 < argc) { argBer = true; for (int k = 0; k < 4; k++) argBerV[k] = (float)atof(argv[++i]); }
        else if (a == "--bertest") argBerTest = true;
        else if (a == "--bj" && i + 4 < argc) { argBj = true; for (int k = 0; k < 4; k++) argBjV[k] = (float)atof(argv[++i]); }
        else if (a == "--bjtest") argBjTest = true;
        else if (a == "--cq" && i + 4 < argc) { argCq = true; for (int k = 0; k < 4; k++) argCqV[k] = (float)atof(argv[++i]); }
        else if (a == "--cqtest") argCqTest = true;
        else if (a == "--lowpc") argLowPc = std::clamp((int)nextf(), 0, 1);       // шаг 5.68: 1 - лёгкий режим как на слабом ПК, 0 - не включать его
        else if (a == "--lowtest") argLowTest = true;
        else if (a == "--onlyber") argOnlyBer = true;
        else if (a == "--sw" && i + 4 < argc) { argSw = true; for (int k = 0; k < 4; k++) argSwV[k] = (float)atof(argv[++i]); }
        else if (a == "--swtest") argSwTest = true;
        else if (a == "--hometest") argHomeTest = true;
        else if (a == "--homein") argHomeIn = (int)nextf();                           // шаг 5.55: начать внутри дома n (плюс --home "at x z угол")
        else if (a == "--homeback") argHomeBack = nextf();                           // ...с какого расстояния, м
        else if (a == "--homeyard") argHomeYard = (int)nextf();                       // шаг 5.60: двор дома --homeview обустроен (биты)
        else if (a == "--homeview") argHomeView = (int)nextf();                       // встать перед домом на продажу (номер)                               // шаг 5.54: дома на продажу
        else if (a == "--norelief") gReliefOn = false;                  // шаг 5.45: без неровностей земли (для сравнения)
        else if (a == "--mgrtest") argMgrTest = true;
        else if (a == "--loadtest") argLoadTest = nextf();          // шаг 5.43: автотест грузчиков и уборщика, секунд
        else if (a == "--plantest") { argPlanTest = 1; if (i + 1 < argc && argv[i + 1][0] != '-') argPlanTest = std::max(1, atoi(argv[++i])); }   // шаг 5.40: проект, заказ, грузчики
        else if (a == "--berbus") argBerBus = true;      // сразу на верхней палубе автобуса
        else if (a == "--subdive" && i + 1 < argc) argSubDive = (float)atof(argv[++i]);      // подлодка сразу уходит на эту глубину
        else if (a == "--seashow") argSeaShow = true;                                         // звери моря в ряд перед камерой
        else if (a == "--swimdive") argSwimDive = 1;                                          // пловец сразу ныряет
        else if (a == "--voicehud") argVoiceHud = true;
        else if (a == "--voicetone") argVoiceTone = true;
        else if (a == "--voicetest") { return voice::selfTest() ? 0 : 1; }
        else if (a == "--camshot" && i + 1 < argc) argCamShot = atoi(argv[++i]);
        else if (a == "--swtour" && i + 2 < argc) { argSwTour = atoi(argv[++i]); argSwTourT = (float)atof(argv[++i]); }
        else if (a == "--subwalk" && i + 2 < argc) { argSubWalk[0] = (float)atof(argv[++i]); argSubWalk[1] = (float)atof(argv[++i]); argSubWalk[2] = 1; }      // шаг 5.59: игрок стоит в салоне подлодки (x, z в её осях)
        else if (a == "--subpos" && i + 3 < argc) { argSubAt = true; for (int k = 0; k < 3; k++) argSubPos[k] = (float)atof(argv[++i]); }      // подлодка в точке острова (u, v) с курсом в градусах
        else if (a == "--islride" && i + 1 < argc) argIslRide = atoi(argv[++i]);     // 0 электрокар, 1 скутер, 2 лодка, 3 яхта
        else if (a == "--islfloor" && i + 1 < argc) argIslFloor = atoi(argv[++i]);
        else if (a == "--islrooms") argIslRooms = true;
        else if (a == "--isllift") argIslLift = true;
        else if (a == "--islfly" && i + 1 < argc) argIslFly = atoi(argv[++i]);     // сразу перелёт: 1 - на остров, 2 - в Самару
        else if (a == "--islown" && i + 1 < argc) argIslOwn = atoi(argv[++i]);     // какие виллы считать купленными (маска)
        else if (a == "--airtest") argAirTest = true;                   // шаг 5.27: автотест аэропорта
        else if (a == "--airphase" && i + 1 < argc) argAirPhase = (float)atof(argv[++i]);     // время цикла рейса, с
        else if (a == "--air" && i + 4 < argc) { argAir = true; for (int k = 0; k < 4; k++) argAirV[k] = (float)atof(argv[++i]); }     // камера: где стоять (a, d) и куда смотреть (a, d)
        else if (a == "--bankwalk") argBankWalk = true;                 // автотест прохода в зал банка
        else if (a == "--bankaim") argBankAim = nextf();                // в зале банка: смотреть на точку стойки с таким сдвигом вбок
        else if (a == "--admin") gAdmin = true;                         // шаг 5.35: сразу открыть меню администратора
        else if (a == "--bankui") argBankUi = true;                     // открыть окно банка (нужен --bank 1 0)
        else if (a == "--loan") argLoan = (int)nextf();                 // автотест: взять кредит k (0..3)
        else if (a == "--days") argDays = (int)nextf();                 // автотест: прожить N дней подряд
        else if (a == "--theft") argTheft = nextf();                    // автотест: множитель частоты краж
        else if (a == "--bank") { argBank = true; argBankBack = nextf(); argBankSide = nextf(); }     // шаг 5.24: камера перед банком (сколько метров назад и вбок)
        else if (a == "--station") argStation = (int)nextf();      // поставить камеру перед станцией: 0 полиция, 1 скорая, 2 пожарная часть           // после автотеста встать в стольких метрах от места происшествия
        else if (a == "--trafficsim") argTrafficSim = nextf();    // автотест: прогнать уличное движение столько секунд и напечатать сводку
        else if (a == "--frost" && i + 1 < argc) gFrostArg = (float)atof(argv[++i]);
        else if (a == "--perf") gPerfOn = true;
        else if (a == "--bmodels") argBModels = true;                             // дома из готовых моделей (если файлы есть)
        else if (a == "--scale") gScaleArg = std::clamp(nextf(), 0.25f, 1.0f);     // разрешение 3D (как на телефоне)
        else if (a == "--mobile") argMobile = true;                               // нагрузка и настройки как на телефоне
        else if (a == "--gfx") argGfx = std::clamp((int)nextf(), 0, 2);
        else if (a == "--detail") gDetail = std::clamp(nextf(), 0.2f, 4.0f);
        else if (a == "--trees") argTrees = std::clamp((int)nextf(), 0, 1);          // шаг 5.47: 1 - ULTRA-деревья
        else if (a == "--clouds") { gCloudUser = std::clamp((int)nextf(), 0, 2); gCloudQ = gCloudUser; argClouds = true; }                      // 1 объёмные облака, 0 плоские
        else if (a == "--cablook") { argCabLook[0] = nextf(); argCabLook[1] = nextf(); }     // проверка: куда смотреть из салона (градусы вправо, вверх)
        else if (a == "--view") argView = (int)nextf();                           // шаг 5.36: 1 - из салона, 0 - камера сзади
        else if (a == "--rainglass") gRainGlass = (int)nextf();                   // капли на стекле: 1 всегда, 0 никогда
        else if (a == "--lan") argLan = true;
        else if (a == "--nettest") argNetTest = true;
        else if (a == "--landbg") argLanDbg = true;
        else if (a == "--netseed") argNetSeed = (int)nextf();      // шаг 5.57: какое стартовое помещение достанется в сетевой новой игре
        else if (a == "--lanpay") argLanPay = (long long)nextf();  // через 4 с перевести столько первому игроку сети (автотест)
        else if (a == "--avatar") argAvatar = true;                // показать себя перед камерой (как в редакторе внешности)
        else if (a == "--lanpax") argLanPax = true;            // проверка: сразу сесть пассажиром в ближайшую машину другого игрока
        else if (a == "--lanport") argLanPort = (int)nextf();
        else if (a == "--name" && i + 1 < argc) argName = argv[++i];
        else if (a == "--peer" && i + 1 < argc) { argPeers.push_back(argv[++i]); argLan = true; }
        else if (a == "--maxtex") gMaxTex = (int)nextf();          // ограничить размер текстур (как на телефоне: 1024)
        else if (a == "--verbose") verbose = true;          // подробный журнал raylib (версия OpenGL, шейдеры, текстуры)
    }
#if defined(PLATFORM_ANDROID)
    // телефон: сенсорное управление, без MSAA, карта теней поменьше; размер окна raylib заменит на размер экрана
    touchUI = true; noMsaa = true; gShadowSize = 1024; winW = 1280; winH = 720; gMaxTex = 1024;
#endif
    if (argMobile) { noMsaa = true; gShadowSize = 1024; if (gMaxTex <= 0) gMaxTex = 1024; }
    plat::touch = touchUI;
    const bool android = plat::isAndroid();
    const bool mobile = android || argMobile;       // шаг 5.20: телефонные уровни нагрузки
    /* шаг 5.34: плоские облака дешёвые - на телефонах те же, что на компьютере */
    if (mobile) gSeaIter = 3.0f;
    // шаг 5.68: слабый ПК (встроенная графика Intel HD / UHD, как HD Graphics 620). Сглаживание MSAA задаётся до создания окна,
    // поэтому сначала смотрим, чем игра рисовала в прошлый раз (save/gpu.txt), а в первый запуск - список видеоадаптеров Windows.
    hw::Info hwInfo; bool lowPc = false;
    if (!mobile) {
        hwInfo = hw::probe();
        const std::string last = hw::lastGpu(GetApplicationDirectory());
        lowPc = argLowPc >= 0 ? argLowPc > 0 : hw::weakList(!last.empty() ? last : hwInfo.gpu);
        if (lowPc) noMsaa = true;
    }

    unsigned flags = FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT;
    if (!noMsaa) flags |= FLAG_MSAA_4X_HINT;
    SetConfigFlags(flags);
    plat::installLog(verbose);
    SetTraceLogLevel(LOG_INFO);            // сведения о видеокарте нужны окну диагностики; в консоль ПК идут только предупреждения,
                                           // на телефоне весь журнал виден через adb logcat (метка ShopSim)
    InitWindow(winW, winH, "ShopSim — этап 5: рынок и доставка");
    SetExitKey(KEY_NULL);
    if (!mobile) {
        // шаг 5.68: теперь известно, какая видеокарта рисует на самом деле (на ноутбуке с двумя - обычно дискретная)
        const std::string real = plat::logInfo(0);
        if (argLowPc < 0 && !real.empty()) lowPc = hw::gpuClass(real) == 0;
        if (lowPc) {
            if (gMaxTex <= 0) gMaxTex = (hwInfo.ramMB > 0 && hwInfo.ramMB < 6500) ? 512 : 1024;      // текстуры не крупнее 1024 (при памяти меньше 6,5 ГБ - 512): память видеокарты здесь - та же оперативная
            gShadowSize = std::min(gShadowSize, 2048);          // если тени включат вручную - карта теней вчетверо меньше
        }
        printf("LOWPC %d gpu=\"%s\" adapters=\"%s\" ram_mb=%d cores=%d msaa=%d maxtex=%d\n", (int)lowPc, real.c_str(), hwInfo.gpu.c_str(), hwInfo.ramMB, hwInfo.cores, noMsaa ? 0 : 4, gMaxTex);
    }
    if (!shotPath && !android) {            // окно по размеру монитора (на ноутбуках 1366x768 тоже помещается)
        int mon = GetCurrentMonitor();
        int mw = GetMonitorWidth(mon), mh = GetMonitorHeight(mon);
        if (mw > 0 && mh > 0) {
            int w = std::min(winW, mw - 80), h = std::min(winH, mh - 120);
            if (w != winW || h != winH) SetWindowSize(w, h);
            SetWindowPosition((mw - w) / 2, std::max(30, (mh - h) / 2));
        }
        SetWindowMinSize(800, 480);
    }
    SetTargetFPS(shotPath ? 0 : (android || lowPc ? 60 : 144));       // шаг 5.68: слабому ПК больше 60 кадров ни к чему - только греть процессор
    if (!android) ChangeDirectory(GetApplicationDirectory());
    if (!mobile && !shotPath && !plat::logInfo(0).empty()) {          // шаг 5.68: запомнить видеокарту для следующего запуска
        std::string old; plat::readText("save/gpu.txt", old);
        if (old.rfind(plat::logInfo(0), 0) != 0) plat::writeText("save/gpu.txt", plat::logInfo(0) + "\n");
    }
    if (!android && !FileExists("assets/city.txt")) {     // на телефоне ресурсы внутри APK
        if (FileExists("../assets/city.txt")) gAssets = "../assets/";
        else if (FileExists("../../assets/city.txt")) gAssets = "../../assets/";
    }

    // --- шрифты (кириллица)
    std::vector<int> cps = makeCodepoints();
    gFont = LoadFontEx((gAssets + "fonts/DejaVuSans.ttf").c_str(), 24, cps.data(), (int)cps.size());
    gFontBold = LoadFontEx((gAssets + "fonts/DejaVuSans-Bold.ttf").c_str(), 40, cps.data(), (int)cps.size());
    SetTextureFilter(gFont.texture, TEXTURE_FILTER_BILINEAR);
    GenTextureMipmaps(&gFontBold.texture);
    SetTextureFilter(gFontBold.texture, TEXTURE_FILTER_TRILINEAR);

    std::string loadMsg; float loadProgress = 0; double loadShown = -1;
    auto loading = [&](const char* msg, float progress) {
        loadMsg = msg; loadProgress = progress; loadShown = GetTime();
        BeginDrawing();
        ClearBackground({24, 28, 34, 255});
        int w = GetScreenWidth(), h = GetScreenHeight();
        textCentered("ShopSim", w / 2.0f, h / 2.0f - 70, 64, {240, 240, 235, 255}, true);
        textCentered("симулятор магазина", w / 2.0f, h / 2.0f - 18, 22, {170, 180, 190, 255});
        DrawRectangle(w / 2 - 220, h / 2 + 30, 440, 10, {50, 56, 66, 255});
        DrawRectangle(w / 2 - 220, h / 2 + 30, (int)(440 * progress), 10, {90, 190, 120, 255});
        textCentered(msg, w / 2.0f, h / 2.0f + 64, 20, {200, 205, 210, 255});
        EndDrawing();
    };
    memMark("window");
    loading("Читаю карту района…", 0.05f);
    // долгие этапы загрузки зовут plat::tick(): экран перерисовывается, система видит, что игра жива
    plat::setTick([&]() { if (GetTime() - loadShown > 0.3) { std::string m = loadMsg; loading(m.c_str(), loadProgress); } });

    // --- город
    City city;
    static City* cityP = nullptr; cityP = &city;
    gPrecipDry = [](float x, float z) { return cityP->insideBuilding(x, z) || (sw::zone(x, z) && std::fabs(z - sw::SZ - sw::riverV(x - sw::SX)) > sw::RIVER_W && sw::blocked(x, z, 0.05f)); };
    city.useBuildingModels = argBModels && plat::exists(gAssets + "models/bld_9.ssm");
    if (!city.load((gAssets + "city.txt").c_str())) {
        while (!WindowShouldClose()) {
            BeginDrawing();
            ClearBackground({30, 20, 20, 255});
            textCentered("Не найден файл assets/city.txt", GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f - 20, 28, WHITE, true);
            textCentered("Папка assets должна лежать рядом с ShopSim.exe", GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f + 24, 20, LIGHTGRAY);
            EndDrawing();
        }
        CloseWindow();
        return 1;
    }

    // --- помещения для бизнеса: над каждым входом табличка "АРЕНДА"
    Shop shop;
    shop.city = &city;
    for (size_t i = 0; i < city.premises.size(); i++) city.signs.push_back(shop.signFor((int)i, "АРЕНДА"));

    // --- текстуры и материалы
    memMark("map read");
    loading("Загружаю текстуры…", 0.2f);
    gShader = LoadShaderFromMemory(VS_MAIN, FS_MAIN);
    gDepthShader = LoadShaderFromMemory(VS_DEPTH, FS_DEPTH);
    gSkyShader = LoadShaderFromMemory(VS_SKY, FS_SKY);
    gDropShader = LoadShaderFromMemory(0, FS_DROPS);
    gVolShader = LoadShaderFromMemory(0, FS_VOL);
    gAoShader = LoadShaderFromMemory(0, FS_AO);
    gAoBlurShader = LoadShaderFromMemory(0, FS_AOBLUR);
    gBrightShader = LoadShaderFromMemory(0, FS_BRIGHT);
    gPostShader = LoadShaderFromMemory(0, FS_POST);
    gCutLocA = GetShaderLocation(gShader, "cutA"); gCutLocB = GetShaderLocation(gShader, "cutB"); gCutLocC = GetShaderLocation(gShader, "cutC");
    gShaderInst = LoadShaderFromMemory(VS_MAIN_INST, FS_MAIN);
    gDepthShaderInst = LoadShaderFromMemory(VS_DEPTH_INST, FS_DEPTH);
    gShaderSkin = LoadShaderFromMemory(VS_SKIN, FS_MAIN);
    gDepthShaderSkin = LoadShaderFromMemory(VS_DEPTH_SKIN, FS_DEPTH);
    {
        Shader S = gShaderSkin;
        US.lightVP = GetShaderLocation(S, "lightVP"); US.normalOffset = GetShaderLocation(S, "normalOffset");
        US.shadowMap = GetShaderLocation(S, "shadowMap"); US.sunDir = GetShaderLocation(S, "sunDir");
        US.sunCol = GetShaderLocation(S, "sunCol"); US.skyCol = GetShaderLocation(S, "skyCol");
        US.gndCol = GetShaderLocation(S, "gndCol"); US.fogCol = GetShaderLocation(S, "fogCol");
        US.camPos = GetShaderLocation(S, "camPos"); US.fogDensity = GetShaderLocation(S, "fogDensity");
        US.shadowOn = GetShaderLocation(S, "shadowOn"); US.shadowTexel = GetShaderLocation(S, "shadowTexel");
        US.night = GetShaderLocation(S, "night"); US.emissiveK = GetShaderLocation(S, "emissiveK");
        US.avgLum = GetShaderLocation(S, "avgLum"); US.exposure = GetShaderLocation(S, "exposure");
        US.mode = GetShaderLocation(S, "mode"); US.roomSet = GetShaderLocation(S, "roomSet"); US.intLight = GetShaderLocation(S, "intLight");
    }
    gShaderInst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib(gShaderInst, "instanceTransform");
    gDepthShaderInst.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib(gDepthShaderInst, "instanceTransform");
    {
        Shader S = gShaderInst;
        UI.lightVP = GetShaderLocation(S, "lightVP"); UI.normalOffset = GetShaderLocation(S, "normalOffset");
        UI.shadowMap = GetShaderLocation(S, "shadowMap"); UI.sunDir = GetShaderLocation(S, "sunDir");
        UI.sunCol = GetShaderLocation(S, "sunCol"); UI.skyCol = GetShaderLocation(S, "skyCol");
        UI.gndCol = GetShaderLocation(S, "gndCol"); UI.fogCol = GetShaderLocation(S, "fogCol");
        UI.camPos = GetShaderLocation(S, "camPos"); UI.fogDensity = GetShaderLocation(S, "fogDensity");
        UI.shadowOn = GetShaderLocation(S, "shadowOn"); UI.shadowTexel = GetShaderLocation(S, "shadowTexel");
        UI.night = GetShaderLocation(S, "night"); UI.emissiveK = GetShaderLocation(S, "emissiveK");
        UI.avgLum = GetShaderLocation(S, "avgLum"); UI.exposure = GetShaderLocation(S, "exposure");
        UI.mode = GetShaderLocation(S, "mode"); UI.roomSet = GetShaderLocation(S, "roomSet"); UI.intLight = GetShaderLocation(S, "intLight");
    }
    U.roomSet = GetShaderLocation(gShader, "roomSet"); U.intLight = GetShaderLocation(gShader, "intLight");
    {
        Image im = LoadImage((gAssets + "textures/rooms.png").c_str());
        if (!im.data) im = GenImageColor(8, 8, {60, 60, 60, 255});
        capImage(im);
        gRoomsTex = LoadTextureFromImage(im);
        UnloadImage(im);
        GenTextureMipmaps(&gRoomsTex);
        SetTextureFilter(gRoomsTex, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(gRoomsTex, TEXTURE_WRAP_CLAMP);
    }
    U.lightVP = GetShaderLocation(gShader, "lightVP"); U.normalOffset = GetShaderLocation(gShader, "normalOffset");
    U.shadowMap = GetShaderLocation(gShader, "shadowMap"); U.sunDir = GetShaderLocation(gShader, "sunDir");
    U.sunCol = GetShaderLocation(gShader, "sunCol"); U.skyCol = GetShaderLocation(gShader, "skyCol");
    U.gndCol = GetShaderLocation(gShader, "gndCol"); U.fogCol = GetShaderLocation(gShader, "fogCol");
    U.camPos = GetShaderLocation(gShader, "camPos"); U.fogDensity = GetShaderLocation(gShader, "fogDensity");
    U.shadowOn = GetShaderLocation(gShader, "shadowOn"); U.shadowTexel = GetShaderLocation(gShader, "shadowTexel");
    U.night = GetShaderLocation(gShader, "night"); U.emissiveK = GetShaderLocation(gShader, "emissiveK");
    U.avgLum = GetShaderLocation(gShader, "avgLum"); U.exposure = GetShaderLocation(gShader, "exposure");
    U.mode = GetShaderLocation(gShader, "mode");
    U.dMode = GetShaderLocation(gDepthShader, "mode");
    for (int k = 0; k < 3; k++) {       // шаг 5.8: параметры погоды в трёх шейдерах
        Shader S = k == 2 ? gShaderSkin : k ? gShaderInst : gShader;
        FX[k].wet = GetShaderLocation(S, "wet"); FX[k].snow = GetShaderLocation(S, "snow"); FX[k].rain = GetShaderLocation(S, "rain");
        FX[k].timeS = GetShaderLocation(S, "timeS"); FX[k].surf = GetShaderLocation(S, "surf"); FX[k].season = GetShaderLocation(S, "season");
        FX[k].matTint = GetShaderLocation(S, "matTint"); FX[k].zenith = GetShaderLocation(S, "zenithCol");
        FX[k].trailMap = GetShaderLocation(S, "trailMap"); FX[k].trailRect = GetShaderLocation(S, "trailRect");
        FX[k].snowMap = GetShaderLocation(S, "snowMap"); FX[k].snowRect = GetShaderLocation(S, "snowRect"); FX[k].snowAmt = GetShaderLocation(S, "snowAmt");
        FX[k].snowGrid = GetShaderLocation(S, "snowGrid"); FX[k].snowHole = GetShaderLocation(S, "snowHole");
        FX[k].reflMap = GetShaderLocation(S, "reflMap"); FX[k].reflInfo = GetShaderLocation(S, "reflInfo");
    }
    gDepthSeason[0] = GetShaderLocation(gDepthShader, "season"); gDepthSeason[1] = GetShaderLocation(gDepthShaderInst, "season");
    gTrailRes = android ? 1024 : 2048;
    U.sSunDir = GetShaderLocation(gSkyShader, "sunDir"); U.sSunCol = GetShaderLocation(gSkyShader, "sunCol");
    U.sZenith = GetShaderLocation(gSkyShader, "zenith"); U.sHorizon = GetShaderLocation(gSkyShader, "horizon");
    U.sCloud = GetShaderLocation(gSkyShader, "cloudCol"); U.sTime = GetShaderLocation(gSkyShader, "time");
    U.sNight = GetShaderLocation(gSkyShader, "night");

    std::map<std::string, SignCell> signCells;
    for (int m = 0; m < M_COUNT; m++) {
        gAvgLum[m] = 0.5f;
        if (m == M_SIGNS) gTex[m] = buildSignAtlas(city, signCells);
        else gTex[m] = loadTex(MATDEFS[m].file, MATDEFS[m].flags, &gAvgLum[m]);
        gMaterial[m] = LoadMaterialDefault();
        gMaterial[m].shader = gShader;
        gMaterial[m].maps[MATERIAL_MAP_DIFFUSE].texture = gTex[m];
        gDepthMaterial[m] = LoadMaterialDefault();
        gDepthMaterial[m].shader = gDepthShader;
        gDepthMaterial[m].maps[MATERIAL_MAP_DIFFUSE].texture = gTex[m];
        if (MATDEFS[m].flags & F_WINDOWS) {        // маска стёкол / штор и атлас комнат
            std::string mf = MATDEFS[m].file;
            mf = mf.substr(0, mf.rfind('.')) + "_mask.png";
            Image im = LoadImage((gAssets + "textures/" + mf).c_str());
            if (!im.data) im = GenImageColor(8, 8, BLACK);
            capImage(im);
            Texture2D mt = LoadTextureFromImage(im);
            UnloadImage(im);
            GenTextureMipmaps(&mt);
            SetTextureFilter(mt, TEXTURE_FILTER_TRILINEAR);
            gMaterial[m].maps[MATERIAL_MAP_SPECULAR].texture = mt;
            gMaterial[m].maps[MATERIAL_MAP_NORMAL].texture = gRoomsTex;
        }
        loadProgress = 0.2f + 0.3f * m / M_COUNT;
        plat::tick();
    }
    gSkyMesh = GenMeshCube(200, 200, 200);
    waterInit();
    islandMiniInit();
    berlinMiniInit();
    beijingMiniInit();
    swissMiniInit();
    reliefInit();
    {   // шаг 5.53: панорама неба
        Image ei = LoadImage((gAssets + "textures/sky_pano.jpg").c_str());
        if (ei.data) {
            gEnvTex = LoadTextureFromImage(ei); UnloadImage(ei);
            SetTextureWrap(gEnvTex, TEXTURE_WRAP_REPEAT);
            SetTextureFilter(gEnvTex, TEXTURE_FILTER_BILINEAR);
        }
    }
    {   // шаг 5.54: карта высот асфальта и кирпича
        Image pi = LoadImage((gAssets + "textures/pbr_heights.jpg").c_str());
        if (pi.data) {
            if (gMaxTex > 0 && pi.width > gMaxTex) ImageResize(&pi, gMaxTex, gMaxTex);
            gPbrTex = LoadTextureFromImage(pi); UnloadImage(pi);
            GenTextureMipmaps(&gPbrTex);
            SetTextureWrap(gPbrTex, TEXTURE_WRAP_REPEAT);
            SetTextureFilter(gPbrTex, TEXTURE_FILTER_TRILINEAR);
        }
    }
    {   // шаг 5.51: карта высот для рельефных текстур
        Image pi = LoadImage((gAssets + "textures/pom_heights.jpg").c_str());
        if (pi.data) {
            gPomTex = LoadTextureFromImage(pi); UnloadImage(pi);
            GenTextureMipmaps(&gPomTex);
            SetTextureWrap(gPomTex, TEXTURE_WRAP_REPEAT);
            SetTextureFilter(gPomTex, TEXTURE_FILTER_TRILINEAR);
        }
    }
    {   // шаг 5.50: рисунок земли (луг, подстилка, галька)
        Image gi = LoadImage((gAssets + "textures/swiss_ground.jpg").c_str());
        if (gi.data) {
            gGroundTex = LoadTextureFromImage(gi); UnloadImage(gi);
            GenTextureMipmaps(&gGroundTex);
            SetTextureWrap(gGroundTex, TEXTURE_WRAP_REPEAT);
            SetTextureFilter(gGroundTex, TEXTURE_FILTER_TRILINEAR);
            SetTextureFilter(gGroundTex, TEXTURE_FILTER_ANISOTROPIC_8X);
        }
    }
    {   // шаг 5.49: текстура скалы для гор Швейцарии
        Image ri = LoadImage((gAssets + "textures/swiss_rock.jpg").c_str());
        if (ri.data) {
            gRockTex = LoadTextureFromImage(ri); UnloadImage(ri);
            GenTextureMipmaps(&gRockTex);
            SetTextureWrap(gRockTex, TEXTURE_WRAP_REPEAT);
            SetTextureFilter(gRockTex, TEXTURE_FILTER_TRILINEAR);
            SetTextureFilter(gRockTex, TEXTURE_FILTER_ANISOTROPIC_8X);       // стены видны под острым углом; где расширения нет, остаётся трилинейная
        }
    }
    gSkyMaterial = LoadMaterialDefault();
    gSkyMaterial.shader = gSkyShader;
    gShadowRT = loadShadowRT(gShadowSize);

    // --- геометрия
    memMark("textures");
    loading("Строю город: дороги, дома, дворы…", 0.55f);
    MeshBuilder mb;
    mb.init(city.minx, city.minz, city.maxx, city.maxz, 200.0f);
    // 3D-модели: деревья, кусты, скамейки, урны, фонари и прочее
    std::set<std::string> asModels;
    if (!noModels) {
        loading("Загружаю 3D-модели…", 0.6f);
        memMark("before models");
        mdl::maxTex = gMaxTex;
        gModels = mdl::init(gAssets + "models/", gShaderInst, gDepthShaderInst);
        memMark("models loaded");
    }
    gPeopleOk = ppl::init(gAssets + "people/", gShaderSkin, gDepthShaderSkin, gTex[M_WHITE]);
    bool trafficOn = !argNoTraffic && traffic::init(city, gAssets, 20261111u);      // шаг 5.4: машины и прохожие
    const bool snowCoarse = android || lowPc;                                       // шаг 5.68: на слабом ПК карта снега как на телефоне (вчетверо меньше памяти)
    snow::init(city, snowCoarse ? 1.0f : 0.5f);                                        // шаг 5.13: карта снега
    ber::addSnowZone(snowCoarse ? 1.25f : 0.75f);                                      // шаг 5.34: у Берлина и Пекина - свои карты снега
    bj::addSnowZone(snowCoarse ? 1.25f : 0.75f);
    sw::addSnowZone(snowCoarse ? 1.25f : 0.75f);                                       // шаг 5.54: и у швейцарской деревни
    memMark("snow init");
    snowMeshSetup(gSnowWant);
    if (gModels) {
        const float HP = PI / 2;
        uint32_t k = 0;
        for (const Obj& o : city.objs) {
            RNG rng(++k * 7919u + (uint32_t)(std::fabs(o.x) * 13.0f) + (uint32_t)(std::fabs(o.z) * 7.0f));
            const std::string& t = o.type;
            float size = o.param > 0.1f ? o.param : 1.0f;
            if (t == "tree" && mdl::has("tree_a") && mdl::has("tree_b") && mdl::has("tree_c")) {
                // шаг 5.9: породы средней полосы. Растут не вперемешку, а куртинами: в одном дворе больше берёз,
                // вдоль другой улицы - тополя или липы (плавный шум по карте + немного случайности)
                float n1 = std::sin(o.x * 0.013f + 1.7f) * std::cos(o.z * 0.011f - 0.6f) + 0.5f * std::sin((o.x + o.z) * 0.031f);
                float n2 = std::cos(o.x * 0.009f - 2.1f) * std::sin(o.z * 0.015f + 0.9f) + 0.5f * std::cos((o.x - o.z) * 0.027f);
                float w[6] = {1.5f + 1.6f * n1, 1.0f + 1.3f * n2, 0.7f - 1.2f * n1 + 0.4f * n2, 0.9f + 1.1f * n1, 0.75f - 1.0f * n2, 0.45f};
                float tot = 0;
                for (float& v : w) { v = std::max(v, 0.08f); tot += v; }
                float r = rng.f() * tot;
                int sp = 0;
                while (sp < 5 && r > w[sp]) { r -= w[sp]; sp++; }
                static const char* nm[6] = {"tree_a", "tree_b", "tree_c", "tree_d", "tree_e", "tree_f"};
                if (!mdl::has(nm[sp])) sp = 0;
                float ys = rng.range(0.88f, 1.18f), young = rng.f() < 0.12f ? rng.range(0.5f, 0.7f) : 1.0f;
                float sc = sp == 2 ? rng.range(0.85f, 1.25f) : sp == 5 ? rng.range(0.85f, 1.2f) : (sp == 1 || sp == 4) ? rng.range(0.75f, 1.15f) : rng.range(0.85f, 1.35f);
                mdl::add(nm[sp], o.x, o.z, rng.range(0, 6.28f), size * young * sc, ys);
                asModels.insert(t);
            } else if (t == "spruce" && mdl::has("spruce")) {
                // шаг 5.12: ель обыкновенная, а у домов и на площадях местами голубая (растут группами, как их и сажают)
                float nb = std::sin(o.x * 0.021f + 0.4f) * std::cos(o.z * 0.019f + 1.3f);
                bool blue = mdl::has("spruce_b") && (o.gen == 2 || (nb > 0.25f ? rng.f() < 0.8f : rng.f() < 0.12f));   // gen 2: у отдела полиции - голубые
                float young = rng.f() < 0.15f ? rng.range(0.55f, 0.75f) : 1.0f;
                mdl::add(blue ? "spruce_b" : "spruce", o.x, o.z, rng.range(0, 6.28f), size * young * rng.range(0.9f, 1.3f), rng.range(0.92f, 1.12f));
                asModels.insert(t);
            } else if (t == "bush" && mdl::has("bush_a") && mdl::has("bush_b") && mdl::has("bush_c") && mdl::has("bush_d")) {
                static const char* nm[5] = {"bush_a", "bush_b", "bush_c", "bush_d", "bush_e"};
                mdl::add(nm[rng.irange(0, mdl::has("bush_e") ? 4 : 3)], o.x, o.z, rng.range(0, 6.28f), size * rng.range(0.9f, 1.3f));
                asModels.insert(t);
            } else if (t == "bench" && mdl::has("bench") && mdl::has("bench_wood")) {
                bool metal = rng.f() < 0.65f;
                if (metal) mdl::add("bench", o.x, o.z, o.ang - HP, 1.0f);            // шаг 5.26: новая скамейка (tools/make_bench.py), две окраски
                else mdl::add("bench_wood", o.x, o.z, o.ang - HP, 1.0f);
                {   // на каждой третьей скамейке сидят: одна или две бабушки, иногда дедушка
                    unsigned h = (unsigned)(int)(o.x * 131.0f) * 2654435761u ^ (unsigned)(int)(o.z * 71.0f) * 40503u;
                    if (h % 100 < 34) {
                        float A = o.ang - HP;
                        int n = 1 + (int)((h >> 8) % 2);
                        for (int k = 0; k < n; k++) {
                            float side = n == 1 ? (((h >> 12) % 3) - 1.0f) * 0.3f : (k ? 0.36f : -0.36f);
                            ppl::Inst in;
                            in.pos = {o.x + std::cos(A) * side + gSitFwd * -std::sin(A), gSitY, o.z + std::sin(A) * side + gSitFwd * std::cos(A)};
                            in.ang = -A + gSitTurn + (((h >> (16 + k * 3)) % 7) - 3.0f) * 0.05f;
                            in.sex = ((h >> (20 + k)) % 10) < 8 ? 1 : 0;
                            in.look = h + (unsigned)k * 977u;
                            in.old = true;
                            in.clip = in.clip2 = ppl::CLIP_SIT;
                            in.t = in.t2 = (float)((h >> 4) % 50) * 0.1f + k * 1.7f;
                            gSitters.push_back(in);
                        }
                    }
                }
                asModels.insert(t);
            } else if ((t == "lamp" || t == "lamp_yard") && mdl::has("lamp_street")) {
                // шаг 5.7: фонари - модель из набора Quaternius; у дороги высокий, во дворе пониже
                bool yard = t == "lamp_yard";
                mdl::add("lamp_street", o.x, o.z, o.ang - HP, yard ? 0.72f : 1.0f);
                asModels.insert(t);
                if (!yard && mdl::has("hydrant") && rng.f() < 0.16f)            // у некоторых столбов - пожарный гидрант
                    mdl::add("hydrant", o.x - std::sin(o.ang) * 1.3f, o.z + std::cos(o.ang) * 1.3f, rng.range(0, 6.28f), 1.0f);
            } else if (t == "bin" && mdl::has("bin") && mdl::has("bin_rust")) {
                float pick = rng.f(), ba = rng.range(0, 6.28f);
                if (pick < 0.55f && mdl::has("bin_street")) mdl::add("bin_street", o.x, o.z, ba, 1.0f);      // шаг 5.26: уличная урна
                else mdl::add(pick < 0.85f ? "bin" : "bin_rust", o.x, o.z, ba, 1.15f);
                asModels.insert(t);
            } else if (t == "lamp_park" && mdl::has("lamp_park")) {
                mdl::add("lamp_park", o.x, o.z, o.ang, 1.0f);
                asModels.insert(t);
            } else if (t == "planter") {
                bool clash = false;         // не ставим кашпо на урну
                for (const Obj& q : city.objs)
                    if (q.type == "bin" && std::hypot(q.x - o.x, q.z - o.z) < 1.1f) { clash = true; break; }
                if (!clash) mdl::add("planter", o.x, o.z, o.ang, 1.0f);
            }
            else if (t == "utility_box") mdl::add(rng.f() < 0.5f ? "utility_box_a" : "utility_box_b", o.x, o.z, o.ang - HP, 1.0f);
            else if (t == "car_cover") mdl::add("car_cover", o.x, o.z, o.ang - HP, 1.0f);
            else if (t == "xmas") { mdl::add("xmas_tree", o.x, o.z, 0.6f, 0.85f); asModels.insert(t); }       // шаг 5.33: видна только в декабре и январе
            else if (t == "trashbag") mdl::add("trashbag", o.x, o.z, o.ang, size);
        }
        // шаг 5.20: жилые дома из готовых моделей (секция на подъезд)
        for (const BModel& bm : city.bmodels) mdl::addBuilding(bm.levels, bm.variant, bm.x, bm.z, bm.ang, bm.sDepth, bm.sLen);
        { int nbm = 0; for (const Building& b : city.buildings) nbm += b.model > 0 ? 1 : 0;
          if (nbm) printf("BMODELS buildings=%d sections=%d\n", nbm, (int)city.bmodels.size()); }
    memMark("city models");
        ber::addModels();           // шаг 5.30: деревья, фонари, скамейки и урны Берлина
        if (!argOnlyBer) {
        bj::addModels();            // шаг 5.32: то же для Пекина
        cq::addModels();            // шаг 5.67: Чунцин, улица 1 - памятник, здания, мостовая
        sw::addModels();            // шаг 5.45: ели, деревья и фонари швейцарской деревни
        isl::addModels();           // шаг 5.33: пальмы островов - готовые модели, карта травы
        }
    memMark("zone models");
        mdl::impSize = (mobile || (gMaxTex > 0 && gMaxTex < 1024)) ? 256 : 512;      // шаг 5.47: дальние деревья вдвое чётче (кроме телефона и режима слабой видеокарты)
        mdl::finalize();
    memMark("finalize");
        mdl::grassInit(city);
    }
    memMark("objects placed");
    city.buildColliders();            // шаг 5.26: хитбоксы предметов (после всех расстановок)
    printf("CITY colliders=%d in_doorways=%d\n", (int)city.cols.size(), city.colSkipped);
    loading("Строю город: дороги, дома, дворы…", 0.7f);
    memMark("colliders");
    buildWorld(city, mb, signCells, asModels);
    memMark("world built");
    long tris = mb.triCount;
    loading("Отправляю геометрию в видеокарту…", 0.85f);
    uploadWorld(mb);
    memMark("world uploaded");
    {   // шаг 5.28: острова - отдельная сетка со своими клетками (они далеко от города)
        if (!argOnlyBer) {              // шаг 5.87: --onlyber пропускает острова, Пекин и Швейцарию (тестовый режим Берлина)
        MeshBuilder mbi;
        mbi.init(isl::IX - 460.0f, isl::IZ - 320.0f, isl::IX + 660.0f, isl::IZ + 320.0f, 160.0f);
        buildIsland(city, mbi);
        tris += mbi.triCount;
        uploadWorld(mbi);
        }
        memMark("island uploaded");
        if (ber::layout().ok) {             // шаг 5.30: Берлин - отдельная сетка
            MeshBuilder mbb;
            mbb.init(ber::BX - 760.0f, ber::BZ - 680.0f, ber::BX + 780.0f, ber::BZ + 860.0f, 160.0f);
            buildBerlin(city, mbb);
            printf("BERLIN mesh: %ld triangles\n", (long)mbb.triCount);
            tris += mbb.triCount;
            uploadWorld(mbb);
        }
        memMark("berlin uploaded");
        if (bj::layout().ok && !argOnlyBer) {   // шаг 5.32: Пекин - отдельная сетка
            MeshBuilder mbj;
            mbj.init(bj::JX - 800.0f, bj::JZ - 940.0f, bj::JX + 840.0f, bj::JZ + 740.0f, 160.0f);
            buildBeijing(city, mbj);
            printf("BEIJING mesh: %ld triangles\n", (long)mbj.triCount);
            tris += mbj.triCount;
            uploadWorld(mbj);
        }
        if (!argOnlyBer) {                  // шаг 5.45: Швейцария - рельеф долины, река, деревня
            MeshBuilder msw;
            msw.init(sw::SX - 3600.0f, sw::SZ - 3600.0f, sw::SX + 3600.0f, sw::SZ + 3600.0f, 240.0f);
            sw::build(msw);
            if (!gTerrTex.id && sw::hasTerrain()) {       // шаг 5.52: карта гор для шейдера - наклоны и лощины из карты высот
                int tn = 0;
                Image ti = sw::terrainImage(tn);
                if (ti.data) {
                    if (mobile && tn > 1024) ImageResize(&ti, 1024, 1024);
                    gTerrTex = LoadTextureFromImage(ti); UnloadImage(ti);
                    GenTextureMipmaps(&gTerrTex);
                    SetTextureWrap(gTerrTex, TEXTURE_WRAP_CLAMP);
                    SetTextureFilter(gTerrTex, TEXTURE_FILTER_TRILINEAR);
                }
            }
            printf("SWISS mesh: %ld triangles\n", (long)msw.triCount);
            tris += msw.triCount;
            uploadWorld(msw);
        }
    }
#if defined(__GLIBC__)
    malloc_trim(0);                     // шаг 5.34: временные массивы постройки мира возвращаем системе
#endif
    memMark("beijing uploaded");
    TraceLog(LOG_WARNING, "ShopSim: %d зданий, %d дорог, %d объектов, %ld треугольников, %d пакетов, %d копий 3D-моделей, %d помещений",
             (int)city.buildings.size(), (int)city.roads.size(), (int)city.objs.size(), tris, (int)gChunks.size(), mdl::count(), (int)city.premises.size());
    memMark("before catalog");
    shop.loadCatalog(gAssets + "items.txt");
    // на телефоне сохранение лежит в личной папке приложения (вложенных папок там нет)
    shop.wantStart = argStarter;
    // ------------------------------------------------------------ шаг 5.8: меню
    // Игра больше не начинается сразу: сначала главное меню (продолжить / новая игра со сложностью и временем года / настройки).
    // С ключами командной строки (снимки, проверки) меню пропускается; --menu N показывает его принудительно.
    loadSettings();
    gGrassSet = gSet.grass; gPomOn = gPomArg && gSet.gfx >= 1;
    if (argTrees >= 0) gSet.trees = argTrees;
    mdl::treeQ = gSet.trees;
    const char* savePath = android ? "shopsim_save.txt" : "save/shopsim_save.txt";
    for (int i = 1; i < argc && wantMenu == 1; i++) {
        std::string a = argv[i];
        if (a == "--size") { i += 2; continue; }
        if (a == "--noshadows" || a == "--nomsaa" || a == "--touch") continue;
        wantMenu = 0;                                   // любой другой ключ - это проверка или снимок: сразу в игру
    }
    int menuDiff = 1, menuSeason = 0;
    // kind: 0 - главное меню (ответ: 0 продолжить, 1 новая игра, 2 выход), 1 - пауза в игре (0 вернуться, 2 сохранить и выйти)
    auto runMenu = [&](int kind, int page0, Texture2D* back) -> int {
        int page = page0 == 4 ? 3 : page0;                // (--mainmenu 4 - сразу ввод имени, для снимка) 0 главная, 1 новая игра, 2 настройки, 3 ввод имени в сети (шаг 5.58)
        std::string nameBuf; textin::Kb nameKb; bool keyWait = false;
        bool hasSave = false;
        { std::string tmp; hasSave = plat::readText(savePath, tmp) && tmp.size() > 20; }
        if (!android) EnableCursor();
        float t = 0, clock = 17.5f * 60;
        int shown = -1, frames = 0, result = -1;
        bool dragSens = false;
        env::State keep = env::S;
        while (result < 0) {
            if (WindowShouldClose()) { result = 2; break; }
            float dt = std::min(GetFrameTime(), 0.05f);
            t += dt; frames++;
            if (kind == 0) { snd::radio(0.4f, 0); snd::music(-1, 0, 0.5f); }     // шаг 5.18: музыка в главном меню
            plat::beginFrame();
            int SW = GetScreenWidth(), SH = GetScreenHeight();
            float k = std::clamp(SH / 720.0f, 0.75f, 2.2f);
            Vector2 mp = plat::pos();
            bool click = false; Vector2 cp = {-1, -1};
            auto hit = [&](Rectangle r) { return plat::pressedIn(r); };
            (void)click; (void)cp;
            // ---- фон
            BeginDrawing();
            if (kind == 0) {             // главное меню: облёт района в выбранное время года
                if (shown != menuSeason) {
                    shown = menuSeason;
                    env::reset(menuSeason, 777u);
                    env::S.kind = menuSeason == 2 ? env::SNOW : (menuSeason == 1 ? env::CLOUDY : env::CLEAR);
                    env::S.left = 1e9f; env::S.forced = env::S.kind;
                    if (menuSeason == 1) clock = 15.0f * 60; else if (menuSeason == 2) clock = 13.0f * 60; else if (menuSeason == 3) clock = 16.0f * 60; else clock = 18.6f * 60;
                    for (int i = 0; i < 30; i++) env::update(1.0f, menuSeason == 1 ? 4 : 1, clock, -1);
                }
                env::update(dt, menuSeason == 1 ? 4 : 1, clock, -1);
                takeEnv();
                float a = t * 0.035f + 0.6f;
                Vector3 target = {40, 8, -120};
                ViewParams vp;
                vp.camPos = {target.x + std::cos(a) * 210, 62 + 10 * std::sin(t * 0.05f), target.z + std::sin(a) * 210};
                vp.view = MatrixLookAt(vp.camPos, target, {0, 1, 0});
                vp.proj = MatrixPerspective(58 * DEG2RAD, (double)SW / SH, 0.5, 6000.0); gFarClip = 6000.0f;
                vp.shadowExtent = 260; vp.shadowFocus = target;
                gIndoor = false;
                if (gShadows) { EndDrawing(); renderShadowMap(vp); BeginDrawing(); }
                ClearBackground({(unsigned char)(std::min(1.0f, gSky.horizon.x) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.y) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.z) * 255), 255});
                SceneExtra ex; ex.people = false;
                gFx.trail = false;
                renderScene(vp, t, ex);
                DrawRectangleGradientH(0, 0, (int)(SW * 0.62f), SH, {8, 11, 16, 215}, {8, 11, 16, 0});
            } else {
                ClearBackground({16, 19, 24, 255});
                if (back && back->id) DrawTexturePro(*back, {0, 0, (float)back->width, (float)back->height}, {0, 0, (float)SW, (float)SH}, {0, 0}, 0, {120, 125, 135, 255});
                DrawRectangleGradientH(0, 0, (int)(SW * 0.62f), SH, {8, 11, 16, 225}, {8, 11, 16, 60});
            }
            // ---- панель
            float x = 64 * k, y = 70 * k, bw = 330 * k, bh = 46 * k, gap = 12 * k;
            auto button = [&](Rectangle r, const char* label, bool accent, bool on = false) {
                bool hot = !plat::touch && CheckCollisionPointRec(mp, r);
                Color bg = on ? Color{70, 150, 100, 235} : accent ? Color{52, 120, 84, 235} : Color{36, 44, 56, 225};
                if (hot) bg = {(unsigned char)std::min(255, bg.r + 22), (unsigned char)std::min(255, bg.g + 22), (unsigned char)std::min(255, bg.b + 22), 245};
                ui::face(r, bg, hot);
                textCentered(label, r.x + r.width / 2, r.y + r.height / 2, 19 * k, {240, 244, 240, 255}, accent || on);
                return hit(r);
            };
            if (page == 3) {
            } else if (page == 2) {            // шаг 5.20: настройки в две колонки, заголовок мельче - всё помещается на экране телефона
                y = 30 * k;
                text("Настройки", x, y, 34 * k, {244, 244, 238, 255}, true);
                y += 58 * k;
            } else {
                text("ShopSim", x, y, 58 * k, {244, 244, 238, 255}, true);
                text(kind == 0 ? "симулятор магазина · Самара" : "пауза", x + 3 * k, y + 60 * k, 19 * k, {186, 198, 210, 255});
                y += 118 * k;
            }
            if (page == 3) {            // шаг 5.58: ввод имени в сети
                y = 30 * k;
                text("Имя в сети", x, y, 34 * k, {244, 244, 238, 255}, true); y += 58 * k;
                text("Имя видят другие игроки над вашей головой. До 22 латинских или 11 русских букв.", x, y, 15 * k, {186, 198, 210, 255}); y += 30 * k;
                const Rectangle fr = {x, y, 520 * k, 50 * k};
                DrawRectangleRounded(fr, 0.2f, 6, {250, 250, 244, 255});
                DrawRectangleRoundedLinesEx(fr, 0.2f, 6, 2 * k, {60, 200, 110, 255});
                text((nameBuf + (std::fmod(GetTime(), 1.0) < 0.5 ? "|" : "")).c_str(), fr.x + 14 * k, fr.y + 12 * k, 24 * k, {20, 24, 30, 255}, true);
                y += 62 * k;
                bool done = textin::keys(nameBuf, 22);
                if (textin::panel(nameKb, nameBuf, 22, {x, y, 520 * k, 6 * 44 * k}, true)) done = true;
                y += 6 * 44 * k + 10 * k;
                if (!plat::touch) text("Можно печатать с клавиатуры. Enter — готово, Esc — отмена.", x, y, 14 * k, {170, 180, 192, 255});
                if (done) {
                    while (!nameBuf.empty() && nameBuf.back() == ' ') nameBuf.pop_back();
                    while (!nameBuf.empty() && nameBuf.front() == ' ') nameBuf.erase(nameBuf.begin());
                    if (!nameBuf.empty()) { gSet.nick = nameBuf; saveSettings(); }
                    page = 2;
                } else if (plat::back() && frames > 3) page = 2;
            } else if (page == 0) {
                if (kind == 0) {
                    if (hasSave) { if (button({x, y, bw, bh}, "Продолжить", true)) result = 0; y += bh + gap; }
                    if (button({x, y, bw, bh}, "Новая игра", !hasSave)) page = 1;
                    y += bh + gap;
                } else {
                    if (button({x, y, bw, bh}, "Вернуться в игру", true)) result = 0;
                    y += bh + gap;
                }
                if (button({x, y, bw, bh}, "Настройки", false)) page = 2;
                y += bh + gap;
                if (button({x, y, bw, bh}, kind == 0 ? "Выход" : "Сохранить и выйти", false)) result = 2;
                y += bh + gap * 2;
                if (kind == 0) {
                    text(TextFormat("версия %s", SHOPSIM_VERSION), x + 2 * k, SH - 34 * k, 14 * k, {150, 160, 172, 255});
                    if (hasSave) text("Игра сохраняется сама: при выходе и каждый игровой день.", x + 2 * k, y, 14 * k, {170, 180, 192, 255});
                } else if (plat::back() && frames > 3) result = 0;
            } else if (page == 1) {
                static const char* DN[3] = {"Лёгкая", "Обычная", "Сложная"};
                static const char* DD[3] = {
                    "650 000 ₽ на старте · аренда на 20 % дешевле\nпокупатели терпимее к ценам, их больше",
                    "400 000 ₽ на старте · обычная аренда\nвыйти в прибыль непросто",
                    "260 000 ₽ на старте · аренда на 25 % дороже\nпокупатели придирчивы к ценам, их меньше"};
                text("Сложность", x, y, 17 * k, {200, 210, 222, 255}, true);
                y += 28 * k;
                float sw3 = (bw + 110 * k - 2 * gap) / 3;
                for (int i = 0; i < 3; i++)
                    if (button({x + i * (sw3 + gap), y, sw3, bh}, DN[i], false, menuDiff == i)) menuDiff = i;
                y += bh + 10 * k;
                text(DD[menuDiff], x, y, 15 * k, {214, 222, 230, 255});
                y += 52 * k;
                text("Время года в начале игры", x, y, 17 * k, {200, 210, 222, 255}, true);
                y += 28 * k;
                float sw4 = (bw + 110 * k - 3 * gap) / 4;
                for (int i = 0; i < 4; i++)
                    if (button({x + i * (sw4 + gap), y, sw4, bh}, env::seasonName(i), false, menuSeason == i)) menuSeason = i;
                y += bh + 10 * k;
                static const char* SD[4] = {"15 июля. Тепло, изредка дожди и грозы.", "23 сентября. Листья желтеют, часто дождь.", "10 января. Снег, мороз, короткий день.", "8 апреля. Тает снег, сыро, деревья ещё голые."};
                text(SD[menuSeason], x, y, 15 * k, {214, 222, 230, 255});
                y += 24 * k;
                text("Игровой день = 5 календарных: год проходит за 72 игровых дня.", x, y, 14 * k, {170, 180, 192, 255});
                y += 40 * k;
                if (button({x, y, bw * 0.62f, bh}, "Начать игру", true)) result = 1;
                if (button({x + bw * 0.62f + gap, y, bw * 0.38f + 110 * k - gap, bh}, "Назад", false) || (plat::back() && frames > 3)) page = 0;
                y += bh + 12 * k;
                if (hasSave) text("Прежнее сохранение будет заменено новым.", x, y, 14 * k, {240, 190, 120, 255});
            } else {
                static const char* GN[3] = {"низкая", "средняя", "высокая"};
                static const char* PN[3] = {"не рисовать", "мало", "много"};
                float lw = 230 * k, vw = 210 * k;
                bool changed = false;
                auto row = [&](const char* label, const char* value) {
                    text(label, x, y + 12 * k, 17 * k, {226, 232, 238, 255});
                    bool c = button({x + lw, y, vw, bh * 0.9f}, value, false);
                    y += bh * 0.9f + 7 * k;
                    return c;
                };
                const float yTop = y, xLeft = x;
                text("Графика", x, y, 17 * k, {200, 210, 222, 255}, true); y += 28 * k;
                if (row("Качество", GN[gSet.gfx])) { gSet.gfx = (gSet.gfx + 1) % 3; changed = true; }
                {
                    static const char* SCN[4] = {"авто (под скорость)", "100 %", "75 %", "50 %"};
                    if (row("Разрешение 3D", SCN[gSet.scale])) { gSet.scale = (gSet.scale + 1) % 4; changed = true; }
                }
                if (row("Тени", gSet.shadows ? "включены" : "выключены")) { gSet.shadows = !gSet.shadows; changed = true; }
                if (row("Трава на газонах", gSet.grass ? "включена" : "выключена")) { gSet.grass = !gSet.grass; changed = true; }
                if (row("Дождь и снег в воздухе", PN[gSet.precip])) { gSet.precip = (gSet.precip + 1) % 3; changed = true; }
                {
                    static const char* SN3[3] = {"плоский", "объёмный", "объёмный, подробный"};
                    if (row("Снег на земле", SN3[gSet.snow3d])) { gSet.snow3d = (gSet.snow3d + 1) % 3; changed = true; }
                    if (row("Отражения в лужах", gSet.refl ? "включены" : "выключены")) { gSet.refl = !gSet.refl; changed = true; }
                    if (row("Объёмный свет (лучи)", gSet.vol ? "включён" : "выключен")) { gSet.vol = !gSet.vol; changed = true; }
                    if (row("Улучшенная графика", gSet.fx ? "включена" : "выключена")) { gSet.fx = !gSet.fx; changed = true; }
                    if (row("Следы времени", gSet.wear ? "включены" : "выключены")) { gSet.wear = !gSet.wear; changed = true; }
                    if (row("Плёнка: зерно и тон", gSet.film ? "включена" : "выключена")) { gSet.film = !gSet.film; changed = true; }
                }
                if (row("Миникарта", gSet.mini ? "показывать" : "скрыть")) { gSet.mini = !gSet.mini; changed = true; }
                const float yLeftEnd = y;
                x = xLeft + lw + vw + 70 * k; y = yTop;          // вторая колонка
                text("Управление", x, y, 17 * k, {200, 210, 222, 255}, true); y += 28 * k;
                {   // чувствительность обзора: ползунок
                    text("Скорость обзора", x, y + 12 * k, 17 * k, {226, 232, 238, 255});
                    Rectangle bar = {x + lw, y + bh * 0.45f - 4 * k, vw, 8 * k};
                    Rectangle grab = {bar.x - 10 * k, y, bar.width + 20 * k, bh * 0.9f};
                    if (hit(grab)) dragSens = true;
                    if (!plat::down()) { if (dragSens) changed = true; dragSens = false; }
                    if (dragSens) gSet.sens = std::clamp(0.3f + (mp.x - bar.x) / bar.width * 2.2f, 0.3f, 2.5f);
                    float f = (gSet.sens - 0.3f) / 2.2f;
                    DrawRectangleRounded(bar, 0.5f, 4, {50, 60, 74, 235});
                    DrawRectangleRounded({bar.x, bar.y, bar.width * f, bar.height}, 0.5f, 4, {80, 170, 115, 255});
                    DrawCircleV({bar.x + bar.width * f, bar.y + bar.height / 2}, 10 * k, {235, 240, 236, 255});
                    text(TextFormat("%d %%", (int)std::lround(gSet.sens * 100)), bar.x + bar.width + 18 * k, y + 12 * k, 16 * k, {214, 222, 230, 255});
                    y += bh * 0.9f + 9 * k;
                }
                if (row("Обзор по вертикали", gSet.invY ? "наоборот" : "обычный")) { gSet.invY = !gSet.invY; changed = true; }
                // шаг 5.47: ULTRA-деревья - объёмные кроны на сотни метров (с высоты и вдали деревья не превращаются в плоские картинки)
                if (row("Деревья вдали", gSet.trees ? "ULTRA (без предела)" : "обычные")) { gSet.trees = 1 - gSet.trees; changed = true; }
                // шаг 5.56: игра по локальной сети - включается здесь; имя выбирается из списка (на телефоне нет клавиатуры)
                if (row("Игра по сети (Wi-Fi)", gSet.lan ? (mp::on() ? TextFormat("включена · игроков рядом: %d", mp::count()) : "нет сети") : "выключена")) { gSet.lan = !gSet.lan; changed = true; }
                // шаг 5.58: имя игрок вписывает сам (клавиатура ПК или клавиатура на экране), а не выбирает из списка
                if (row("Имя в сети", gSet.nick.empty() ? mp::NAMES[gSet.name % mp::NAME_COUNT] : gSet.nick.c_str())) { nameBuf = gSet.nick.empty() ? std::string(mp::NAMES[gSet.name % mp::NAME_COUNT]) : gSet.nick; page = 3; while (GetCharPressed() > 0) {} }
                if (!plat::touch) {
                    if (row("Голос: клавиша (держать)", keyWait ? "нажмите клавишу…" : textin::keyName(gSet.voiceKey))) keyWait = !keyWait;
                    else if (keyWait) { const int kq = GetKeyPressed(); if (kq == KEY_ESCAPE) keyWait = false; else if (kq >= 32 && kq <= 348) { gSet.voiceKey = kq; keyWait = false; changed = true; } }
                }
                { static const char* VV[4] = {"выключен", "тихо", "обычно", "громко"};
                  if (row("Голоса других игроков", VV[gSet.voiceVol])) { gSet.voiceVol = (gSet.voiceVol + 1) % 4; changed = true; } }      // своё имя и внешность - в телефоне, «Сеть»
                if (gSet.scale == 0) {
                    text("Разрешение 3D «авто»: при просадке кадров", x, y + 6 * k, 14 * k, {170, 180, 192, 255});
                    text("картинка рисуется мельче, интерфейс остаётся чётким.", x, y + 26 * k, 14 * k, {170, 180, 192, 255});
                }
                x = xLeft; y = yLeftEnd + 8 * k;
                if (changed) { saveSettings(); mdl::treeQ = gSet.trees; gWearSet = gSet.wear; gFilmSet = gSet.film; gFxSet = gSet.fx && gSet.gfx >= 1; gVolOn = gSet.vol && gSet.gfx >= 1; gGrassSet = gSet.grass; gPomOn = gPomArg && gSet.gfx >= 1; gSnowWant = gSet.snow3d; snowMeshSetup(gSnowWant); gReflOn = gSet.refl; gPrecipK = gSet.precip == 0 ? 0.0f : gSet.precip == 1 ? 0.45f : 1.0f; gPrecipOn = gSet.precip > 0; if (kind == 0) gShadows = gSet.shadows && gSet.gfx >= 1 && !argNoShadows; }
                if (button({x, y, bw * 0.5f, bh}, "Готово", true) || (plat::back() && frames > 3)) page = 0;
            }
            EndDrawing();
            if (shotPath && frames >= shotFrames) {
                Image im = LoadImageFromScreen();
                ExportImage(im, shotPath);
                UnloadImage(im);
                result = 3;
            }
        }
        if (kind == 0) { env::S = keep; }
        return result;
    };
    if (!argNoSound && !argSndDump) {                               // шаг 5.16: звук; шаг 5.18: до меню - в нём играет музыка
        snd::init(gAssets.c_str());
        TraceLog(LOG_WARNING, "SND files=%d tracks=%d", snd::files(), snd::tracks());
    }
    if (wantMenu && argMenuPage != 3) {
        plat::setTick(nullptr);
        if (argDiff >= 0) menuDiff = argDiff;
        if (argSeason >= 0) menuSeason = argSeason;
        int r = runMenu(0, argMenuPage, nullptr);
        if (r >= 2) { CloseWindow(); return 0; }
        if (r == 1) { newGame = true; shop.wantDifficulty = menuDiff; shop.wantSeason = menuSeason; }
    } else if (argDiff >= 0) shop.wantDifficulty = argDiff;
    if (argSeason >= 0) shop.wantSeason = argSeason;
    if (argWeather >= 0) env::S.forced = argWeather;
    hall::init(&city);          // шаг 5.10: подъезды жилых домов
    if (argSndDump) { int nt = snd::checkTracks(gAssets.c_str()), nf = snd::checkFiles(gAssets.c_str()); printf("SNDDUMP %s tracks=%d files=%d\n", snd::dump(argSndDump) ? "ok" : "fail", nt, nf); fflush(stdout); }
    shop.autoTill = argAutoTill;
    shop.demoTill = argDemoTill;
    shop.demoGate = argDemoGate;
    jobs::init(&city);          // шаг 5.9: телефон и подработка (до загрузки сохранения)
    shop.signPaint = [](int slot, const std::string& text, int style) { return paintOwnSign(gTex[M_SIGNS], slot, text, style); };
    shop.netNew = newGame && (gSet.lan || argLan);        // шаг 5.57: новая игра по сети - капитал пополам, стартовое помещение у каждого своё
    shop.netSeed = argNetSeed >= 0 ? (unsigned)argNetSeed : (unsigned)time(nullptr) * 2654435761u >> 8;
    shop.init(&city, &signCells, android ? "shopsim_save.txt" : "save/shopsim_save.txt", newGame, !argNoStart);
    if (newGame) { snow::resetDyn(); homes::reset(); }        // шаг 5.18: в новой игре ничего не расчищено (шаг 5.54: и дома не куплены)
    hall::homeInit(&shop, newGame);       // шаг 5.15: своя квартира и её обстановка
    own::init(&city, &shop, newGame);     // шаг 5.16: машины игрока
    if (argMoney >= 0) shop.money = argMoney;
    if (argClock >= 0) shop.clockMin = std::clamp(argClock * 60.0f, 0.0f, 1439.0f);
    if (argDay > 0) shop.day = argDay;
    if (argWeather >= 0) { env::force(argWeather); for (int i = 0; i < 40; i++) env::update(1.0f, shop.day, shop.clockMin, timeMode); }
    shop.streetMud = std::clamp(std::max(std::max(env::S.wet * 0.9f, env::S.rain), env::S.snow * 0.8f), 0.0f, 1.0f);
    shop.streetSlush = env::S.snow;
    if (argXp >= 0) shop.xp = argXp;
    if (argGroups >= 0) shop.groups = (unsigned)argGroups | 1u;
    shop.panelOpen = argPanel;
    shop.freeBuy = argFreeBuy || argCat >= 0 || !argPick.empty();
    gShopForPause = &shop;
    plat::setPauseHook([]() { if (gShopForPause) gShopForPause->save(); });     // свернули игру - сохраняемся
    plat::setTick(nullptr);

    // --- подписи улиц для плана
    std::vector<Label> labels;
    for (const Road& r : city.roads) {
        if (r.name.empty() || r.cls > 3 || r.pts.size() < 2) continue;
        float len = 0;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) len += std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z);
        if (len < 60) continue;
        float half = len / 2, acc = 0;
        V2 mid = r.pts[0];
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            float l = std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z);
            if (acc + l >= half) { float t = (half - acc) / l; mid = {r.pts[i].x + (r.pts[i + 1].x - r.pts[i].x) * t, r.pts[i].z + (r.pts[i + 1].z - r.pts[i].z) * t}; break; }
            acc += l;
        }
        bool dup = false;
        for (auto& l : labels)
            if (l.text == r.name && std::hypot(l.x - mid.x, l.z - mid.z) < 320) { dup = true; break; }
        if (!dup) labels.push_back({mid.x, mid.z, r.name, r.cls});
    }

    // --- стартовая точка: тротуар/двор ближе к центру
    Vector3 player = {0, 1.7f, 0};
    {
        float best = 1e9f;
        for (const Road& r : city.roads) {
            if (r.cls != 6 && r.cls != 4) continue;
            for (auto& p : r.pts) {
                float d = std::hypot(p.x, p.z);
                if (d < best && city.inPlay(p.x, p.z, 5.0f) && !city.blocked(p.x, p.z, 0.5f)) { best = d; player.x = p.x; player.z = p.z; }
            }
        }
    }
    float yaw = 0.6f, pitch = -0.05f;           // пешеход
    Vector3 flyPos = {player.x, 60, player.z + 80};
    float flyYaw = 0, flyPitch = -0.45f, flySpeed = 30;
    float mapX = 0, mapZ = 0, mapSize = std::max(city.maxx - city.minx, city.maxz - city.minz) * 1.05f;
    int mode = startMode;
    if (argPos) {
        if (mode == MODE_WALK) { player = {aX, 1.7f, aZ}; }
        else if (mode == MODE_FLY) { flyPos = {aX, aY, aZ}; }
        else { mapX = aX; mapZ = aZ; }
    }
    if (argLook) { yaw = flyYaw = aYaw * DEG2RAD; pitch = flyPitch = aPitch * DEG2RAD; }
    if (aMapSize > 0) mapSize = aMapSize;
    int premiseCursor = -1;
    if (argPremise < 0 && !argPos && shop.ownedLot() >= 0) {        // игра начинается у дверей своего магазина
        premiseCursor = shop.ownedLot();
        const Premise& p = city.premises[premiseCursor];
        float d = 7.0f;
        for (int k = 0; k < 8 && city.blocked(p.door.x + p.n.x * d, p.door.z + p.n.z * d, 0.4f); k++) d -= 0.5f;
        player.x = p.door.x + p.n.x * d + p.n.z * 1.2f; player.z = p.door.z + p.n.z * d - p.n.x * 1.2f;
        if (!argLook) { yaw = std::atan2(p.door.x - player.x, -(p.door.z - player.z)); pitch = 0.02f; }
        flyPos = {player.x + p.n.x * 30, 30, player.z + p.n.z * 30};
        if (!argLook) flyYaw = yaw;
    }
    if (argPremise < 0 && (argEnter || argEdit || argBack > 0) && shop.startLot >= 0) argPremise = shop.startLot;      // шаг 5.35: --enter без --premise - свой стартовый магазин
    if (argPremise >= 0 && argPremise < (int)city.premises.size()) {
        premiseCursor = argPremise;
        if (!argPos) { shop.teleportTo(argPremise, player, yaw); if (argLook) yaw = aYaw * DEG2RAD; }
        if (argBack > 0) {      // для снимков: встать напротив входа на заданном расстоянии
            const Premise& p = city.premises[argPremise];
            player.x = p.door.x + p.n.x * argBack - p.n.z * argSide; player.z = p.door.z + p.n.z * argBack + p.n.x * argSide;
            yaw = std::atan2(p.door.x - player.x, -(p.door.z - player.z));
            if (mode == MODE_FLY) { flyPos = {player.x, aY > 0 ? aY : 12.0f, player.z}; flyYaw = yaw; }
        }
        if (argRent) shop.rent(argPremise);
        if (argBuy) { shop.money = std::max(shop.money, (long long)city.premises[argPremise].price + 500000); shop.buy(argPremise); }
        if (argEnter || argEdit) {
            float y0 = yaw;
            shop.enter(argPremise, player, yaw);
            if (argLook) yaw = y0;
            if (argPos) { player.x = aX; player.z = aZ; }
            if (argLpos) shop.localSpot(aLx, aLy, player);
            if (argLat) { Vector3 t = player; shop.localSpot(aTx, aTy, t); yaw = std::atan2(t.x - player.x, -(t.z - player.z)); }
            if (argDemo) {
                shop.demoLayout();
                int n = shop.demoItems();
                TraceLog(LOG_INFO, "demo: предметов %d, с нарушениями %d", n, shop.checkItems());
                printf("DEMO items=%d bad=%d\n", n, shop.checkItems());
            }
            if (argDept) shop.demoDept(argDept);
            if (argKiosk) shop.debugKiosk(argKiosk);
            shop.autoCook = argAutoCook;
            if (argFin[0] >= 0 || argFin[1] >= 0 || argFin[2] >= 0) shop.debugFinish(argFin[0], argFin[1], argFin[2]);
            if (argFac[0] >= 0) shop.debugFacade(argFac[0], argFac[1], argFac[2], argFac[3]);
            if (argExtend > 0) shop.debugExtend(argExtend);
            if (argMgrFit >= 0) shop.debugMgr(argMgrFit);
            if (argResto >= 0) shop.debugResto(argResto);
            if (argDirt > 0) shop.debugDirt(argDirt);
            if (argHire) { shop.lots[argPremise].staff = (unsigned)argHire & 511u; shop.crewFix(shop.lots[argPremise]); }
            if (argBakeTest) shop.debugBake();
            if (argMcat >= 0) shop.marketCat(argMcat);
            if (argMarkup >= 0) shop.setMarkup(argMarkup);
            if (argAds) { shop.money += 100000; if (argAds & 1) shop.adBuy(argPremise, 0); if (argAds & 2) shop.adBuy(argPremise, 1); printf("ADS fly=%d radio=%d day=%d flow=%.2f\n", shop.lots[argPremise].adFly, shop.lots[argPremise].adRadio, shop.day, shop.adFlow(argPremise)); }
            if (argOpen) {
                bool ok = shop.setOpen(true);
                if (!ok) printf("SIM refused: %s\n", shop.toastText().c_str());
                long long m0 = shop.money;
                shop.simTest = argSimTest;
                shop.autoTill = !argTillTest; shop.tillBot = argTillTest; shop.tillStop = argTillStop;      // старые автотесты торговли - с прежней кассой
                if (argTheft >= 0) shop.theftK = argTheft;
                int checks = argSim > 0 ? shop.simRun(argSim, player) : 0;
                if (argSim > 0) printf("THEFTTEST tried=%d stolen=%d stopped=%d loss=%lld\n", shop.theftTried, shop.theftDone, shop.theftCaught, shop.theftTotal);
                shop.autoTill = argAutoTill; shop.tillBot = false;
                if (argTillTest && shop.tillUi()) { player.x = shop.tillSpot.x; player.z = shop.tillSpot.z; }
                if (argTillTest) {  }
                const Lot& tl = shop.lots[argPremise];
                printf("SIM open=%d seconds=%.0f checks=%d lost=%d revenue=%lld cogs=%lld rating=%.2f money+=%lld\n", (int)ok, argSim, checks, tl.lost,
                       (long long)tl.revenue, (long long)tl.cogs, tl.rating, (long long)(shop.money - m0));
                printf("SIMINFO %s\n", shop.simInfo().c_str());
                if (argResto >= 0) shop.restoTest();
                if (argThiefHold >= 0) { shop.holdTest(argThiefHold); if (argThiefHold == 1 || argThiefHold == 2) { player.x = shop.tillSpot.x; player.z = shop.tillSpot.z; yaw = shop.tillSpot.y; } }
                fflush(stdout);
            }
            if (argPc >= 70) { shop.pc = 7; shop.staffPick = argPc - 70; }      // шаг 5.43: 70 + должность - сразу экран заявок
            else if (argPc) shop.pc = argPc;
            if (argEdit) shop.openEditor(argEdit == 2);
            if (argEdit && (argItems || argCat >= 0 || !argPick.empty())) shop.itemsMode(argCat, argPick);
            if (argEdit && argFinTab) shop.finishMode();
            if (argEdit && argFac[0] >= 0) shop.facadeMode();
        }
        if (argOut && !argEdit) {
            const Premise& p = city.premises[argPremise];
            float d = argBack > 0 ? argBack : 6.0f;
            player.x = p.door.x + p.n.x * d - p.n.z * argSide; player.z = p.door.z + p.n.z * d + p.n.x * argSide;
            if (!argLook) yaw = std::atan2(p.door.x - player.x, -(p.door.z - player.z));
            if (mode == MODE_FLY) { flyPos = {player.x, aY > 0 ? aY : 12.0f, player.z}; flyYaw = yaw; }
        }
    }
    if (!shop.editor) shop.track(player);
    if (argLoan >= 0) shop.bankTest(argLoan, argDays, argBroke);       // шаг 5.24: автотест кредита
    if (argPropTest) {                                                  // шаг 5.26: хитбоксы не должны отрезать входы, остановки и помещения
        const float CS = 0.5f;
        int W = (int)((city.px1 - city.px0) / CS) + 1, H = (int)((city.pz1 - city.pz0) / CS) + 1;
        auto flood = [&](bool props, std::vector<unsigned char>& g) {
            g.assign((size_t)W * H, 0);                                 // 0 не проверено, 1 занято, 2 достигнуто
            auto cell = [&](float x, float z) { return (int)((z - city.pz0) / CS) * W + (int)((x - city.px0) / CS); };
            std::vector<int> q;
            int s0 = cell(player.x, player.z);
            q.push_back(s0); g[s0] = 2;
            for (size_t h = 0; h < q.size(); h++) {
                int c = q[h], cx = c % W, cz = c / W;
                static const int DX[4] = {1, -1, 0, 0}, DZ[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; k++) {
                    int nx = cx + DX[k], nz = cz + DZ[k];
                    if (nx < 0 || nz < 0 || nx >= W || nz >= H) continue;
                    int n = nz * W + nx;
                    if (g[n]) continue;
                    float x = city.px0 + (nx + 0.5f) * CS, z = city.pz0 + (nz + 0.5f) * CS;
                    bool solid = city.blocked(x, z, 0.4f) || (props && city.propHit(x, z, 0.3f));
                    g[n] = solid ? 1 : 2;
                    if (!solid) q.push_back(n);
                }
            }
            return (int)q.size();
        };
        std::vector<unsigned char> g0, g1;
        int n0 = flood(false, g0), n1 = flood(true, g1);
        auto near = [&](const std::vector<unsigned char>& g, float x, float z, float r) {
            int k = (int)(r / CS) + 1, cx = (int)((x - city.px0) / CS), cz = (int)((z - city.pz0) / CS);
            for (int dz = -k; dz <= k; dz++) for (int dx = -k; dx <= k; dx++) {
                int nx = cx + dx, nz = cz + dz;
                if (nx < 0 || nz < 0 || nx >= W || nz >= H || dx * dx + dz * dz > k * k) continue;
                if (g[(size_t)nz * W + nx] == 2) return true;
            }
            return false;
        };
        int cut[3] = {0, 0, 0}, tot[3] = {0, 0, 0};
        auto check = [&](int kind, float x, float z, float r, const char* what) {
            if (!city.inPlay(x, z, 3.0f) || !near(g0, x, z, r)) return;
            tot[kind]++;
            if (!near(g1, x, z, r)) { cut[kind]++; if (cut[kind] <= 6) printf("PROPTEST cut %s at %.1f %.1f\n", what, x, z); }
        };
        for (const Premise& p : city.premises) check(0, p.door.x + p.n.x * 1.5f, p.door.z + p.n.z * 1.5f, 1.2f, "premise");
        for (const Obj& o : city.objs) {
            if (o.type == "entrance") check(1, o.x, o.z, 2.5f, "entrance");
            else if (o.type == "busstop") check(2, o.x, o.z, 3.0f, "busstop");
        }
        int bad = cut[0] + cut[1] + cut[2];
        printf("PROPTEST colliders=%d cells_free=%d -> %d (%.1f%% занято предметами) premises=%d/%d entrances=%d/%d stops=%d/%d cut=%d result=%s\n", (int)city.cols.size(), n0, n1,
               100.0f * (n0 - n1) / std::max(1, n0), tot[0] - cut[0], tot[0], tot[1] - cut[1], tot[1], tot[2] - cut[2], tot[2], bad, bad ? "FAIL" : "PASS");
    }
    if (argBankWalk && city.hasBank) {                                  // шаг 5.25: автотест - в зал можно войти только через дверь и только днём
        auto walk = [&](float a0, float d0, float da, float dd, int steps, float& a1, float& d1) {
            V2 q = city.bankPt(a0, d0);
            Vector3 pl = {q.x, 1.7f, q.z};
            for (int k = 0; k < steps; k++) {
                float nx = pl.x + (city.bankT.x * da + city.bankN.x * dd) * 0.05f, nz = pl.z + (city.bankT.z * da + city.bankN.z * dd) * 0.05f;
                shop.walkMove(pl, nx, nz);
            }
            city.bankLocal(pl.x, pl.z, a1, d1);
        };
        float a, d; int bad = 0;
        city.bankDoorOpen = true;
        walk(0, 2.0f, 0, 1, 400, a, d);   bool in = d > 10.9f && d < 11.4f;            bad += !in;  printf("BANKWALK door open: d=%.2f (стойка) %s\n", d, in ? "ok" : "BAD");
        walk(0, 10.3f, -1, 0, 400, a, d);  bool w1 = a < -12.4f && a > -12.9f;           bad += !w1;  printf("BANKWALK left wall: a=%.2f %s\n", a, w1 ? "ok" : "BAD");
        walk(0, 10.3f, 1, 0, 400, a, d);   bool w2 = a > 12.4f && a < 12.9f;             bad += !w2;  printf("BANKWALK right wall: a=%.2f %s\n", a, w2 ? "ok" : "BAD");
        walk(-3.0f, 9.5f, 0, -1, 400, a, d); bool w3 = d > 5.6f && d < 6.0f;             bad += !w3;  printf("BANKWALK front wall from inside: d=%.2f %s\n", d, w3 ? "ok" : "BAD");
        walk(5.0f, 2.0f, 0, 1, 400, a, d); bool w4 = d < 4.8f;                          bad += !w4;  printf("BANKWALK facade from street: d=%.2f %s\n", d, w4 ? "ok" : "BAD");
        walk(10.0f, 3.0f, 0, 1, 400, a, d); bool w5 = d < 7.2f;                         bad += !w5;  printf("BANKWALK wing from street: d=%.2f %s\n", d, w5 ? "ok" : "BAD");
        walk(0, 10.0f, 0, -1, 400, a, d);  bool out = d < 3.0f;                         bad += !out; printf("BANKWALK way out: d=%.2f %s\n", d, out ? "ok" : "BAD");
        city.bankDoorOpen = false;
        walk(0, 2.0f, 0, 1, 400, a, d);   bool shut = d < 4.8f;                         bad += !shut; printf("BANKWALK door closed: d=%.2f %s\n", d, shut ? "ok" : "BAD");
        city.bankDoorOpen = true;
        printf("BANKWALK floor: street=%.2f steps=%.2f hall=%.2f\n", city.bankFloor(city.bankPt(0, 3.0f).x, city.bankPt(0, 3.0f).z), city.bankFloor(city.bankPt(0, 4.3f).x, city.bankPt(0, 4.3f).z), city.bankFloor(city.bankPt(0, 8.0f).x, city.bankPt(0, 8.0f).z));
        printf("BANKWALK bad=%d result=%s\n", bad, bad ? "FAIL" : "PASS");
    }
    if (argPitch < 1e8f) pitch = argPitch * DEG2RAD;
    if (argTruckPlan) shop.debugTruckPlan();
    if (!argOrder.empty()) {
        bool ok = shop.orderNow(argOrder, argOrderHere ? -1.0f : 2.0f);
        if (argOrderHere) { for (int k = 0; k < argUnload; k++) shop.debugTruck(1); argUnload = 0; }
        if (argAtTruck) shop.debugAtTruck(player, yaw);
        printf("ORDER ok=%d %s\n", (int)ok, shop.deliveryInfo().c_str());
    }
    if (!argHold.empty()) printf("HOLD ok=%d\n", (int)shop.debugHold(argHold, argHoldOpen));
    else if (argOrder.empty() && verbose) printf("DELIVERY %s\n", shop.deliveryInfo().c_str());
    fflush(stdout);

    if (argZones) {
        for (size_t i = 0; i < shop.zones.size(); i++) {
            const Shop::Zone& z = shop.zones[i];
            const Premise& p = city.premises[i];
            printf("ZONE P%-2d %-9s traffic %3d pop %6.0f flow %.2f | food %.1f chem %.1f stat %.1f dairy %.1f meat %.1f el %.1f bake %.1f cloth %.1f hot %.1f | share food %.2f tol food %.2f\n",
                   (int)i, p.type.c_str(), p.traffic, z.pop, z.flow, z.comp[0], z.comp[1], z.comp[2], z.comp[3], z.comp[4], z.comp[5], z.comp[6], z.comp[7], z.comp[8], shop.zoneShare((int)i, 0), shop.zoneTol((int)i, 0));
        }
        fflush(stdout);
    }
    if (argJobTest) { jobs::selfTest(shop); fflush(stdout); }
    if (argShopTest) { shop.accessTest(true); fflush(stdout); }
    if (argPhone) jobs::setOpen(true);
    if (argHallTest) { hall::selfTest(argHallTest); fflush(stdout); }
    life::init(&city, gAssets);
    bool lifeDbgPending = argLife != 0;
    if (argApp >= 0) jobs::openApp(argApp);
    if (argAppTest) { jobs::appTest(shop); fflush(stdout); }
    bool driveDbgPending = argDrive >= 0;
    static own::In gOwnIn;
    if (argHall == -2) { argHall = hall::homeEntrance(); printf("HOME entrance=%d\n", argHall); }      // --hall -2: подъезд своей квартиры
    if (argHall >= 0 && argHall < hall::count()) {
        hall::enter(argHall, player, yaw, pitch);
        if (argHallFloor == -1000) hall::leave(player, yaw);           // отладка: войти и сразу выйти - игрок стоит у двери снаружи
        else if (argHallFloor != 0) hall::placeAtFloor(argHallFloor, player, yaw);
        for (const std::string& c : argHome) hall::homeDebug(c, player, yaw);
        if (argLook) { yaw += aYaw * DEG2RAD; pitch = aPitch * DEG2RAD; }
    }
    if (argJobTake >= 0) jobs::debugTake(shop, argJobTake, player, yaw);
    if (argAirTest) { air::selfTest(city); fflush(stdout); }
    if (argAirPhase >= 0) air::debugPhase(argAirPhase);
    if (argIslOwn >= 0) for (int k = 0; k < isl::NVILLA; k++) isl::setOwned(k, argIslOwn >> k & 1);
    if (argIslRooms) isl::debugRooms();
    if (argIslFloor > 0) isl::setHotelFloor(argIslFloor);
    if (argIslTest) { isl::selfTest(city); isl::flowTest(city, shop); fflush(stdout); }
    if (argIsl) {
        player = {isl::IX + argIslV[0], 1.7f + std::max(isl::SEA, isl::floorY(isl::IX + argIslV[0], isl::IZ + argIslV[1])), isl::IZ + argIslV[1]};
        yaw = std::atan2(argIslV[2] - argIslV[0], -(argIslV[3] - argIslV[1]));
        pitch = 0.0f;
        mode = MODE_WALK;
    }
    if (argAir && city.hasAir) {
        V2 q = city.airPt(argAirV[0], argAirV[1]), tq = city.airPt(argAirV[2], argAirV[3]);
        player = {q.x, player.y, q.z};
        yaw = std::atan2(tq.x - q.x, -(tq.z - q.z));
        pitch = 0.0f;
        mode = MODE_WALK;
    }
    if (argMgrTest) { shop.debugManager(); fflush(stdout); }
    if (argPlanTest) { shop.planTest(argPlanTest); fflush(stdout); }
    if (argLoadTest > 0) { shop.loadTest(argLoadTest, player); fflush(stdout); }
    if (argCqTest) { cq::selfTest(&shop); fflush(stdout); }
    if (argLowTest) { hw::selfTest(); fflush(stdout); }
    if (argBjTest) {
        bj::selfTest(city);
        const long long m0 = shop.money; const int t0 = isl::ticket();
        isl::setTicket(0); shop.money = 57999; isl::deskBeijing(shop); const bool poor = isl::ticket() == 0;
        shop.money = 60000; isl::deskBeijing(shop); const bool bought = isl::ticket() == 5 && shop.money == 2000;
        const bool gate = isl::gateSamara(shop) && isl::takeFly() == 5 && isl::ticket() == 0;
        float yy = 0; V2 q = bj::arrival(yy); const bool arr = bj::zone(q.x, q.z) && !city.blocked(q.x, q.z, 0.3f);
        isl::setTicket(t0); shop.money = m0;
        printf("BJTEST flow poor=%d bought=%d gate=%d arrival=%d %s\n", (int)poor, (int)bought, (int)gate, (int)arr, poor && bought && gate && arr ? "PASS" : "FAIL");
        fflush(stdout);
    }
    // шаг 5.54: дома на продажу выбираются, когда все карты и подъезды уже готовы
    homes::init(city, [](float x, float z) { return hall::nearEntrance({x, 1.7f, z}) >= 0; });
    if (argHomeTest) { homes::selfTest(shop); homes::yardTest(shop); hall::houseSelfTest(); hall::houseStairTest(); }
    // шаг 5.56: игра по локальной сети
    if (argNetTest) net::selfTest();
    for (const std::string& s : argPeers) net::addPeer(s);
    auto lanName = [&]() { return !argName.empty() ? argName : !gSet.nick.empty() ? gSet.nick : std::string(mp::NAMES[gSet.name % mp::NAME_COUNT]); };
    if (!(gSet.av & 0x80000000u)) {                       // шаг 5.57: внешность ещё не выбирали - случайная, дальше её меняют в телефоне
        ppl::Avatar a; a.sex = GetRandomValue(0, 1);
        for (int q = 0; q < 4; q++) a.part[q] = GetRandomValue(0, std::max(0, ppl::partCount(a.sex, q) - 1));
        a.skin = GetRandomValue(0, 2); a.hair = GetRandomValue(0, 7); a.top = GetRandomValue(0, 15); a.top2 = GetRandomValue(0, 15); a.leg = GetRandomValue(0, 6); a.shoe = GetRandomValue(0, 5); a.height = GetRandomValue(2, 5);
        ppl::avPack(a, gSet.av, gSet.av2);
    }
    { jobs::NetState& NS = jobs::net(); NS.nick = lanName(); NS.av = gSet.av; NS.av2 = gSet.av2; }
    if (shop.netNew) printf("NETSTART lot=%d money=%lld\n", shop.startLot, shop.money);
    if (shop.netNew && !argNoStart) shop.notify(TextFormat("Игра по сети: стартовый капитал поделён пополам — у вас %s ₽", fmtMoney(shop.money)), 7.0f);
    if (gSet.lan || argLan) {
        if (mp::start(lanName(), argLanPort)) printf("LAN on: %s\n", net::info().c_str());
        else printf("LAN failed: %s\n", net::error().c_str());
    }
    Rectangle mpBtn = {0, 0, 0, 0}; std::string mpHint; int mpZone = 0, mpPlace = -1; uint32_t mpBusHost = 0;
    int lentBus = -1; unsigned lentTag = 0; float lentIdle = 0, mpPaxAng = 0; bool mpPaxWas = false; int mpCar = -1; Vector3 mpLast = {0, 0, 0};
    bool lanWant = gSet.lan || argLan;
    if (argHomeIn >= 0 && argHomeIn < homes::count()) {                 // шаг 5.55: начать внутри дома (для снимков)
        hall::enter(100000 + argHomeIn, player, yaw, pitch); mode = MODE_WALK;
        for (const std::string& c : argHome) hall::homeDebug(c, player, yaw);
    }
    if (argSwTest) {
        sw::selfTest();
        sw::tourTest(shop);
        // билет на стойке 3, посадка у выхода 2, прибытие на главную улицу, обратно - от вокзала
        const long long m0 = shop.money; const int t0 = isl::ticket();
        isl::setTicket(0); shop.money = sw::TICKET * 2 - 1; isl::deskSwiss(shop); const bool poor = isl::ticket() == 0;
        shop.money = 50000; isl::deskSwiss(shop); const bool bought = isl::ticket() == 7 && shop.money == 50000 - sw::TICKET * 2;
        const bool gate = isl::gateSamara(shop) && isl::takeFly() == 7 && isl::ticket() == 0;
        float yy = 0; V2 q = sw::arrival(yy); const bool arr = sw::zone(q.x, q.z) && !city.blocked(q.x, q.z, 0.3f);
        isl::setTicket(8); V2 st = sw::station(); sw::update(shop, {st.x, 0, st.z + 2.6f}, true, true); const bool back = sw::takeFly() == 8;
        isl::setTicket(0); sw::update(shop, {st.x, 0, st.z + 2.6f}, true, true); const bool noTicket = sw::takeFly() == 0;
        isl::setTicket(t0); shop.money = m0;
        printf("SWTEST flow poor=%d bought=%d gate=%d arrival=%d back=%d noticket=%d %s\n", (int)poor, (int)bought, (int)gate, (int)arr, (int)back, (int)noTicket, poor && bought && gate && arr && back && noTicket ? "PASS" : "FAIL");
        fflush(stdout);
    }
    if (argHomeView >= 0 && argHomeView < homes::count()) {
        if (argHomeYard >= 0) homes::yardSet(argHomeView, (unsigned)argHomeYard);
        const homes::Home& h = homes::get(argHomeView);
        const float back = argHomeBack, side = argHomeBack / 3.0f;
        player = {h.x + h.nx * back - h.nz * side, h.y + 1.7f, h.z + h.nz * back + h.nx * side};
        if (h.zone == 3) player.y = sw::floorY(player.x, player.z) + 1.7f;
        yaw = std::atan2(h.x - player.x, -(h.z - player.z)); pitch = 0.08f; mode = MODE_WALK;
        float gdx, gdz, gix, giz;
        if (argHomeYard >= 256 && homes::garagePoint(argHomeView, gdx, gdz, gix, giz)) {     // шаг 5.62: +256 - встать в воротах гаража лицом внутрь, +512 - перед воротами
            const float k = (argHomeYard & 512) ? -1.6f : 0.22f;
            player = {gdx + (gix - gdx) * k, player.y, gdz + (giz - gdz) * k};
            yaw = std::atan2(gix - player.x, -(giz - player.z)); pitch = (argHomeYard & 512) ? 0.02f : 0.12f;
        }
    }
    if (argSw) {
        player = {sw::SX + argSwV[0], 0, sw::SZ + argSwV[1]}; player.y = sw::floorY(player.x, player.z) + 1.7f;
        yaw = std::atan2(argSwV[2] - argSwV[0], -(argSwV[3] - argSwV[1])); pitch = 0.0f; mode = MODE_WALK;
    }
    if (const char* e = getenv("SHOPSIM_CQRIDE")) cq::debugRide((float)atof(e), true);
    else if (const char* e2 = getenv("SHOPSIM_CQCAB")) cq::debugRide((float)atof(e2), false);      // шаг 5.75: снимки из кабины канатной дороги
    if (argCq && cq::ok()) {
        player = {cq::CX + argCqV[0], 1.7f + cq::floorY(cq::CX + argCqV[0], cq::CZ + argCqV[1]), cq::CZ + argCqV[1]};
        yaw = std::atan2(argCqV[2] - argCqV[0], -(argCqV[3] - argCqV[1])); pitch = 0.0f; mode = MODE_WALK;
    }
    if (argBj && bj::layout().ok) {
        player = {bj::JX + argBjV[0], 1.7f, bj::JZ + argBjV[1]};
        yaw = std::atan2(argBjV[2] - argBjV[0], -(argBjV[3] - argBjV[1])); pitch = 0.0f; mode = MODE_WALK;
    }
    if (argBerTest) {
        ber::selfTest(city);
        // билет на стойке 4, посадка у выхода 2, прибытие к станции Brandenburger Tor
        const long long m0 = shop.money; const int t0 = isl::ticket();
        isl::setTicket(0); shop.money = 41999; isl::deskBerlin(shop); const bool poor = isl::ticket() == 0 && shop.money == 41999;
        shop.money = 50000; isl::deskBerlin(shop); const bool bought = isl::ticket() == 3 && shop.money == 8000;
        const bool gate = isl::gateSamara(shop) && isl::takeFly() == 3 && isl::ticket() == 0;
        float yy = 0; V2 q = ber::arrival(yy); const bool arr = ber::zone(q.x, q.z) && !city.blocked(q.x, q.z, 0.3f);
        isl::setTicket(t0); shop.money = m0;
        printf("BERTEST flow poor=%d bought=%d gate=%d arrival=%d %s\n", (int)poor, (int)bought, (int)gate, (int)arr, poor && bought && gate && arr ? "PASS" : "FAIL");
        fflush(stdout);
    }
    if (argBer && ber::layout().ok) {
        player = {ber::BX + argBerV[0], 1.7f, ber::BZ + argBerV[1]};
        yaw = std::atan2(argBerV[2] - argBerV[0], -(argBerV[3] - argBerV[1])); pitch = 0.0f; mode = MODE_WALK;
    }
    if (startMode == 2 && (argAir || argIsl || argBer || argBj)) { mode = MODE_MAP; mapX = player.x; mapZ = player.z; }      // шаг 5.29: проверка большой карты в аэропорту и на острове
    if (argBank && city.hasBank) {
        V2 rr{-city.bankN.z, city.bankN.x};
        player = {city.bankO.x - city.bankN.x * argBankBack + rr.x * argBankSide, player.y, city.bankO.z - city.bankN.z * argBankBack + rr.z * argBankSide};
        bool in = argBankBack < -5.2f;                                    // точка внутри зала: смотрим на стойку (или куда велит --bankaim)
        float tx = city.bankO.x + city.bankN.x * (in ? 14.0f : 8.0f) + rr.x * (in ? argBankAim : 0.0f), tz = city.bankO.z + city.bankN.z * (in ? 14.0f : 8.0f) + rr.z * (in ? argBankAim : 0.0f);
        yaw = std::atan2(tx - player.x, -(tz - player.z));
        pitch = in ? -0.04f : 0.16f;
        mode = MODE_WALK;
    }
    for (const City::Station& st : city.stations) if (st.service == argStation) {
        float back = argStBack, side = argStSide;
        V2 rr{-st.n.z, st.n.x};                                          // вправо, если смотреть с улицы
        player = {st.o.x - st.n.x * back + rr.x * side, player.y, st.o.z - st.n.z * back + rr.z * side};
        float tx = st.o.x + st.n.x * 12.0f + rr.x * argStAim, tz = st.o.z + st.n.z * 12.0f + rr.z * argStAim;
        yaw = std::atan2(tx - player.x, -(tz - player.z));
        mode = MODE_WALK;
    }
    if (argMonument && city.hasMonument) {
        float best = 1e9f, ba = 0;
        for (const Obj& o : city.objs) if (o.type == "monument") { best = 0; ba = o.ang; }
        (void)best;
        player = {city.monument.x + std::cos(ba) * 15.0f + std::sin(ba) * 5.0f, 1.7f, city.monument.z + std::sin(ba) * 15.0f - std::cos(ba) * 5.0f};
        yaw = std::atan2(city.monument.x - player.x, -(city.monument.z - player.z));
        flyPos = {player.x, 2.4f, player.z}; flyYaw = yaw; flyPitch = pitch = 0.16f;
        TraceLog(LOG_WARNING, "памятник: %.1f %.1f", city.monument.x, city.monument.z);
    }
    if (trafficOn && argBusStop >= 0) {
        Vector3 q, fw;
        if (traffic::busStopSpot(argBusStop, 2.6f, q, fw)) {
            player = {q.x, 1.7f, q.z};
            yaw = std::atan2(-fw.z, -fw.x) + 0.0f;       // смотрим на дорогу, навстречу автобусу слева
            yaw = std::atan2(-fw.x, fw.z);
            if (argBusTest == 2) {              // снимок снаружи: отойти от дороги и встать чуть впереди остановки
                Vector3 q2;
                traffic::busStopSpot(argBusStop, 8.0f, q2, fw);
                player = {q2.x + fw.x * 4.6f, 1.7f, q2.z + fw.z * 4.6f};
                yaw = std::atan2(q.x - fw.x * 1.0f - player.x, -(q.z - fw.z * 1.0f - player.z));
            } else if (argBusTest >= 3) yaw = std::atan2(fw.x, -fw.z) + 0.35f;
            if (argBusTest >= 2) { argBusShadows = gShadows; gShadows = false; }
            printf("BUSSTOP %d at %.1f %.1f inPlay=%d of %d\n", argBusStop, q.x, q.z, (int)city.inPlay(q.x, q.z), traffic::busStops());
        }
    }
    if (trafficOn && argTrafficSim > 0) {         // автотест уличного движения: без окна рисования, только расчёт
        traffic::Blocker b = {player.x, player.z, 0.45f};
        Vector3 lookDir = {std::sin(yaw), 0, -std::cos(yaw)};
        for (float t = 0; t < argTrafficSim; t += 1.0f / 30.0f) traffic::update(1.0f / 30.0f, player, lookDir, shop.clockMin / 60.0f, &b, shop.inside ? 0 : 1);
        printf("TRAFFIC seconds=%.0f %s\n", argTrafficSim, traffic::info().c_str());
        printf("BUS %s\n", traffic::busInfo().c_str());
        fflush(stdout);
    }
    if (trafficOn && argSvcTest > 0) {            // шаг 5.12: автотест служб - расчёт без рисования, затем игра продолжается с этого места
        traffic::Blocker b = {player.x, player.z, 0.45f};
        Vector3 lookDir = {std::sin(yaw), 0, -std::cos(yaw)};
        traffic::emsLog(true);
        for (float t = 0; t < 25.0f; t += 1.0f / 30.0f) traffic::update(1.0f / 30.0f, player, lookDir, shop.clockMin / 60.0f, &b, 1);
        if (argSvcTest < 9) traffic::emsForce(argSvcTest);         // 9 - ничего не вызывать: происшествия случаются сами
        bool seen = false;
        for (float t = 0; t < argSvcSec; t += 1.0f / 30.0f) {
            traffic::update(1.0f / 30.0f, player, lookDir, shop.clockMin / 60.0f, &b, 1);
            std::string nw = traffic::takeNews();
            if (!nw.empty()) printf("EMS news: %s\n", nw.c_str());
            if (traffic::emsBusy()) seen = true; else if (seen && argSvcView == 0 && argSvcTest < 9 && traffic::emsOut() == 0) break;
        }
        printf("SVCTEST kind=%d %s\n", argSvcTest, traffic::emsInfo().c_str());
        printf("TRAFFIC %s\n", traffic::info().c_str());
        fflush(stdout);
        traffic::Alert al = traffic::alert();
        if (argSvcView != 0 && al.on) {
            Vector3 best = player; float bd = 1e9f;
            for (int k = 0; k < 32; k++) {              // свободное место рядом, откуда видно сцену
                float a2 = k * (2 * PI / 32);
                float px = al.x + std::sin(a2) * std::fabs(argSvcView), pz = al.z + std::cos(a2) * std::fabs(argSvcView);
                if (city.blocked(px, pz, 0.6f)) continue;
                float dd = -std::hypot(px - player.x, pz - player.z);         // с дальней стороны: машины служб подъезжают со стороны игрока
                if (argSvcView < 0) dd = -dd;
                if (dd < bd) { bd = dd; best = {px, player.y, pz}; }
            }
            player = best;
            yaw = std::atan2(al.x - player.x, -(al.z - player.z));
            printf("SVCVIEW at %.1f %.1f scene %.1f %.1f\n", player.x, player.z, al.x, al.z);
            fflush(stdout);
        }
    }
    if (trafficOn && argFlowSim > 0 && argPremise >= 0) {
        traffic::Blocker b = {player.x, player.z, 0.5f};
        Vector3 lookDir = {std::sin(yaw), 0, -std::cos(yaw)};
        int c0 = shop.lots[argPremise].checks;
        for (float t = 0; t < argFlowSim; t += 0.05f) {
            traffic::update(0.05f, player, lookDir, shop.clockMin / 60.0f, &b, shop.inside ? 0 : 1);
            shop.simRun(0.05f, player);
        }
        const Lot& tl = shop.lots[argPremise];
        printf("FLOW seconds=%.0f checks=%d lost=%d revenue=%lld %s\n", argFlowSim, tl.checks - c0, tl.lost, (long long)tl.revenue, traffic::info().c_str());
        printf("FLOWINFO %s | %s\n", shop.simInfo().c_str(), traffic::takeInfo().c_str());
        fflush(stdout);
    }

    auto applyPlows = [&]() {          // шаг 5.13: что убрали снегоуборщики - в карту снега
        static std::vector<traffic::PlowMark> marks; static std::vector<traffic::PlowLine> lines;
        traffic::plowTake(marks, lines);
        for (const traffic::PlowMark& m : marks) snow::plowStrip(m.x, m.z, m.fx, m.fz, m.back, m.fwd, m.left, m.right, m.bank);
        for (const traffic::PlowLine& l : lines) snow::plowLine(l.a, l.b, l.w, l.bank);
        return (int)(marks.size() + lines.size());
    };
    if (trafficOn && argPlowTest > 0) {     // автотест: зимнее утро, снегоуборщики выезжают, одна машина - рядом с игроком
        traffic::Blocker b = {player.x, player.z, 0.5f};
        Vector3 lookDir = {std::sin(yaw), 0, -std::cos(yaw)};
        traffic::plowSet(true, true);
        int applied = 0;
        for (float t = 0; t < 20.0f; t += 1.0f / 30.0f) traffic::update(1.0f / 30.0f, player, lookDir, shop.clockMin / 60.0f, &b, 1);
        bool forced = traffic::plowForce();
        for (float t = 0; t < argPlowTest; t += 1.0f / 30.0f) {
            traffic::update(1.0f / 30.0f, player, lookDir, shop.clockMin / 60.0f, &b, 1);
            applied += applyPlows();
        }
        printf("PLOWTEST forced=%d strips=%d %s | %s\n", (int)forced, applied, traffic::plowInfo().c_str(), traffic::info().c_str());
        float qx, qz, qfx, qfz;
        if (argPlowView && traffic::plowPos(qx, qz, qfx, qfz)) {       // встать впереди и сбоку от машины, смотреть на неё
            player.x = qx + qfx * 13.0f - qfz * 6.5f; player.z = qz + qfz * 13.0f + qfx * 6.5f;
            yaw = std::atan2(qx + qfx * 2.0f - player.x, -(qz + qfz * 2.0f - player.z)); pitch = -0.10f;
        }
        fflush(stdout);
    }

    // --- миникарта: один раз рисуем весь район сверху в текстуру
    const int MM = android ? 1024 : 2048;
    RenderTexture2D mini = LoadRenderTexture(MM, MM);
    float miniSize = std::max(city.maxx - city.minx, city.maxz - city.minz);
    float miniCx = (city.minx + city.maxx) / 2, miniCz = (city.minz + city.maxz) / 2;
    // шаг 5.29: аэропорт лежит за границей района - на картах он освещён, большую карту можно двигать и туда
    float airX0 = 0, airX1 = 0, airZ0 = 0, airZ1 = 0;
    if (city.hasAir) {
        airX0 = airZ0 = 1e9f; airX1 = airZ1 = -1e9f;
        for (float a : {-175.0f, 420.0f}) for (float d : {-25.0f, 130.0f}) { V2 q = city.airPt(a, d); airX0 = std::min(airX0, q.x); airX1 = std::max(airX1, q.x); airZ0 = std::min(airZ0, q.z); airZ1 = std::max(airZ1, q.z); }
    }
    auto darkRect = [](float x, float y, float w, float h, Rectangle hole, Color c) {       // прямоугольник затемнения без «окна» hole
        if (w <= 0 || h <= 0) return;
        float hx0 = std::max(x, hole.x), hx1 = std::min(x + w, hole.x + hole.width), hy0 = std::max(y, hole.y), hy1 = std::min(y + h, hole.y + hole.height);
        if (hx1 <= hx0 || hy1 <= hy0) { DrawRectangleRec({x, y, w, h}, c); return; }
        if (hy0 > y) DrawRectangleRec({x, y, w, hy0 - y}, c);
        if (hy1 < y + h) DrawRectangleRec({x, hy1, w, y + h - hy1}, c);
        if (hx0 > x) DrawRectangleRec({x, hy0, hx0 - x, hy1 - hy0}, c);
        if (hx1 < x + w) DrawRectangleRec({hx1, hy0, x + w - hx1, hy1 - hy0}, c);
    };
    {
        env::State keepEnv = env::S;         // карта рисуется летним днём без снега и луж
        env::reset(0, 1); env::update(0, 1, 13 * 60, 0); takeEnv(); gFx = Fx();
        ViewParams vp;
        vp.camPos = {miniCx, 800, miniCz};
        vp.view = MatrixLookAt(vp.camPos, {miniCx, 0, miniCz}, {0, 0, -1});
        vp.proj = MatrixOrtho(-miniSize / 2, miniSize / 2, -miniSize / 2, miniSize / 2, 1, 2000);
        vp.fog = false; vp.shadows = false;
        gLightVP = MatrixIdentity();
        BeginTextureMode(mini);
        ClearBackground({90, 110, 80, 255});
        renderScene(vp, 0);
        EndTextureMode();
        env::S = keepEnv;
        GenTextureMipmaps(&mini.texture);
        SetTextureFilter(mini.texture, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(mini.texture, TEXTURE_WRAP_CLAMP);
    }

    bool showHelp = false, showMini = true, showLabels = true, cursorLocked = false;
    bool wantPause = false, testPause = argMenuPage == 3 && wantMenu == 2;
    bool menuOpen = argMenu;              // меню сенсорного интерфейса (режим, время, помещения, графика)
    bool showDiag = argDiag || (android && plat::logProblem());        // на телефоне окно само открывается, если графика на что-то пожаловалась
    std::string street;
    float streetTimer = 0;
    float edgeMsgT = 0;                   // пауза между подсказками "дальше хода нет"
    // шаг 5.7: поездка на автобусе
    Rectangle hallBtn = {0, 0, 0, 0};     // кнопка «войти в подъезд»
    std::string airText; int flyDest = 0; float flyT = 0;     // шаг 5.28: подпись общей кнопки действия и перелёт
    // шаг 5.37: перелёт виден из салона. Два отрезка: вылет (разбег по полосе и набор высоты) и прилёт (заход и посадка);
    // между ними самолёт уходит в облака. type: 0 взлёт с полосы, 1 посадка на полосу, 2 набор над городом, 3 снижение над городом
    struct FlyLeg { int type = 0; Vector3 p{0, 0, 0}; float ang = 0, dur = 14.0f; };
    FlyLeg flyLeg[2]; cabin::State flyCab; bool flyCabOn = false; int flyLegNow = -1;
    const float FLY_T0 = 1.0f;
    auto flyPose = [&](const FlyLeg& l, float t) {
        float sdist = 0, h = 0, pt = 0;
        if (l.type == 0) { const float v = 82.0f, acc = 11.0f, tv = v / acc; sdist = t < tv ? 0.5f * acc * t * t : 0.5f * acc * tv * tv + v * (t - tv);
            const float u = std::max(0.0f, t - 7.0f); h = 15.0f * u * u / (u + 1.5f); pt = 0.20f * std::clamp((t - 6.3f) / 2.2f, 0.0f, 1.0f); }
        else if (l.type == 1) { const float tt = l.dur - 5.0f, rem = tt - t;
            if (rem > 0) { sdist = -rem * 72.0f; h = 15.0f * rem * rem / (rem + 1.6f); pt = -0.035f + 0.11f * std::clamp(1.0f - rem / 2.5f, 0.0f, 1.0f); }
            else { const float u = -rem; sdist = 72.0f * u - 5.0f * u * u; pt = 0.075f * std::clamp(1.0f - u / 1.6f, 0.0f, 1.0f); } }
        else if (l.type == 2) { sdist = 80.0f * t; h = 70.0f + 19.0f * t; pt = 0.22f; }
        else { sdist = 76.0f * t; h = 250.0f - 12.0f * t; pt = -0.04f; }
        cabin::State st; st.kind = cabin::JET; st.ang = l.ang; st.pitch = pt; st.hw = 1.78f; st.hl = 6.0f; st.h = 2.2f; st.rear = 5.0f;
        st.x = l.p.x + std::sin(l.ang) * sdist; st.z = l.p.z + std::cos(l.ang) * sdist; st.y = l.p.y + 3.4f + h;
        st.speed = l.type == 0 ? std::min(82.0f, 11.0f * t) : 76.0f;
        return st;
    };
    // левый борт (там сидит игрок) смотрит в сторону точки look: из двух направлений вдоль оси выбирается нужное
    auto flyLeftSees = [](float ang, Vector3 from, Vector3 look) { return (look.x - from.x) * std::cos(ang) - (look.z - from.z) * std::sin(ang) > 0; };
    auto flySetup = [&](int leg, int dest, Vector3 here, V2 arr) {
        FlyLeg& l = flyLeg[leg];
        const float angT = std::atan2(city.airT.x, city.airT.z);
        const V2 term = city.airPt(0, 20.0f);
        const bool samara = leg == 0 ? (dest == 1 || dest == 3 || dest == 5 || dest == 7) : (dest == 2 || dest == 4 || dest == 6 || dest == 8);
        const bool island = leg == 0 ? dest == 2 : dest == 1;
        if (samara) {                                   // полоса аэропорта Самары: ось d = RW_D, a = 360..1560
            V2 mid = city.airPt(900.0f, air::RW_D);
            const bool plus = flyLeftSees(angT, {mid.x, 0, mid.z}, {term.x, 0, term.z});
            l.ang = plus ? angT : angT + PI;
            // вокзал и город - у начала полосы (a < 360). Если борт игрока смотрит на них при курсе «от города», взлёт идёт обычным
            // порядком, а посадка - заходом над городом; иначе взлетаем в сторону города и проходим над вокзалом
            if (leg == 0) { V2 q = city.airPt(plus ? 400.0f : 1545.0f, air::RW_D); l.type = 0; l.p = {q.x, 0, q.z}; l.dur = plus ? 16.0f : 22.0f; }
            else { V2 q = city.airPt(plus ? 440.0f : 1360.0f, air::RW_D); l.type = 1; l.p = {q.x, 0, q.z}; l.dur = plus ? 17.0f : 15.0f; }
        } else if (island) {                            // полоса Исла-Дорады: вдоль u, город к югу - борт игрока смотрит на него, если лететь на запад
            const float gy = std::max(0.0f, isl::ground(0.0f, isl::RW_V));
            l.ang = -PI * 0.5f;
            if (leg == 0) { l.type = 0; l.p = {isl::IX + isl::RW_U1 - 16.0f, gy, isl::IZ + isl::RW_V}; l.dur = 15.0f; }
            else { l.type = 1; l.p = {isl::IX + isl::RW_U1 - 70.0f, gy, isl::IZ + isl::RW_V}; l.dur = 14.5f; }
        } else if (dest == 7 || dest == 8) {            // шаг 5.45: Швейцария - самолёт идёт вдоль долины на восток, слева по борту - стена
            l.ang = PI * 0.5f; l.type = leg == 0 ? 2 : 3; l.dur = 12.0f;
            l.p = {sw::SX - (leg == 0 ? 520.0f : 640.0f), 270.0f, sw::SZ + 190.0f};
        } else {                                        // Берлин и Пекин: аэропорта на карте нет - самолёт уже в воздухе над городом
            Vector3 c = leg == 0 ? here : Vector3{arr.x, 0, arr.z};
            l.ang = 0.6f; l.type = leg == 0 ? 2 : 3; l.dur = 12.0f;
            const float fx = std::sin(l.ang), fz = std::cos(l.ang), lx = std::cos(l.ang), lz = -std::sin(l.ang), back = leg == 0 ? 150.0f : 76.0f * l.dur * 0.6f, side = leg == 0 ? 260.0f : 420.0f;
            l.p = {c.x - lx * side - fx * back, 0, c.z - lz * side - fz * back};
        }
    };
    float argFlyAt = -1;
    for (int i = 1; i + 1 < argc; i++) if (std::string(argv[i]) == "--flyat") argFlyAt = (float)atof(argv[i + 1]);      // отладка: остановить перелёт на этой секунде
    Rectangle airBtn = {0, 0, 0, 0};      // шаг 5.27: кнопка действия в аэровокзале
    Rectangle liftBtn[6] = {};            // шаг 5.29: кнопки этажей в лифте отеля
    std::string hallNote; bool hallHouse = false;
    int rideBus = -1, busNear = -1;       // в каком автобусе едем; автобус с открытыми дверями рядом
    float rideLx = 0, rideLz = 0, rideYaw = 0, rideTime = 0, busTestT = 0;
    int rideSeat = -1, paidBus = -1, busHint = 0;          // шаг 5.26: место, на котором сидит игрок; автобус, где уже оплачено; подсказка
    float rideSx = 0, rideSy = 0, rideSz = 0, sitAt = 0, payFlash = 0;
    bool busAct = false;                  // нажата кнопка "войти / выйти"
    const int BUS_FARE = 35;
    Rectangle busBtn = {0, 0, 0, 0}, busBtn2 = {0, 0, 0, 0};
    Rectangle shovelBtn = {0, 0, 0, 0};   // шаг 5.13: лопата
    float digT = 0, shovelShow = 0, dugVol = 0; int digSide = 1, shovelId = -2; bool digHint = false;
    bool shovelFull = false, shovelTouch = false, tossHint = false; float scoopX = 0, scoopZ = 0, scoopVol = 0, scoopAge = 0;   // шаг 5.36: снег на лопате
    // шаг 5.14: колесо выбора на Tab (как в GTA): 0 руки, 1 телефон, 2 лопата, 3 дрон, 4 карта
    bool wheelOpen = false, wheelTouch = false; int wheelSel = -1, tool = 0; Vector2 wheelDir = {0, 0}; float wheelAnim = 0;
    static const char* WHEEL_NAMES[5] = {"Руки", "Телефон", "Лопата", "Дрон", "Карта"};
    int frame = 0;
    float timeSec = 0;
    // сенсорное управление
    int joyId = -1, lookId = -1;
    Vector2 joyAnchor = {0, 0}, joyVec = {0, 0}, lookPrev = {0, 0};
    std::vector<int> uiTouchIds;          // пальцы, которые опустились на кнопки и панели: камеру они не крутят
    // качество графики для телефона: 0 низкое, 1 среднее, 2 высокое
    static const char* GFX_NAMES[3] = {"низкая", "средняя", "высокая"};
    int gfx = 2;
    bool gfxUser = false;                 // игрок выбрал сам - автоматически больше не меняем
    auto applyGfx = [&](int g) {
        gfx = std::clamp(g, 0, 2);
        gShadows = gfx >= 1;
        gCloudQ = gCloudUser >= 0 ? gCloudUser : (!mobile && gfx == 2 ? 2 : 1);      // шаг 5.35: объёмные облака - на высокой графике
        perf::set(gfx, mobile);
        if (mobile) {
            gDetail = gfx == 0 ? 0.28f : (gfx == 1 ? 0.45f : 0.7f);
            if (gfx == 0) traffic::setQuality(10, 14, 100.0f);
            else if (gfx == 1) traffic::setQuality(18, 28, 170.0f);
            else traffic::setQuality(28, 45, 260.0f);
        } else {
            gDetail = gfx == 0 ? 0.45f : (gfx == 1 ? 0.7f : 1.0f);
            if (gfx == 0) traffic::setQuality(14, 22, 140.0f);
            else if (gfx == 1) traffic::setQuality(24, 40, 230.0f);
            else traffic::setQuality(34, 60, 340.0f);
        }
    };
    // шаг 5.8: настройки из меню (файл общий для ПК и телефона)
    auto applySettings = [&]() {
        applyGfx(gSet.gfx);
        if (!gSet.shadows || argNoShadows) gShadows = false;
        gVolOn = gSet.vol && gSet.gfx >= 1;
        gFxSet = gSet.fx && gSet.gfx >= 1;
        gWearSet = gSet.wear; gFilmSet = gSet.film;
        gPrecipK = gSet.precip == 0 ? 0.0f : gSet.precip == 1 ? 0.45f : 1.0f;
        gPrecipOn = gSet.precip > 0;
        showMini = gSet.mini;
    };
    // шаг 5.20: телефон начинает с низкого качества и «авто»-разрешения. Настройки от прошлых версий (без ver 2) на телефоне
    // сбрасываются: с ними игра и тормозила.
    if (mobile && gSet.fromFile && gSet.ver == 2) { gSet.grass = true; gGrassSet = true; }     // шаг 5.26: трава стала дешёвой - включаем и на телефоне
    if (mobile && (!gSet.fromFile || gSet.ver < 2)) {
        gSet.gfx = 0; gSet.shadows = true; gSet.snow3d = 0; gSet.refl = false; gSet.grass = true; gSet.precip = 1; gSet.scale = 0; gSet.vol = false; gSet.fx = false;
        gSet.fromFile = false; gGrassSet = true;
        applyGfx(0); gPrecipK = 0.45f;
    }
    // шаг 5.68: слабый ПК (Intel HD Graphics и подобные): один раз ставим лёгкие настройки - низкая графика (без теней и
    // эффектов), плоский снег, без отражений, разрешение 3D «авто» с началом на 75 %. Дальше игрок волен менять их как угодно.
    bool lowNote = false;
    if (lowPc && !mobile && gSet.lowpc < 0 && argGfx < 0) {
        gSet.gfx = 0; gSet.scale = 0; gSet.snow3d = 0; gSet.refl = false; gSet.vol = false; gSet.fx = false; gSet.film = false; gSet.precip = 1; gSet.trees = 0;
        gSet.lowpc = 1; mdl::treeQ = 0; lowNote = true;
        if (!shotPath) saveSettings(); else gSet.fromFile = true;       // проверочные запуски (--shot) файл настроек не трогают
    }
    if (argGfx >= 0) { gSet.gfx = argGfx; applyGfx(argGfx); }
    if (!mobile && !gSet.fromFile) perf::set(gfx, false);
    gScaleStep = gSet.scale == 0 ? (mobile || lowPc ? 2 : 0) : gSet.scale == 2 ? 2 : gSet.scale == 3 ? 4 : 0;
    gSnowWant = gSet.snow3d; snowMeshSetup(gSnowWant); gReflOn = gSet.refl;
    if (gSet.fromFile) { applySettings(); gfxUser = true; }
    float fpsT = 0; int fpsN = 0;         // замер скорости для автоматического понижения графики
    float dynT = 0; int dynN = 0, dynGood = 0;      // шаг 5.20: то же для «авто»-разрешения
    float backT = 0;                      // кнопка "назад": второе нажатие в течение пары секунд - выход
    bool quit = false;

    memMark("before main loop");
    while (!WindowShouldClose() && !quit) {
        float dt = std::min(GetFrameTime(), 0.05f);
        timeSec += dt;
        int SW = GetScreenWidth(), SH = GetScreenHeight();
        plat::beginFrame();
        // интерфейс мелкий и по краям: строка сводки слева сверху, миникарта справа, меню - одной кнопкой рядом с ней
        const float miniS = showMini ? std::clamp(SH * 0.17f, 110.0f, 180.0f) : 0.0f;
        const Rectangle menuBtn = {SW - 8.0f - miniS - (showMini ? 6.0f : 0.0f) - 36, 8, 36, 30};
        const float tbW = 168, tbH = 34, tbStep = 38, tbX = menuBtn.x + menuBtn.width - tbW, tbY = menuBtn.y + menuBtn.height + 6;
        auto touchBtn = [&](int i) { return Rectangle{tbX, tbY + i * tbStep, tbW, tbH}; };
        const Rectangle hudRect = {8, 8, 286, 26};              // строка сводки: касание открывает диагностику
        const Rectangle phoneBtn = jobs::phoneBtn(SW, SH, touchUI ? menuBtn.x - 6 : menuBtn.x + menuBtn.width);      // шаг 5.9: телефон
        const Rectangle wheelBtn = {phoneBtn.x - phoneBtn.width - 6, phoneBtn.y, phoneBtn.width, phoneBtn.height};   // шаг 5.14: колесо вещей
        const float wheelK = std::max(0.8f, std::min(SW / 1280.0f, SH / 720.0f)) * (touchUI ? 1.25f : 1.0f);
        const Vector2 wheelC = {SW * 0.5f, SH * 0.5f};
        const float joyR = SH * 0.09f;
        // время суток идёт за игровыми часами; T (или меню) фиксирует его вручную
        gTime = timeMode;
        { const float ex_ = mode == MODE_WALK ? player.x : mode == MODE_FLY ? flyPos.x : mapX, ez_ = mode == MODE_WALK ? player.z : mode == MODE_FLY ? flyPos.z : mapZ;
          gInSwiss = sw::zone(ex_, ez_); env::alpine = gInSwiss; env::tropic = isl::zone(ex_, ez_) && !gInSwiss;
          // шаг 5.64: следы времени. В горах и на острове земля неровная - брызги грязи «по высоте от нуля» там не рисуются
          gWearK = gWearArg >= 0 ? std::min(gWearArg, 1.5f) : (gWearSet ? 1.0f : 0.0f);
          gWearFlat = !gInSwiss && !env::tropic;
          mdl::wearK = gWearK; mdl::wearFlat = gWearFlat; }      // шаг 5.47: погода и времена года общие; острова - тропики (без снега)
             // шаг 5.28
        if (mp::on()) {                       // шаг 5.56: время суток и погода в сети общие - их задаёт игрок с наименьшим номером
            float mc = 0; int mw = 0;
            if (mp::master(net::myId(), mc, mw)) {
                const float d = std::fmod(mc - shop.clockMin + 2160.0f, 1440.0f) - 720.0f, adv = dt / 0.6f;
                if (std::fabs(d) > 0.5f) shop.clockMin += std::clamp(d, -0.5f * adv, 4.0f * adv);      // часы догоняют плавно и назад не идут
                if (argWeather < 0 && mw >= 0 && mw < (int)env::KIND_COUNT && env::S.kind != mw) { env::force(mw); mp::gForcedWeather = true; }
            } else if (mp::gForcedWeather) { env::force(-1); env::S.left = 20; mp::gForcedWeather = false; }
        }
        env::update(dt, shop.day, shop.clockMin, timeMode);
        if (argSnow >= 0) env::S.snow = argSnow;
        if (argWet >= 0) env::S.wet = argWet;
        if (argFlash) { env::S.flash = 1.0f; env::S.boltAz = yaw - 1.5708f; env::S.boltSeed = 3.3f; env::S.sky.skyCol = Vector3Add(env::S.sky.skyCol, {0.5f, 0.55f, 0.7f}); }
        takeEnv();
        const bool onIsland = env::tropic;
        if (onIsland) islandEnv();
        shop.weatherK = env::flowK();
        {   // шаг 5.59: праздники по календарю
            const int hm = env::S.month, hd = env::S.dom;
            shop.holiday = ((hm == 11 && hd >= 15) || (hm == 0 && hd <= 14)) ? 1 : ((hm == 1 && hd >= 26) || (hm == 2 && hd <= 9)) ? 2 : 0;
        }
        const Rectangle diagRect = {SW / 2.0f - 330, SH / 2.0f - 215, 660, 430};
        const Rectangle diagClose = {diagRect.x + diagRect.width - 150, diagRect.y + diagRect.height - 52, 134, 40};
        // дрон: вверх / вниз (держать) и скорость; план: «перейти сюда» (в точку под перекрестием)
        const float dbS = 64;
        const Rectangle dbUp = {SW - dbS - 16.0f, SH - 2 * dbS - 44.0f, dbS, dbS}, dbDown = {SW - dbS - 16.0f, SH - dbS - 34.0f, dbS, dbS};
        const Rectangle dbSpeed = {SW - dbS - 16.0f - 150, SH - dbS - 34.0f, 140, dbS};
        // шаг 5.58: подводная лодка и ныряние - кнопки «всплыть» и «погрузиться» у правого края (на сенсорном экране)
        const Rectangle voiceBtn = {16.0f, SH * 0.36f, dbS, dbS};      // шаг 5.58: на телефоне - кнопка «держи и говори» (игра по сети)
        const Rectangle seaUp = {SW - dbS - 16.0f, SH * 0.5f - dbS - 40.0f, dbS, dbS}, seaDown = {SW - dbS - 16.0f, SH * 0.5f - 30.0f, dbS, dbS};
        static bool seaBtns = false, seaSwim = false; static float seaMove = 0;
        const Rectangle mapGo = {SW / 2.0f - 130, SH - 86.0f, 260, 52};

        if (gSet.scale == 0 && frame > 30 && !shotPath) {
            // шаг 5.20: «авто» - разрешение 3D подстраивается под скорость: мало кадров - мельче, с запасом - крупнее
            dynT += GetFrameTime(); dynN++;
            if (dynT > 1.5f) {
                float fps = dynN / dynT;
                if (fps < 27.0f && gScaleStep < 4) { gScaleStep++; dynGood = 0; }
                else if (fps > 50.0f && gScaleStep > 0) { if (++dynGood >= 3) { gScaleStep--; dynGood = 0; } }
                else dynGood = 0;
                dynT = 0; dynN = 0;
            }
        } else if (gSet.scale != 0) gScaleStep = gSet.scale == 2 ? 2 : gSet.scale == 3 ? 4 : 0;
        if (lowNote && frame == 60) { lowNote = false; shop.notify("Слабая видеокарта: включён лёгкий режим графики. Изменить — Esc, «Настройки»", 9.0f); }
        if (android) {
            // медленный телефон: если кадров мало, качество графики понижается само (пока игрок не выбрал его вручную)
            if (!gfxUser && gfx > 0 && frame > 20 && (gSet.scale != 0 || gScaleStep >= 4)) {
                fpsT += GetFrameTime(); fpsN++;
                if (fpsT > 5.0f) {
                    if (fpsN / fpsT < 24.0f) { applyGfx(gfx - 1); shop.notify(TextFormat("Мало кадров — графика: %s", GFX_NAMES[gfx]), 4.0f); }
                    fpsT = 0; fpsN = 0;
                }
            }
            backT -= dt;
            if (!shop.editor && !hall::homeBusy() && plat::back()) {
                if (backT > 0) quit = true;
                else { backT = 2.5f; shop.notify("Ещё раз «назад» — выйти из игры (всё сохранится)", 2.5f); }
            }
        }

        // ============================================================ ввод
        const bool inPc = shop.pc != 0 && !shop.editor;          // игрок сидит за компьютером в подсобке
        const bool inEditor = shop.editor || inPc;               // редактор планировки и компьютер забирают всё управление себе
        if (inEditor) {
            if (cursorLocked) { EnableCursor(); cursorLocked = false; }
            mode = MODE_WALK;
            if (inPc) shop.pcUpdate();
            else shop.editorUpdate(dt, SW, SH, player, yaw);
        } else {
            {   // шаг 5.14: колесо выбора. ПК: держать Tab, вести мышью к сектору, отпустить. Телефон: кнопка, затем касание сектора.
                const bool can = !shop.panelOpen && !jobs::open();
                bool hold = can && (IsKeyDown(KEY_TAB) || wheelTouch || argWheel >= 0);
                if (can && plat::pressedIn(wheelBtn)) {
                    if (wheelTouch) { wheelTouch = false; wheelOpen = false; }      // повторное нажатие кнопки закрывает колесо без выбора
                    else { wheelTouch = true; wheelSel = -1; wheelDir = {0, 0}; }
                    hold = wheelTouch;
                }
                if (hold && !wheelOpen) { wheelOpen = true; wheelSel = argWheel >= 0 ? argWheel % 5 : -1; wheelDir = {0, 0}; }
                int apply = -1;
                if (wheelOpen) {
                    if (wheelTouch) {
                        for (int q = 0; q < 5; q++) {
                            float a = (-90.0f + q * 72.0f) * DEG2RAD, R = 44 * wheelK;
                            Rectangle rc = {wheelC.x + std::cos(a) * 122 * wheelK - R, wheelC.y + std::sin(a) * 122 * wheelK - R, 2 * R, 2 * R};
                            if (plat::pressedIn(rc)) { apply = q; wheelSel = q; }
                        }
                        if (apply >= 0) wheelTouch = false;
                    } else if (argWheel < 0) {
                        if (cursorLocked) {
                            Vector2 d = GetMouseDelta();
                            wheelDir.x += d.x; wheelDir.y += d.y;
                            float l = std::hypot(wheelDir.x, wheelDir.y);
                            if (l > 140) { wheelDir.x *= 140 / l; wheelDir.y *= 140 / l; }
                        } else { Vector2 m = GetMousePosition(); wheelDir = {m.x - wheelC.x, m.y - wheelC.y}; }
                        if (std::hypot(wheelDir.x, wheelDir.y) > 26) {
                            float a = std::atan2(wheelDir.y, wheelDir.x) * RAD2DEG + 90.0f + 36.0f;
                            while (a < 0) a += 360.0f;
                            wheelSel = (int)(a / 72.0f) % 5;
                        }
                        if (!hold) apply = wheelSel;
                    }
                    if (!hold) wheelOpen = false;
                }
                if (apply == 0) { tool = 0; mode = MODE_WALK; }
                else if (apply == 1) { jobs::setOpen(true); if (cursorLocked) { EnableCursor(); cursorLocked = false; } }
                else if (apply == 2) {
                    tool = 2; mode = MODE_WALK;
                    shop.notify(env::S.snow > 0.08f ? (touchUI ? "Лопата в руках: держите кнопку «Лопата»" : "Лопата в руках: копать — левая кнопка мыши или C") : "Лопата в руках. Снега сейчас нет — пригодится зимой", 3.0f);
                } else if (apply == 3) mode = MODE_FLY;
                else if (apply == 4) mode = MODE_MAP;
            }
            if (!isl::liftOpen() && !shop.holdId) {             // шаг 5.29: в лифте отеля цифры выбирают этаж; шаг 5.59: при задержанном воре - что с ним делать
            if (IsKeyPressed(KEY_ONE)) mode = MODE_WALK;
            if (IsKeyPressed(KEY_TWO)) mode = MODE_FLY;
            if (IsKeyPressed(KEY_THREE)) mode = MODE_MAP;
            }
            if (IsKeyPressed(KEY_T)) timeMode = timeMode >= 2 ? -1 : timeMode + 1;
            if (jobs::camMode() && !touchUI && !cursorLocked) { DisableCursor(); cursorLocked = true; }      // шаг 5.58: в видоискателе смотрим мышью
            if (jobs::open() && !touchUI && cursorLocked) { EnableCursor(); cursorLocked = false; }
            if (argCamShot && frame == argCamShot) jobs::camShoot();
            if (IsKeyPressed(KEY_H)) showHelp = !showHelp;
            if (IsKeyPressed(KEY_M)) showMini = !showMini;
            if (IsKeyPressed(KEY_L)) showLabels = !showLabels;
            if ((IsKeyPressed(KEY_P) || plat::pressedIn(phoneBtn)) && !shop.panelOpen) {      // шаг 5.9: телефон
                jobs::setOpen(!jobs::open());
                if (jobs::open() && cursorLocked) { EnableCursor(); cursorLocked = false; }
            } else if (jobs::camMode() && (IsKeyPressed(KEY_ESCAPE) || plat::back())) jobs::camClose();      // шаг 5.58: закрыть камеру
            else if (jobs::open() && (IsKeyPressed(KEY_ESCAPE) || plat::back())) jobs::setOpen(false);
            else if ((IsKeyPressed(KEY_ESCAPE) || plat::back()) && hall::homeEsc()) {}        // шаг 5.15: закрыть каталог мебели
            else if ((IsKeyPressed(KEY_ESCAPE) || plat::back()) && shop.tillEsc()) {}         // шаг 5.16: отойти от кассы
            else if ((IsKeyPressed(KEY_ESCAPE) || plat::back()) && shop.bankUi()) shop.bankEsc();   // шаг 5.24: выйти из банка
            else
            if (IsKeyPressed(KEY_ESCAPE) && !shotPath && !android && !shop.panelOpen) {         // шаг 5.8: Esc - пауза с меню
                if (cursorLocked) { EnableCursor(); cursorLocked = false; }
                wantPause = true;
            }
            if (IsKeyPressed(KEY_N) && !city.premises.empty()) {       // к следующему помещению
                premiseCursor = (premiseCursor + 1) % (int)city.premises.size();
                shop.teleportTo(premiseCursor, player, yaw);
                pitch = 0.05f; mode = MODE_WALK;
            }
        }
        if (IsKeyPressed(KEY_F2)) gShadows = !gShadows;
        // шаг 5.66: проверка без клавиатуры - SHOPSIM_F9SIM=1 «нажимает» F9 на 8-м кадре, =2 - ещё раз на 16-м (tools/regress.sh, oldtest)
        static const int f9sim = getenv("SHOPSIM_F9SIM") ? atoi(getenv("SHOPSIM_F9SIM")) : 0;
        if (IsKeyPressed(KEY_F9) || (f9sim >= 1 && frame == 8) || (f9sim >= 2 && frame == 16)) { setOldLook(!gOldLook); gPomOn = gPomArg && gSet.gfx >= 1; }       // шаг 5.65: сравнить картинку «как было» и «как стало»
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        if (IsKeyPressed(KEY_F3)) { if (showDiag) showDiag = false; else gAdmin = !gAdmin; }      // шаг 5.35: F3 - меню администратора (диагностика - кнопкой в нём)
        if (IsKeyPressed(KEY_F12)) TakeScreenshot(TextFormat("screenshot_%03d.png", frame));

        static int prevMode = -1;
        if (mode != prevMode) {
            if (mode == MODE_MAP) {
                if (cursorLocked) { EnableCursor(); cursorLocked = false; }
                if (prevMode == MODE_WALK) { mapX = player.x; mapZ = player.z; }
                else if (prevMode == MODE_FLY) { mapX = flyPos.x; mapZ = flyPos.z; }
            }
            if (mode == MODE_FLY && prevMode == MODE_WALK) {
                flyPos = {player.x - std::sin(yaw) * 25, 28, player.z + std::cos(yaw) * 25};
                flyYaw = yaw; flyPitch = -0.45f;
            }
            prevMode = mode;
        }

        Vector2 md = GetMouseDelta();
        float wheel = GetMouseWheelMove();
        float moveF = 0, moveR = 0, moveU = 0;
        if (inEditor) { md = {0, 0}; wheel = 0; }
        // нажатие по карточке помещения (кнопки "Войти", "Арендовать"...) не должно захватывать мышь
        bool cardShown = !inEditor && mode == MODE_WALK && !hall::inside() && (shop.inside || shop.nearIdx >= 0);
        bool overCard = cardShown && shop.uiHit(GetMousePosition());      // строка помещения и панель торговли
        if (!inEditor) {
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) moveF += 1;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) moveF -= 1;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) moveR += 1;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) moveR -= 1;
        if (IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_E)) moveU += 1;
        if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_Q)) moveU -= 1;
        }
        bool fast = IsKeyDown(KEY_LEFT_SHIFT);
        float lookDX = 0, lookDY = 0;
        const bool wasLocked = cursorLocked;         // щелчок, которым захватывают мышь, коробку не открывает

        if (inEditor) {
        } else if (touchUI) {
            // левая часть экрана - стик движения, остальное - обзор; касания кнопок и панелей камеру не трогают
            auto inUi = [&](Vector2 p) {
                if (cardShown && shop.uiHit(p)) return true;                                        // строка помещения, панель торговли
                if (jobs::uiHit(p, SW, SH) || CheckCollisionPointRec(p, phoneBtn)) return true;           // телефон
                if (wheelOpen || CheckCollisionPointRec(p, wheelBtn)) return true;                            // колесо вещей
                if (hall::uiHit(p) || (hallBtn.width > 0 && CheckCollisionPointRec(p, hallBtn))) return true;   // подъезд
                if (airBtn.width > 0 && CheckCollisionPointRec(p, airBtn)) return true;
                if (isl::liftOpen()) for (int k = 0; k < 6; k++) if (CheckCollisionPointRec(p, liftBtn[k])) return true;
                if (shop.deliveryUi(p, SW, SH)) return true;                                        // кнопки коробки: взять, открыть, поставить
                if (CheckCollisionPointRec(p, {menuBtn.x - 4, menuBtn.y - 4, menuBtn.width + 8, menuBtn.height + 8})) return true;       // кнопка меню
                if (menuOpen && p.x > tbX - 6 && p.x < tbX + tbW + 6 && p.y > tbY - 4 && p.y < tbY + 5 * tbStep) return true;
                if (showMini && p.x > SW - miniS - 12 && p.y < miniS + 12) return true;             // миникарта
                if (CheckCollisionPointRec(p, hudRect) || (showDiag && CheckCollisionPointRec(p, diagRect))) return true;
                if (mode == MODE_FLY && (CheckCollisionPointRec(p, dbUp) || CheckCollisionPointRec(p, dbDown) || CheckCollisionPointRec(p, dbSpeed))) return true;
                if (mode == MODE_MAP && CheckCollisionPointRec(p, mapGo)) return true;
                if (seaBtns && (CheckCollisionPointRec(p, seaUp) || CheckCollisionPointRec(p, seaDown))) return true;
                if (plat::touch && mp::on() && CheckCollisionPointRec(p, voiceBtn)) return true;
                if (busBtn.width > 0 && CheckCollisionPointRec(p, busBtn)) return true;
                if (busBtn2.width > 0 && CheckCollisionPointRec(p, busBtn2)) return true;
                if (shovelBtn.width > 0 && CheckCollisionPointRec(p, shovelBtn)) return true;
                return false;
            };
            const std::vector<plat::Touch>& T = plat::touches();
            uiTouchIds.erase(std::remove_if(uiTouchIds.begin(), uiTouchIds.end(), [&](int id) {
                for (const plat::Touch& t : T) if (t.id == id) return false;
                return true; }), uiTouchIds.end());
            bool joySeen = false, lookSeen = false;
            for (const plat::Touch& t : T) {
                int id = t.id;
                Vector2 p = t.p;
                if (id == joyId && mode != MODE_MAP) {
                    joySeen = true;
                    joyVec = Vector2Scale(Vector2Subtract(p, joyAnchor), 1.0f / joyR);
                    if (Vector2Length(joyVec) > 1) joyVec = Vector2Normalize(joyVec);
                } else if (id == lookId && mode != MODE_MAP) {
                    lookSeen = true;
                    lookDX += p.x - lookPrev.x; lookDY += p.y - lookPrev.y;
                    lookPrev = p;
                } else if (std::find(uiTouchIds.begin(), uiTouchIds.end(), id) != uiTouchIds.end()) {
                    // палец на кнопке
                } else if (inUi(p)) {
                    uiTouchIds.push_back(id);
                } else if (mode == MODE_MAP) {
                    // на плане пальцы двигают и масштабируют карту (ниже)
                } else if (joyId < 0 && p.x < SW * 0.4f && p.y > SH * 0.35f) {
                    joyId = id; joyAnchor = p; joyVec = {0, 0}; joySeen = true;
                } else if (lookId < 0) {
                    lookId = id; lookPrev = p; lookSeen = true;
                }
            }
            if (!joySeen) { joyId = -1; joyVec = {0, 0}; }
            if (!lookSeen) lookId = -1;
            moveR += joyVec.x; moveF -= joyVec.y;
            // кнопки справа
            if (mode == MODE_FLY) {
                for (const plat::Touch& t : T) {
                    if (CheckCollisionPointRec(t.p, dbUp)) moveU += 1;
                    if (CheckCollisionPointRec(t.p, dbDown)) moveU -= 1;
                }
                if (plat::pressedIn(dbSpeed)) flySpeed = flySpeed < 20 ? 30.0f : flySpeed < 60 ? 90.0f : 10.0f;
            } else if (mode == MODE_MAP && plat::pressedIn(mapGo)) {            // пешком в точку под перекрестием
                float wx = mapX, wz = mapZ;
                bool ok = false;
                for (int k = 0; k < 60 && !ok; k++) {                           // ближайшее свободное место
                    float rr = k * 1.5f, aa = k * 2.4f;
                    float x = mapX + std::cos(aa) * rr, z = mapZ + std::sin(aa) * rr;
                    if ((city.inPlay(x, z, 1.0f) || zoneId(x, z)) && !isl::riding() && !city.blocked(x, z, 0.5f)) { wx = x; wz = z; ok = true; }
                }
                if (ok) {
                    player.x = wx; player.z = wz; pitch = 0.0f;
                    mode = MODE_WALK;
                } else shop.notify("Здесь не пройти — выберите место на улице");
            }
            if (showDiag) { if (plat::pressedIn(diagClose)) showDiag = false; }
            else if (plat::pressedIn(hudRect)) showDiag = true;
            if (plat::pressedIn({menuBtn.x - 4, menuBtn.y - 4, menuBtn.width + 8, menuBtn.height + 8})) menuOpen = !menuOpen;
            else if (menuOpen && plat::pressedIn(touchBtn(0))) { mode = (mode + 1) % 3; menuOpen = false; }
            else if (menuOpen && plat::pressedIn(touchBtn(1))) timeMode = timeMode >= 2 ? -1 : timeMode + 1;
            else if (menuOpen && plat::pressedIn(touchBtn(4))) { showMini = !showMini; menuOpen = false; }
            else if (menuOpen && plat::pressedIn(touchBtn(5))) { wantPause = true; menuOpen = false; }
            else if (menuOpen && plat::pressedIn(touchBtn(2)) && !city.premises.empty()) {       // к следующему помещению
                menuOpen = false;
                premiseCursor = (premiseCursor + 1) % (int)city.premises.size();
                shop.teleportTo(premiseCursor, player, yaw);
                pitch = 0.05f; mode = MODE_WALK;
            }
            else if (menuOpen && plat::pressedIn(touchBtn(3))) {
                applyGfx((gfx + 1) % 3);
                gfxUser = true;
                gSet.gfx = gfx; saveSettings(); applySettings();
            }
        } else if (mode != MODE_MAP) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !cursorLocked && !gAdmin && !overCard && !jobs::open() && !hall::homeUi() && !shop.tillUi() && !shop.bankUi() && !CheckCollisionPointRec(GetMousePosition(), phoneBtn)) { DisableCursor(); cursorLocked = true; md = {0, 0}; }
            if ((cursorLocked || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) && !wheelOpen) { lookDX = md.x; lookDY = md.y; }
        }
        const float sens = (touchUI ? 0.005f : 0.0025f) * gSet.sens;
        if (gSet.invY) lookDY = -lookDY;

        // ---------- шаг 5.10: подъезд - войти с улицы, лестница, лифт, выйти
        hallBtn = {0, 0, 0, 0};
        if (hall::inside()) {
            mode = MODE_WALK;
            if (!inEditor) {
                const bool wasUi = hall::homeUi();
                hall::update(dt, player, yaw, IsKeyPressed(KEY_E) && !hall::homeBusy(), hall::homeBusy() ? 0.0f : wheel, SW, SH, touchUI);
                hall::HomeIn hi;                // шаг 5.15: квартира - каталог, расстановка, сон
                hi.player = player; hi.yaw = yaw; hi.pitch = pitch; hi.dt = dt; hi.wheel = wheel; hi.act = IsKeyPressed(KEY_E);
                hi.click = !touchUI && IsMouseButtonPressed(MOUSE_BUTTON_LEFT); hi.rclick = !touchUI && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
                hi.locked = cursorLocked; hi.touch = touchUI; hi.SW = SW; hi.SH = SH;
                if (hall::homeUpdate(hi) && cursorLocked) { EnableCursor(); cursorLocked = false; }
                if (wasUi && !hall::homeUi() && !touchUI && !cursorLocked && !shotPath) { DisableCursor(); cursorLocked = true; }
            }
        } else if (mode == MODE_WALK && !inEditor && !shop.inside && rideBus < 0 && busNear < 0 && !jobs::atTarget() && !shop.holdingBox()) {
            int hn = own::driving() ? -1 : hall::nearEntrance(player);
            if (hn >= 0) {
                hallNote = hall::entranceNote(hn); hallHouse = hall::houseEntrance(hn);
                float hw = hallNote.empty() ? 260.0f : hallHouse ? 640.0f : 470.0f;
                hallBtn = {SW * 0.5f - hw * 0.5f, SH * 0.70f, hw, touchUI ? 52.0f : 38.0f};
                if (IsKeyPressed(KEY_E) || plat::pressedIn(hallBtn)) { hall::enter(hn, player, yaw, pitch); hallBtn = {0, 0, 0, 0}; }
            }
        }
        // ---------- шаг 5.13: снег заметает расчищенное; по утрам его убирают машины; игрок чистит лопатой
        {
            static float prevMin = -1; static int plowDay = -1; static bool plowStarted = false; static float doorT = 0;
            float gm = prevMin < 0 ? 0 : shop.clockMin - prevMin;
            if (gm < 0) gm += 1440.0f;
            if (gm > 30.0f) gm = 0;
            prevMin = shop.clockMin;
            snow::update(gm, env::S.snowfall, env::S.snow);
            float hr = shop.clockMin / 60.0f;
            bool winterRoads = env::S.snow > 0.25f;
            bool work = winterRoads && hr >= 5.5f && hr < 11.5f;
            if (trafficOn && argPlowTest <= 0) {
                if (!plowStarted) {
                    plowStarted = true; plowDay = shop.day;
                    if (winterRoads && hr >= 5.5f) { traffic::plowSet(work, true); traffic::plowCatchUp(); }
                } else if (work && plowDay != shop.day) { plowDay = shop.day; traffic::plowSet(true, true); }
                traffic::plowSet(work, false);
            }
            if (trafficOn) applyPlows();
            doorT -= dt;
            if (doorT <= 0) {            // снег перед входом в свои магазины
                doorT = 1.5f;
                for (size_t i = 0; i < shop.lots.size() && i < city.premises.size(); i++) {
                    if (!shop.lots[i].state) continue;
                    const Premise& pr = city.premises[i];
                    float d = 0;
                    for (int k = 0; k < 3; k++) d += snow::depthAt(pr.door.x + pr.n.x * (0.7f + 0.6f * k), pr.door.z + pr.n.z * (0.7f + 0.6f * k), env::S.snow);
                    shop.lots[i].doorSnow = d / 3.0f;
                }
            }
        }
        shovelBtn = {0, 0, 0, 0};
        digT = std::max(0.0f, digT - dt); shovelShow = std::max(0.0f, shovelShow - dt);
        if (tool == 2 && mode == MODE_WALK && !inEditor && !shop.inside && !hall::inside() && rideBus < 0 && !shop.holdingBox()) shovelShow = std::max(shovelShow, 0.2f);   // лопата выбрана в колесе
        if (mode == MODE_WALK && !inEditor && !shop.inside && !hall::inside() && rideBus < 0 && !shop.holdingBox() && !jobs::open() && !shop.pc && env::S.snow > 0.08f) {
            float fx = std::sin(yaw), fz = -std::cos(yaw), rx = -fz, rz = fx;
            float dx = player.x + fx * 1.25f, dz = player.z + fz * 1.25f;
            float dep = snow::depthAt(dx, dz, env::S.snow);
            if (touchUI && (dep > 0.035f || shovelShow > 0)) shovelBtn = {SW - 150.0f, SH * 0.50f, 134, 48};
            // шаг 5.36: лопата в два нажатия - первое зачерпывает снег перед собой, второе бросает его туда, куда смотрит игрок
            bool press = IsKeyPressed(KEY_C) || (tool == 2 && cursorLocked && wasLocked && !wheelOpen && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
            bool tdown = false;
            if (shovelBtn.width > 0) for (const plat::Touch& tc : plat::touches()) if (CheckCollisionPointRec(tc.p, shovelBtn)) tdown = true;
            if (tdown && !shovelTouch) press = true;
            shovelTouch = tdown;
            if (argShovel > 0 && frame == 0) {              // автотест и снимки: N раз зачерпнуть и бросить в сторону
                for (int rI = 0; rI < argShovel; rI++) {
                    float ax = dx + fx * 0.95f * rI, az = dz + fz * 0.95f * rI;
                    float vol = snow::scoop(ax, az, 0.80f, env::S.snow);
                    snow::toss(ax, az, 0.80f, ax + rx * 1.7f + fx * 0.2f, az + rz * 1.7f + fz * 0.2f, vol);
                    dugVol += vol;
                }
                digT = 0.55f; shovelShow = 3.0f;
            } else if (press && digT <= 0) {
                if (!shovelFull) {
                    float vol = snow::scoop(dx, dz, 0.80f, env::S.snow);
                    if (vol < 0.004f) { if (!digHint) { digHint = true; shop.notify("Здесь уже чисто — снега почти нет", 2.5f); } }
                    else {
                        shovelFull = true; scoopX = dx; scoopZ = dz; scoopVol = vol; scoopAge = 0; dugVol += vol;
                        if (!tossHint) { tossHint = true; shop.notify(touchUI ? "Снег на лопате. Посмотрите туда, куда его бросить, и нажмите «Бросить»" : "Снег на лопате. Посмотрите туда, куда его бросить, и нажмите ещё раз", 5.0f); }
                    }
                    digT = 0.30f; shovelShow = 3.0f;
                } else {
                    float L = pitch < -0.05f ? 1.7f / std::tan(-pitch) : 6.5f;         // точка на земле, в которую смотрит игрок
                    L = std::clamp(L, 1.4f, 6.5f);
                    snow::toss(scoopX, scoopZ, 0.80f, player.x + fx * L, player.z + fz * L, scoopVol);
                    shovelFull = false; digSide = 1;
                    digT = 0.55f; shovelShow = 3.0f;
                }
            }
            if (shovelFull) { shovelShow = std::max(shovelShow, 0.5f); scoopAge += dt; }
        }
        if (shovelFull && (scoopAge > 20.0f || mode != MODE_WALK || shop.inside || hall::inside() || rideBus >= 0)) {     // ушёл с полной лопатой: снег падает рядом
            snow::toss(scoopX, scoopZ, 0.80f, scoopX + 1.2f, scoopZ + 0.6f, scoopVol);
            shovelFull = false;
        }
        // ---------- автобус: войти у открытых дверей, ехать, выйти на остановке
        busBtn = {0, 0, 0, 0}; busBtn2 = {0, 0, 0, 0};
        busHint = 0;
        if (trafficOn && mode == MODE_WALK && !inEditor && !shop.inside && !hall::inside()) {
            traffic::BusState bs = traffic::busState(rideBus);
            if (rideBus >= 0 && !bs.ok) { rideBus = -1; rideSeat = -1; traffic::busHold(-1); player.y = 1.7f; }
            if (argBusOpen > 0 && argBusStop >= 0 && frame == 3) {
                int nb = traffic::debugBusAtStop(argBusStop, argBusOpen);
                printf("BUSOPEN bus=%d\n", nb);
                if (nb >= 0 && argBusIn[0] < 90) {
                    rideBus = nb; traffic::busHold(nb); paidBus = nb;
                    rideLz = argBusIn[0]; rideLx = argBusIn[1]; rideYaw = traffic::busState(nb).yaw; rideTime = 0;
                    traffic::BusState b2 = traffic::busState(nb);
                    yaw = std::atan2(b2.f.x, -b2.f.z) + argBusIn[2] * DEG2RAD; pitch = argBusIn[3] * DEG2RAD;
                }
                bs = traffic::busState(rideBus);
            }
            traffic::busCabin(player.x, player.z, dt);            // шаг 5.26: пассажиры в салоне живут своей жизнью
            busNear = rideBus < 0 ? traffic::busAt(player.x, player.z, 6.0f) : -1;
            if (busNear != paidBus && rideBus < 0 && paidBus >= 0 && !traffic::busState(paidBus).open) paidBus = -1;      // автобус уехал - билет сгорел
            if (argBusTest && argBusTest != 2 && rideBus < 0 && busTestT <= 0) {       // автотест: шагнуть в среднюю дверь
                int nb = traffic::busAt(player.x, player.z, 14.0f);
                if (nb >= 0) { Vector3 q = traffic::busPoint(nb, 2.1f, 1.7f, 0.0f); player.x = q.x; player.z = q.z; }
            }
            // шаг 5.29: в автобус снова входят по кнопке (E или кнопка на экране), как до версии 0.5.25; в проём без кнопки не пройти
            float dlx = 0, dlz = 0;
            int doorBus = -1;
            {
                int inDoor = (rideBus < 0 && !own::driving()) ? traffic::busDoorAt(player.x, player.z, dlx, dlz) : -1;
                if (inDoor >= 0) { Vector3 q = traffic::busPoint(inDoor, 1.75f, 1.7f, dlz); player.x = q.x; player.z = q.z; }
                int nearOpen = (rideBus < 0 && busNear >= 0 && !own::driving() && !shop.inside && mode == MODE_WALK && traffic::busState(busNear).open) ? busNear : -1;
                if (nearOpen >= 0) {
                    traffic::BusState nb = traffic::busState(nearOpen);
                    float lz0 = (player.x - nb.x) * nb.f.x + (player.z - nb.z) * nb.f.z, lx0 = (player.x - nb.x) * -nb.f.z + (player.z - nb.z) * nb.f.x;
                    bool found = false;
                    for (float d = 0; d < 5.0f && !found; d += 0.1f)
                        for (float sg : {1.0f, -1.0f}) if (traffic::busDoorZone(lz0 + sg * d)) { dlz = lz0 + sg * d; if (traffic::busDoorZone(dlz + sg * 0.3f)) dlz += sg * 0.3f; found = true; break; }
                    if (found && lx0 > 0.4f && lx0 < 5.5f) {
                        busBtn = {SW * 0.5f - 130, SH * 0.72f, 260, touchUI ? 50.0f : 36.0f};
                        busHint = 4;
                        bool act = (IsKeyPressed(KEY_E) && !shop.holdingBox()) || plat::pressedIn(busBtn);
                        if (argBusTest && argBusTest != 2 && busTestT <= 0) act = true;
                        if (act) doorBus = nearOpen;
                    }
                }
            }
            if (doorBus >= 0) {                                    // оплата на входе
                bs = traffic::busState(doorBus);
                if (doorBus != paidBus && shop.money < BUS_FARE) {
                    shop.notify("Не хватает денег на проезд", 3.0f);
                } else {
                    if (doorBus != paidBus) {
                        shop.money -= BUS_FARE;
                        snd::play(snd::BEEP, 0.8f);
                        shop.notify(TextFormat("Валидатор: оплачено %d ₽", BUS_FARE), 3.0f);
                        payFlash = 2.2f;
                    }
                    paidBus = doorBus;
                    rideBus = doorBus; rideSeat = -1;
                    traffic::busHold(rideBus);
                    rideLx = 0.95f; rideLz = dlz;
                    rideYaw = bs.yaw; rideTime = 0;
                    busTestT = 40.0f;
                    if (argBusTest) printf("BUSRIDE in at %.0f,%.0f door lz=%.1f money=%lld %s\n", bs.x, bs.z, dlz, shop.money, traffic::busCabinInfo().c_str());
                }
            } else if (rideBus >= 0) {
                float sx, sy, sz;
                int seat = rideSeat < 0 ? traffic::busSeatNear(rideLx, rideLz, sx, sy, sz) : -1;
                if (rideSeat >= 0 || seat >= 0) {
                    busBtn = {SW * 0.5f - 110, SH * 0.72f, 220, touchUI ? 50.0f : 36.0f};
                    busHint = rideSeat >= 0 ? 2 : 1;
                }
                bool act = (IsKeyPressed(KEY_E) && !shop.holdingBox()) || plat::pressedIn(busBtn);
                if (argBusTest == 1 || argBusTest >= 4) act = (rideSeat < 0 && seat >= 0 && rideTime > 3.0f && rideTime < 20.0f) || (rideSeat >= 0 && rideTime > 22.0f);
                if (rideSeat >= 0 && rideTime - sitAt > 0.6f && std::hypot(moveF, moveR) > 0.6f) act = true;       // пошёл - значит встал
                if (act && rideSeat < 0 && seat >= 0) {
                    rideSeat = seat; rideSx = sx; rideSy = sy; rideSz = sz; sitAt = rideTime;
                    traffic::busSit(seat);
                    if (argBusTest) printf("BUSRIDE sit seat=%d at %.2f %.2f\n", seat, sx, sz);
                } else if (act && rideSeat >= 0) {
                    rideLx = std::clamp(rideSx, -0.22f, 0.22f); rideLz = std::clamp(rideSz, -4.2f, 4.3f);
                    rideSeat = -1; traffic::busSit(-1);
                    if (argBusTest) printf("BUSRIDE stand\n");
                }
                if (argBusTest && argBusTest != 2 && rideSeat < 0 && bs.open && busTestT <= 0) { rideLz = 0.0f; rideLx = 1.4f; }     // автотест: выйти в среднюю дверь
                if (rideSeat < 0 && bs.open) {                      // шаг 5.29: кнопка «выйти» у открытых дверей (F), выход в ближайшую дверь
                    busBtn2 = {SW * 0.5f - 110, SH * 0.72f - (touchUI ? 58.0f : 44.0f), 220, touchUI ? 50.0f : 36.0f};
                    if (IsKeyPressed(KEY_F) || plat::pressedIn(busBtn2)) {
                        for (float d = 0; d < 9.0f; d += 0.1f) {
                            if (traffic::busDoorZone(rideLz + d)) { rideLz += d; break; }
                            if (traffic::busDoorZone(rideLz - d)) { rideLz -= d; break; }
                        }
                        rideLx = 1.4f;
                    }
                }
                if (rideSeat < 0 && bs.open && rideLx > 1.3f) {     // вышел через открытую дверь
                    Vector3 q = traffic::busPoint(rideBus, 1.72f, 1.7f, rideLz);
                    if (argBusTest) printf("BUSRIDE out at %.0f,%.0f after %.0f s, inPlay=%d %s\n", q.x, q.z, rideTime, (int)city.inPlay(q.x, q.z), traffic::busCabinInfo().c_str());
                    player = q;
                    player.x = std::clamp(player.x, city.px0, city.px1); player.z = std::clamp(player.z, city.pz0, city.pz1);
                    traffic::busHold(-1);
                    rideBus = -1;
                    busTestT = 1e9f;
                }
            } else if (busNear >= 0 && !own::driving()) busHint = 3;
            busTestT -= dt;
            if (argBusTest >= 2) {
                bool go = (argBusTest == 2 && traffic::busAt(player.x, player.z, 12.0f) >= 0 && traffic::busState(traffic::busAt(player.x, player.z, 12.0f)).wait < 6.0f) ||
                          (argBusTest == 3 && rideBus >= 0 && rideTime > 1.5f) || (argBusTest == 4 && rideBus >= 0 && rideTime > 16.0f);
                if (go && shotFrames > frame + 4) { shotFrames = frame + 4; gShadows = argBusShadows; }
            }
            if (argBusTest) { static float dbgT = 0; dbgT -= dt; if (dbgT <= 0) { dbgT = 15.0f; printf("BUSDBG t=%.0f me=%.0f,%.0f ride=%d near=%d %s\n", timeSec, player.x, player.z, rideBus, busNear, traffic::busInfo().c_str()); } }
        } else if (rideBus >= 0 && (mode != MODE_WALK || shop.inside)) {
            // сменили режим (дрон, план) - из автобуса не выпадаем, просто едем дальше
        }
        gOwnIn = own::In();
        gOwnIn.dt = dt; gOwnIn.touch = touchUI; gOwnIn.SW = SW; gOwnIn.SH = SH;
        {   // шаг 5.36: V (или кнопка «Вид») - из салона или камера сзади
            const float vk = std::clamp(SH / 720.0f, 0.8f, 1.7f);
            const Rectangle viewBtn = {SW - 132 * vk, SH * 0.30f, 118 * vk, 38 * vk};
            const bool canView = mode == MODE_WALK && (own::driving() || isl::riding() || sw::tourPilot()) && !shop.inside && !jobs::open();
            if (canView && ((IsKeyPressed(KEY_V) && !(mp::on() && gSet.voiceKey == KEY_V)) || IsKeyPressed(KEY_F5) || (touchUI && plat::pressedIn(viewBtn)))) gFirstPerson = !gFirstPerson;      // шаг 5.59: в игре по сети V занята голосом - вид меняет F5
            if (argView >= 0) gFirstPerson = argView != 0;
            own::setFirstPerson(gFirstPerson); isl::setFirstPerson(gFirstPerson);
            gViewBtn = canView && touchUI ? viewBtn : Rectangle{0, 0, 0, 0};
        }
        if (driveDbgPending) { driveDbgPending = false; if (own::debugGive(player)) own::debugDrive(own::count() - 1, player, yaw); printf("DRIVE start %s\n", own::info().c_str()); }
        if (inEditor) {
        } else if (mode == MODE_WALK && own::driving()) {
            // шаг 5.16: за рулём своей машины; шаг 5.36: вид из салона, мышью можно осмотреться; V - камера сзади
            yaw += lookDX * sens; pitch = std::clamp(pitch - lookDY * sens, -1.2f, gFirstPerson ? 1.1f : 0.6f);
            gOwnIn.moveF = argDrive > 0 ? 1.0f : moveF; gOwnIn.moveR = argDrive > 0 ? (timeSec > 6.0f ? 0.35f : 0.0f) : moveR;
            gOwnIn.act = IsKeyPressed(KEY_E) && !jobs::open(); gOwnIn.brake = IsKeyDown(KEY_SPACE);
            own::update(gOwnIn, player, yaw);
        } else if (mode == MODE_WALK && rideBus >= 0) {
            // в салоне: можно пройти по проходу, смотреть по сторонам; автобус везёт
            traffic::BusState bs = traffic::busState(rideBus);
            float dy = bs.yaw - rideYaw;
            while (dy > PI) dy -= 2 * PI;
            while (dy < -PI) dy += 2 * PI;
            rideYaw = bs.yaw;
            yaw += lookDX * sens - dy; pitch = std::clamp(pitch - lookDY * sens, -1.45f, 1.45f);
            Vector3 f = {std::sin(yaw), 0, -std::cos(yaw)}, r = {std::cos(yaw), 0, std::sin(yaw)};
            float l = std::hypot(moveF, moveR);
            if (l > 1) { moveF /= l; moveR /= l; }
            float wx = (f.x * moveF + r.x * moveR) * 1.6f * dt, wz = (f.z * moveF + r.z * moveR) * 1.6f * dt;
            if (rideSeat >= 0) {                                  // шаг 5.26: игрок сидит - смотрит с места
                player = traffic::busPoint(rideBus, rideSx, rideSy + 1.14f, rideSz + 0.05f);
            } else {
                // проход вдоль салона и площадки у дверей; через открытую дверь можно выйти
                auto okAt = [&](float lx, float lz) {
                    if (lz < -4.2f || lz > 4.3f) return false;
                    if (std::fabs(lx) <= 0.24f) return true;
                    return lx > 0 && lx <= (bs.open ? 1.6f : 0.82f) && traffic::busDoorZone(lz);
                };
                float nz = rideLz + wx * bs.f.x + wz * bs.f.z, nx = rideLx + wx * -bs.f.z + wz * bs.f.x;
                if (okAt(nx, nz)) { rideLx = nx; rideLz = nz; }
                else if (okAt(rideLx, nz)) rideLz = nz;
                else if (okAt(nx, rideLz)) rideLx = nx;
                else if (!okAt(rideLx, rideLz)) { rideLx = std::clamp(rideLx, -0.22f, 0.22f); rideLz = std::clamp(rideLz, -4.2f, 4.3f); }   // двери закрылись на пороге
                player = traffic::busPoint(rideBus, rideLx, 0.42f + 1.56f, rideLz);
            }
            rideTime += dt;
        } else if (mode == MODE_WALK && (isl::riding() || ber::riding() || bj::riding() || sw::tourBusy() || cq::riding())) {       // шаг 5.29 (шаг 5.58: и вертолёт с лыжами в горах): прокатный транспорт - камера сзади, ведёт isl::update
            yaw += lookDX * sens; pitch = std::clamp(pitch - lookDY * sens, gFirstPerson || !isl::riding() ? -1.2f : -0.9f, gFirstPerson || !isl::riding() ? 1.1f : 0.5f);
        } else if (mode == MODE_WALK) {
            yaw += lookDX * sens; pitch = std::clamp(pitch - lookDY * sens, -1.45f, 1.45f);
            bool inside = shop.inside || hall::inside();
            float sp = inside ? (fast ? 4.6f : 2.6f) : (fast ? 9.0f : 3.2f);
            const bool walkIsl = isl::zone(player.x, player.z), walkSw = sw::zone(player.x, player.z), walkCq = cq::zone(player.x, player.z), walkBer = ber::zone(player.x, player.z) || bj::zone(player.x, player.z) || walkSw || walkCq;
            if (walkSw && !inside) sp *= sw::walkK(player.x, player.z);      // шаг 5.58: на подъёме с тросом и по снегу - медленнее
            if (walkIsl && !inside) {           // шаг 5.28: по колено в воде идём медленнее, на глубине плывём
                float wd = isl::waveH(player.x, player.z, timeSec) - isl::floorY(player.x, player.z);
                if (wd > 1.25f) sp *= 0.40f; else if (wd > 0.35f) sp *= 0.62f;
            }
            Vector3 f = {std::sin(yaw), 0, -std::cos(yaw)}, r = {std::cos(yaw), 0, std::sin(yaw)};
            float l = std::hypot(moveF, moveR);
            if (l > 1) { moveF /= l; moveR /= l; }
            float nx = player.x + (f.x * moveF + r.x * moveR) * sp * dt, nz = player.z + (f.z * moveF + r.z * moveR) * sp * dt;
            if (!walkIsl && !walkBer) {         // к краю карты не подойти: за ним города нет
                float cx = std::clamp(nx, city.px0, city.px1), cz = std::clamp(nz, city.pz0, city.pz1);
                if ((cx != nx || cz != nz) && edgeMsgT <= 0 && flyT <= 0) { shop.notify("Дальше хода нет — здесь район заканчивается", 3.0f); edgeMsgT = 6.0f; }
                nx = cx; nz = cz;
            }
            const float cqOx = player.x, cqOz = player.z;
            if (hall::inside()) { if (!hall::homeUi()) hall::move(player, nx, nz); }       // шаг 5.10: в подъезде свои стены и ступени
            else {
            shop.walkMove(player, nx, nz);      // стены города и помещений; в магазин входят через дверь
            if (trafficOn && !shop.inside) traffic::pushOut(player.x, player.z, 0.35f);      // сквозь машины не ходим
            if (!walkIsl && !walkBer) { player.x = std::clamp(player.x, city.px0, city.px1); player.z = std::clamp(player.z, city.pz0, city.pz1); }
            player.y = 1.7f + (shop.inside ? 0.0f : city.bankFloor(player.x, player.z) + (city.hasAir && city.airInside(player.x, player.z) ? air::FLOOR : 0.0f));     // шаг 5.25: ступени и пол банка
            if (walkCq && !shop.inside) { cq::walk(cqOx, cqOz, player.x, player.z, 0.35f); player.y = 1.7f + cq::floorY(player.x, player.z) + gCqShotLift; }      // шаг 5.67: Чунцин - стены зданий, ступени площадки
            if (walkIsl && !shop.inside) {       // шаг 5.28: рельеф пляжа, настилы, плавание
                float fy = isl::floorY(player.x, player.z), wy = isl::waveH(player.x, player.z, timeSec);
                seaSwim = fy < wy - 1.3f;
                if (seaSwim) {                  // шаг 5.58: на глубине можно нырнуть и посмотреть на дно
                    static bool told = false;
                    if (!told && wy - fy > 2.6f) { told = true; shop.notify(plat::touch ? "Нырнуть — кнопка ▼ справа, всплыть — ▲" : "Нырнуть — Ctrl или Q, всплыть — пробел", 6.0f); }
                    player.y = wy + 0.16f - isl::swimDive(player.x, player.z, timeSec, dt, argSwimDive > 0 ? -1.0f : seaMove);
                } else player.y = fy + 1.7f;
            }
            if (walkSw && !shop.inside) player.y = sw::floorY(player.x, player.z) + 1.7f;      // шаг 5.45: в горах земля не плоская
            shop.walkUpdate(player, yaw, dt, true);
            if (!shop.inside && !jobs::open()) {     // шаг 5.16: рядом своя машина - можно сесть за руль
                gOwnIn.walk = true;
                gOwnIn.act = IsKeyPressed(KEY_E) && !shop.holdingBox() && hall::nearEntrance(player) < 0 && traffic::busAt(player.x, player.z, 2.4f) < 0;
                if (own::update(gOwnIn, player, yaw)) pitch = -0.12f;
            }
            }
        } else if (mode == MODE_FLY) {
            flyYaw += lookDX * sens; flyPitch = std::clamp(flyPitch - lookDY * sens, -1.5f, 1.5f);
            if (wheel != 0) flySpeed = std::clamp(flySpeed * (wheel > 0 ? 1.25f : 0.8f), 3.0f, 400.0f);
            float sp = flySpeed * (fast ? 3.0f : 1.0f);
            Vector3 f = {std::sin(flyYaw) * std::cos(flyPitch), std::sin(flyPitch), -std::cos(flyYaw) * std::cos(flyPitch)};
            Vector3 r = {std::cos(flyYaw), 0, std::sin(flyYaw)};
            flyPos = Vector3Add(flyPos, Vector3Scale(f, moveF * sp * dt));
            flyPos = Vector3Add(flyPos, Vector3Scale(r, moveR * sp * dt));
            flyPos.y += moveU * sp * dt;
            flyPos.y = std::clamp(flyPos.y, 0.6f, 1500.0f);
            if (sw::zone(flyPos.x, flyPos.z) && argPos) {}        // проверочный кадр (--pos): дрон не ограничен
            else if (sw::zone(flyPos.x, flyPos.z)) { flyPos.x = std::clamp(flyPos.x, sw::SX - 900.0f, sw::SX + 900.0f); flyPos.z = std::clamp(flyPos.z, sw::SZ - 520.0f, sw::SZ + 900.0f); flyPos.y = std::clamp(flyPos.y, sw::floorY(flyPos.x, flyPos.z) + 1.5f, 900.0f); }
            else if (cq::zone(flyPos.x, flyPos.z)) cq::clampFly(flyPos.x, flyPos.y, flyPos.z);
            else if (bj::zone(flyPos.x, flyPos.z)) { flyPos.x = std::clamp(flyPos.x, bj::JX - 740.0f, bj::JX + 770.0f); flyPos.z = std::clamp(flyPos.z, bj::JZ - 870.0f, bj::JZ + 660.0f); flyPos.y = std::min(flyPos.y, 600.0f); }
            else if (ber::zone(flyPos.x, flyPos.z)) { flyPos.x = std::clamp(flyPos.x, ber::BX - 720.0f, ber::BX + 740.0f); flyPos.z = std::clamp(flyPos.z, ber::BZ - 640.0f, ber::BZ + 820.0f); flyPos.y = std::min(flyPos.y, 420.0f); }
            if (zoneId(player.x, player.z) != zoneId(flyPos.x, flyPos.z) && !argPos) flyPos = {player.x, 40.0f, player.z + 60.0f};     // шаг 5.28: дрон взлетает там, где стоит игрок
            if (isl::zone(flyPos.x, flyPos.z)) { flyPos.x = std::clamp(flyPos.x, isl::IX - 420.0f, isl::IX + 640.0f); flyPos.z = std::clamp(flyPos.z, isl::IZ - 330.0f, isl::IZ + 330.0f); flyPos.y = std::min(flyPos.y, 400.0f); }
            else if (!ber::zone(flyPos.x, flyPos.z) && !bj::zone(flyPos.x, flyPos.z) && !sw::zone(flyPos.x, flyPos.z) && !cq::zone(flyPos.x, flyPos.z)) { flyPos.x = std::clamp(flyPos.x, city.px0, city.px1); flyPos.z = std::clamp(flyPos.z, city.pz0, city.pz1); }
        } else {
            float mpp = mapSize / SH;      // метров на пиксель
            if (touchUI) {
                bool onUi = !uiTouchIds.empty();
                if (!onUi && (plat::down() || plat::rdown())) { Vector2 d = plat::delta(); mapX -= d.x * mpp; mapZ -= d.y * mpp; }
                float pz = plat::pinch();
                if (pz != 1.0f) { mapSize = std::clamp(mapSize / pz, 60.0f, 2600.0f); mpp = mapSize / SH; }
            } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                mapX -= md.x * mpp; mapZ -= md.y * mpp;
            }
            mapX += moveR * mapSize * 0.6f * dt; mapZ -= moveF * mapSize * 0.6f * dt;
            if (wheel != 0) {
                Vector2 m = GetMousePosition();
                float wx = mapX + (m.x - SW / 2.0f) * mpp, wz = mapZ + (m.y - SH / 2.0f) * mpp;
                mapSize = std::clamp(mapSize * (wheel > 0 ? 0.85f : 1.18f), 60.0f, 2600.0f);
                mpp = mapSize / SH;
                mapX = wx - (m.x - SW / 2.0f) * mpp; mapZ = wz - (m.y - SH / 2.0f) * mpp;
            }
            if (sw::zone(mapX, mapZ)) { mapX = std::clamp(mapX, sw::SX - 700.0f, sw::SX + 700.0f); mapZ = std::clamp(mapZ, sw::SZ - 520.0f, sw::SZ + 700.0f); }
            else if (bj::zone(mapX, mapZ)) { const bj::Layout& JL = bj::layout(); mapX = std::clamp(mapX, bj::JX + JL.px0 - 60.0f, bj::JX + JL.px1 + 60.0f); mapZ = std::clamp(mapZ, bj::JZ + JL.pz0 - 60.0f, bj::JZ + JL.pz1 + 60.0f); }      // шаг 5.32: карта Пекина
            else if (ber::zone(mapX, mapZ)) { const ber::Layout& BL = ber::layout(); mapX = std::clamp(mapX, ber::BX + BL.px0 - 60.0f, ber::BX + BL.px1 + 60.0f); mapZ = std::clamp(mapZ, ber::BZ + BL.pz0 - 60.0f, ber::BZ + BL.pz1 + 60.0f); }      // шаг 5.30: карта Берлина
            else if (isl::zone(mapX, mapZ)) { mapX = std::clamp(mapX, isl::IX - 420.0f, isl::IX + 620.0f); mapZ = std::clamp(mapZ, isl::IZ - 290.0f, isl::IZ + 290.0f); }      // шаг 5.29: карта островов
            else if (city.hasAir) { mapX = std::clamp(mapX, std::min(city.px0, airX0), std::max(city.px1, airX1)); mapZ = std::clamp(mapZ, std::min(city.pz0, airZ0), std::max(city.pz1, airZ1)); }
            else { mapX = std::clamp(mapX, city.px0, city.px1); mapZ = std::clamp(mapZ, city.pz0, city.pz1); }
            if (!touchUI && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {     // телепорт пешехода
                Vector2 m = GetMousePosition();
                float wx = mapX + (m.x - SW / 2.0f) * mpp, wz = mapZ + (m.y - SH / 2.0f) * mpp;
                if ((city.inPlay(wx, wz, 1.0f) || zoneId(wx, wz)) && !isl::riding() && !city.blocked(wx, wz, 0.5f)) {
                    player.x = wx; player.z = wz;
                }
            }
        }

        // ============================================================ камера
        ViewParams vp;
        float aspect = (float)SW / (float)SH;
        Vector3 curPos;
        SceneExtra ex;
        static std::vector<ppl::Inst> framePeople;
        framePeople.clear();
        if (lifeDbgPending) { lifeDbgPending = false; life::debug(argLife, player, yaw); }
        if (argPeople > 0) {                 // смотр моделей: шеренга перед игроком, половина идёт, часть берёт с полки
            float fx = std::sin(yaw), fz = -std::cos(yaw);
            for (int i = 0; i < argPeople; i++) {
                ppl::Inst in;
                float side = (i - (argPeople - 1) * 0.5f) * 0.95f;
                in.pos = {player.x + fx * 4.2f - fz * side, shop.inside ? 0.03f : 0.0f, player.z + fz * 4.2f + fx * side};
                in.ang = std::atan2(-fx, -fz) + (i % 3 == 1 ? 0.9f : 0.0f);
                in.sex = i & 1; in.look = 1000 + i * 7;
                in.clip = i % 4 == 3 ? ppl::CLIP_TAKE : i % 2 ? ppl::CLIP_WALK : ppl::CLIP_IDLE;
                if (gSitTurn > 50) { if (gSitTurn > 98.5f) in.clip = ppl::CLIP_SIT; in.old = i % 4 < 2; in.basket = i % 3; in.bag = false; }      // смотр посадки, платков и корзин
                in.t = (i % 4 == 3 ? 0.55f : 0.21f * i) + timeSec;
                in.bag = i % 3 == 0; in.inside = shop.inside;
                if (i % 5 == 4) { in.carry = 1; in.bag = false; }           // шаг 5.43: смотр позы «несёт коробку»
                framePeople.push_back(in);
            }
        }
        {
            // доставка: грузовик едет всегда, коробки носят и распаковывают пешком
            Shop::CarryIn ci;
            ci.keys = mode == MODE_WALK && !inEditor;
            ci.click = !touchUI && wasLocked && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
            ci.rclick = !touchUI && wasLocked && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
            ci.wheel = wheel;
            shop.deliveryUpdate(dt, player, yaw, pitch, ci);
            if (argUnload > 0 && shop.truckState() == 2) { shop.debugTruck(1); argUnload--; }      // автотесты: разгрузить приехавший грузовик
        }
        shop.simUpdate(dt, player, mode == MODE_WALK && !shop.editor);
        shop.tillPlayer = player;
        if (mode == MODE_WALK && !shop.editor) shop.tillPose(player, yaw, pitch);      // шаг 5.22: за кассой игрок стоит на месте кассира
        {   // шаг 5.16: у кассы нужен указатель (купюры, кнопки); закончили - взгляд снова на мыши
            static bool tillWas = false;
            bool now = shop.tillUi() || shop.bankUi();
            if (now && cursorLocked) { EnableCursor(); cursorLocked = false; }
            if (tillWas && !now && !touchUI && !cursorLocked && !shotPath && mode == MODE_WALK && !jobs::open()) { DisableCursor(); cursorLocked = true; }
            tillWas = now;
        }
        shop.simCollect(framePeople);
        shop.planCollect(framePeople);
        // ---- шаг 5.25: банк - двери по часам работы, сотрудники и посетители в зале
        city.bankDoorOpen = shop.bankHours();
        const bool inBank = city.hasBank && mode == MODE_WALK && !shop.inside && !hall::inside() && city.bankInside(player.x, player.z);
        if (city.hasBank) {
            static std::vector<DynChunk> doorsOpen, doorsClosed; static bool doorsBuilt = false;
            if (!doorsBuilt) {
                doorsBuilt = true;
                MeshBuilder m1, m2;
                buildBankDoors(city, m1, true); rUpload(m1, doorsOpen);
                buildBankDoors(city, m2, false); rUpload(m2, doorsClosed);
            }
            ex.dyn.push_back(city.bankDoorOpen ? &doorsOpen : &doorsClosed);
            if (inBank && !city.bankDoorOpen) {                       // банк закрылся, а игрок внутри
                V2 q = city.bankPt(0, 3.0f);
                player.x = q.x; player.z = q.z; player.y = 1.7f;
                shop.bankOpen = false;
                shop.notify("Банк закрылся — охрана проводила вас к выходу", 4.5f);
            }
            if (city.bankDoorOpen && std::hypot(player.x - city.bankDoor.x, player.z - city.bankDoor.z) < 70.0f) {
                struct BP { float a, d, face; int sex; unsigned look; int clip; };       // face: 1 - лицом вглубь, -1 - к улице, 2 - вправо
                static const BP BPS[] = {{-8.0f, 12.95f, -1, 1, 5101, ppl::CLIP_IDLE}, {0.0f, 12.95f, -1, 0, 5102, ppl::CLIP_IDLE}, {8.0f, 12.95f, -1, 1, 5103, ppl::CLIP_IDLE},
                                         {-7.8f, 11.0f, 1, 0, 5204, ppl::CLIP_IDLE}, {10.9f, 8.16f, 1, 1, 5205, ppl::CLIP_SIT}, {6.0f, 6.45f, 2, 0, 5206, ppl::CLIP_IDLE}};
                for (const BP& b : BPS) {
                    V2 q = city.bankPt(b.a, b.d);
                    ppl::Inst in;
                    in.pos = {q.x, 0.462f, q.z};
                    V2 v = b.face == 2 ? city.bankT : V2{city.bankN.x * b.face, city.bankN.z * b.face};
                    in.ang = std::atan2(v.x, v.z);
                    in.sex = b.sex; in.look = b.look; in.clip = b.clip; in.t = timeSec + b.a; in.inside = true; in.old = b.clip == ppl::CLIP_SIT;
                    framePeople.push_back(in);
                }
            }
        }
        // ---- шаг 5.27: аэропорт - рейс, работники, пассажиры, действия игрока в зале
        const bool inAir = city.hasAir && mode == MODE_WALK && !shop.inside && !hall::inside() && city.airInside(player.x, player.z);
        if (city.hasAir) {
            air::In ai;
            ai.player = mode == MODE_WALK ? player : curPos; ai.dt = dt; ai.hour = shop.clockMin / 60.0f; ai.time = timeSec;
            ai.walk = mode == MODE_WALK && !shop.inside && !hall::inside() && rideBus < 0 && !own::driving() && !jobs::open() && !inEditor && flyT <= 0;
            ai.act = ai.walk && airBtn.width > 0 && !shop.holdingBox() && (IsKeyPressed(KEY_E) || plat::pressedIn(airBtn));
            air::update(city, shop, ai);
            // шаг 5.28: острова - покупка вилл, касса, бар; та же кнопка действия
            isl::In ii;
            ii.player = ai.player; ii.dt = dt; ii.hour = ai.hour; ii.time = timeSec; ii.walk = ai.walk; ii.act = ai.act;
            ii.moveF = moveF; ii.moveR = moveR; ii.yaw = yaw;
            {   // шаг 5.58: глубина - пробел вверх, Ctrl / Q / C вниз; на сенсорном экране кнопки справа
                float mu = 0;
                if (!inEditor && !jobs::open()) { if (IsKeyDown(KEY_SPACE)) mu += 1; if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_Q)) mu -= 1; }
                if (seaBtns) for (const plat::Touch& t : plat::touches()) { if (CheckCollisionPointRec(t.p, seaUp)) mu += 1; if (CheckCollisionPointRec(t.p, seaDown)) mu -= 1; }
                if (argSubDive > 0 && isl::rideKind() == isl::VK_SUB) mu = isl::subDepth() < argSubDive ? -1.0f : 0.0f;
                ii.moveU = mu; seaMove = mu;
                if (argSeaShow) isl::seaShow(yaw);
                if (argSubAt && frame > 3 && isl::rideKind() == isl::VK_SUB) ii.moveU = 0;
                seaBtns = plat::touch && mode == MODE_WALK && (isl::rideKind() == isl::VK_SUB || seaSwim || sw::tourPilot());
            }
            {   // шаг 5.29: лифт отеля - этаж выбирают цифрой или касанием кнопки
                const bool wasRide = isl::riding();
                if (isl::liftOpen()) {
                    for (int k = 0; k < 6; k++) if (IsKeyPressed(KEY_ONE + k) || (liftBtn[k].width > 0 && plat::pressedIn(liftBtn[k]))) { isl::liftGo(k + 1); ii.act = false; }
                    if (IsKeyPressed(KEY_ESCAPE)) isl::liftClose();
                }
                if (argIslLift && frame >= 3) isl::debugLift();
                isl::update(city, shop, ii);
                if (ii.moved && mode == MODE_WALK) { player = ii.player; yaw = ii.yaw; if (isl::riding() && !wasRide) pitch = -0.16f; }
                if (argIslRide >= 0 && frame == 2 && isl::zone(player.x, player.z)) {      // проверка: сразу за рулём прокатного транспорта
                    const isl::Layout& IL = isl::layout();
                    for (size_t k = 0; k < IL.vehs.size(); k++) if (IL.vehs[k].kind == argIslRide) {
                        player = {isl::IX + IL.vehs[k].u + 1.5f, 1.7f, isl::IZ + IL.vehs[k].v}; if (argIslRide >= 2) { V2 q = IL.pier1; player = {isl::IX + q.x, 1.8f, isl::IZ + q.z}; }
                        shop.money += 100000; isl::debugRide((int)k, shop); if (argSubAt && argIslRide == isl::VK_SUB) isl::debugRidePos(argSubPos[0], argSubPos[1], argSubPos[2] * DEG2RAD, argSubDive); if (argSubWalk[2] > 0 && argIslRide == isl::VK_SUB) isl::debugSubWalk(argSubWalk[0], argSubWalk[1]); break; }
                }
            }
            {   // шаг 5.30: Берлин - таблички у памятников, станция (обратная дорога)
                ber::In bi; bi.player = ai.player; bi.dt = dt; bi.hour = ai.hour; bi.time = timeSec; bi.walk = ai.walk; bi.act = ai.act && isl::prompt().empty();
                ber::update(city, shop, bi);
                if (argBerBus && !ber::riding() && !bj::riding() && frame > 3 && frame < 400) { if (ber::debugRide() || bj::debugRide()) { printf("BERBUS ride frame=%d\n", frame); fflush(stdout); } }
                if (bi.moved && mode == MODE_WALK) player = bi.player;      // шаг 5.32: поездка на автобусе
                bj::In ji; ji.player = mode == MODE_WALK ? player : ai.player; ji.dt = dt; ji.hour = ai.hour; ji.time = timeSec; ji.walk = ai.walk; ji.act = ai.act && isl::prompt().empty() && ber::prompt().empty();
                bj::update(city, shop, ji);                                   // шаг 5.32: Пекин
                sw::update(shop, mode == MODE_WALK ? player : ai.player, ai.walk, ai.act && isl::prompt().empty() && ber::prompt().empty() && bj::prompt().empty());      // шаг 5.45: Швейцария
                if (ji.moved && mode == MODE_WALK) player = ji.player;
                cq::update(shop, mode == MODE_WALK ? player : ai.player, ai.walk, ai.act && isl::prompt().empty() && ber::prompt().empty() && bj::prompt().empty() && sw::prompt().empty());      // шаг 5.72: Чунцин - остановка автобуса в аэропорт
                {   // шаг 5.75: канатная дорога через Янцзы - кабины ходят всегда, игрок едет по билету
                    Vector3 cp = mode == MODE_WALK ? player : ai.player;
                    if (cq::cable(shop, cp, dt, ai.walk, ai.act && isl::prompt().empty() && ber::prompt().empty() && bj::prompt().empty() && sw::prompt().empty()) && mode == MODE_WALK) player = cp;
                }
                {   // шаг 5.58: горные туры - вертолёт, лыжи, тропа
                    sw::TourIo ti; ti.player = mode == MODE_WALK ? player : ai.player; ti.yaw = yaw; ti.dt = dt; ti.time = timeSec; ti.moveF = moveF; ti.moveR = moveR;
                    ti.moveU = seaMove; ti.pitch = pitch; ti.fp = gFirstPerson;
                    ti.walk = ai.walk; ti.act = ai.act && isl::prompt().empty() && ber::prompt().empty() && bj::prompt().empty() && sw::prompt().empty();
                    if (argSwTour && frame == 3) { sw::debugTour(argSwTour, argSwTourT, shop, ti); ti.yaw += argCabLook[0] * DEG2RAD; }
                    sw::tour(shop, ti);
                    if (ti.moved && mode == MODE_WALK) { player = ti.player; yaw = ti.yaw; }
                    { static int prevTs = 0; const int ts = sw::tourState(); if (ts != prevTs && mode == MODE_WALK) pitch = ts == 2 ? -0.38f : ts == 1 || ts == 3 ? -0.06f : pitch; prevTs = ts; }      // на лыжах смотрим вдоль склона: видны носки лыж
                }
                // шаг 5.54: свой дом на любой карте - купить у двери, ночью лечь спать
                homes::update(shop, mode == MODE_WALK ? player : ai.player, ai.walk && !shop.inside && !hall::inside(),
                              ai.act && isl::prompt().empty() && ber::prompt().empty() && bj::prompt().empty() && sw::prompt().empty());
            }
            airText = !isl::prompt().empty() ? isl::prompt() : !ber::prompt().empty() ? ber::prompt() : !bj::prompt().empty() ? bj::prompt() : !sw::prompt().empty() ? sw::prompt() : !cq::prompt().empty() ? cq::prompt() : !homes::prompt().empty() ? homes::prompt() : air::prompt();
            airBtn = {0, 0, 0, 0};
            if (ai.walk && !airText.empty()) {
                float hw = std::min(SW * 0.8f, 180.0f + 9.0f * (float)airText.size() * 0.55f);
                airBtn = {SW * 0.5f - hw * 0.5f, SH * 0.70f, hw, touchUI ? 52.0f : 38.0f};
            }
            if (!shop.editor) air::collect(city, framePeople, mode == MODE_WALK ? player : curPos);
            if (!shop.editor) isl::collect(framePeople, mode == MODE_WALK ? player : curPos, timeSec);
            if (!shop.editor) ber::collect(framePeople, mode == MODE_WALK ? player : curPos, timeSec, dt, ai.hour);
            if (!shop.editor) bj::collect(framePeople, mode == MODE_WALK ? player : curPos, timeSec, dt, ai.hour);
            if (!shop.editor) cq::collect(framePeople, mode == MODE_WALK ? player : curPos, timeSec, dt, ai.hour);      // шаг 5.69: прохожие Чунцина
            // перелёт: экран темнеет, игрок оказывается в другом аэропорту, часы уходят вперёд на время в пути
            if (argIslFly > 0 && frame == 3) { flyDest = argIslFly; flyT = 0.001f; }
            if (argIsl && frame == 3) printf("ISLPOS %.1f %.1f y=%.2f floor=%d blocked=%d ride=%d\n", player.x - isl::IX, player.z - isl::IZ, player.y, isl::hotelFloor(), (int)city.blocked(player.x, player.z, 0.3f), isl::rideKind());
            if (int fr = isl::takeFly()) { flyDest = fr; flyT = 0.001f; snd::play(snd::BEEP, 0.4f); }
            if (int fr = ber::takeFly()) { flyDest = fr; flyT = 0.001f; isl::setTicket(0); }
            if (int fr = bj::takeFly()) { flyDest = fr; flyT = 0.001f; isl::setTicket(0); }
            if (int fr = cq::takeFly()) { flyDest = fr; flyT = 0.001f; isl::setTicket(0); }      // шаг 5.72: из Чунцина домой
            if (int fr = sw::takeFly()) { flyDest = fr; flyT = 0.001f; isl::setTicket(0); }
            if (argSw && frame == 3) printf("SWPOS %.1f %.1f y=%.2f blocked=%d\n", player.x - sw::SX, player.z - sw::SZ, player.y, (int)city.blocked(player.x, player.z, 0.3f));
            if (argBj && frame == 3) printf("BJPOS %.1f %.1f blocked=%d\n", player.x - bj::JX, player.z - bj::JZ, (int)city.blocked(player.x, player.z, 0.3f));
            if (argBer && frame == 3) printf("BERPOS %.1f %.1f blocked=%d\n", player.x - ber::BX, player.z - ber::BZ, (int)city.blocked(player.x, player.z, 0.3f));
            if (flyT > 0) {
                float before = flyT;
                const float TM = FLY_T0 + flyLeg[0].dur, TE = TM + flyLeg[1].dur;
                flyT += std::min(dt, 0.1f) * (argFlyAt >= 0 ? (flyT < argFlyAt ? 40.0f : 0.0f) : argIslFly > 0 ? 20.0f : 1.0f);
                if (argFlyAt >= 0 && flyT > argFlyAt) flyT = argFlyAt;
                if (before < FLY_T0 && flyT >= FLY_T0) {            // экран потемнел - игрок уже в кресле
                    float ny2 = yaw;
                    V2 q2 = flyDest == 7 ? sw::arrival(ny2) : flyDest == 5 ? (cq::hasFlight() ? cq::arrival(ny2) : bj::arrival(ny2)) : flyDest == 3 ? ber::arrival(ny2) : isl::arrival(flyDest == 4 || flyDest == 6 || flyDest == 8 ? 2 : flyDest, city, ny2);
                    flySetup(0, flyDest, player, q2); flySetup(1, flyDest, player, q2);
                    flyLegNow = -1; mode = MODE_WALK;
                }
                if (flyT > FLY_T0 + 2.0f && flyT < TE - 1.0f && argFlyAt < 0 && argIslFly <= 0 && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || (touchUI && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && GetMouseY() > SH * 0.8f))) flyT = TE - 0.9f;      // пропустить
                flyCabOn = flyT >= FLY_T0 && flyT < TE;
                if (flyCabOn) {
                    const int leg = flyT < TM ? 0 : 1;
                    flyCab = flyPose(flyLeg[leg], flyT - (leg ? TM : FLY_T0));
                    if (leg != flyLegNow) { flyLegNow = leg; yaw = PI - flyCab.ang - 1.05f + argCabLook[0] * DEG2RAD; pitch = -0.10f + argCabLook[1] * DEG2RAD; }      // взгляд - в окно, чуть вперёд
                }
                if (before < TE && flyT >= TE) {
                    float ny = yaw;
                    V2 q = flyDest == 7 ? sw::arrival(ny) : flyDest == 5 ? (cq::hasFlight() ? cq::arrival(ny) : bj::arrival(ny)) : flyDest == 3 ? ber::arrival(ny) : isl::arrival(flyDest == 4 || flyDest == 6 || flyDest == 8 ? 2 : flyDest, city, ny);
                    if (flyDest == 7) isl::setTicket(8);      // шаг 5.45: обратная часть швейцарского билета - от вокзала в деревне
                    if (flyDest == 5) isl::setTicket(6);
                    if (flyDest == 3) isl::setTicket(4);        // обратная часть билета: со станции Brandenburger Tor
                    player = {q.x, 1.7f, q.z}; yaw = ny; pitch = 0; mode = MODE_WALK;
                    shop.clockMin = std::min(shop.clockMin + (flyDest >= 7 ? 270.0f : flyDest >= 5 ? 420.0f : flyDest >= 3 ? 300.0f : 220.0f), 23.8f * 60.0f);
                    if (flyDest == 7) shop.notify("Швейцария! Вы в горной деревне: за рекой — луг и скальная стена. Домой — от вокзала у главной улицы (на карте ✈): подойдите и нажмите E", 10.0f);
                    else if (flyDest == 8) shop.notify("Самолёт из Швейцарии приземлился в Самаре. С возвращением!", 7.0f);
                    else
                    if (flyDest == 5 && cq::hasFlight()) shop.notify("Чунцин! Вы на улице Цзоужун, впереди — памятник Цзефанбэй. Домой — с этой же остановки (на карте ✈): нажмите E", 10.0f);
                    else if (flyDest == 5) shop.notify("Пекин! Вы у метро «Тяньаньмэнь-Восток», впереди — площадь. Домой — от любой синей стелы «PEK» (на карте ✈): подойдите и нажмите E", 10.0f);
                    else if (flyDest == 6) shop.notify(cq::hasFlight() ? "Самолёт из Чунцина приземлился в Самаре. С возвращением!" : "Самолёт из Пекина приземлился в Самаре. С возвращением!", 7.0f);
                    else
                    if (flyDest == 3) shop.notify("Берлин! Вы у станции Brandenburger Tor. Домой — от любой синей стелы «BER» (на карте ✈): подойдите и нажмите E", 10.0f);
                    else if (flyDest == 4) shop.notify("Самолёт из Берлина приземлился в Самаре. С возвращением!", 7.0f);
                    else shop.notify(flyDest == 1 ? "Добро пожаловать на Исла-Дораду! В пути 3 ч 40 мин. Обратный билет — в кассе аэровокзала" : "Самолёт приземлился в Самаре. В пути 3 ч 40 мин", 8.0f);
                    if (argIslFly > 0) printf("ISLFLY dest=%d at %.1f %.1f zone=%d blocked=%d\n", flyDest, player.x, player.z, (int)isl::zone(player.x, player.z), (int)city.blocked(player.x, player.z, 0.3f));
                }
                if (flyT > TE + 1.5f) { flyT = 0; flyCabOn = false; }
            }
        }
        // ---- шаг 5.56: игра по локальной сети
        if (lanWant != (gSet.lan || argLan)) {
            lanWant = gSet.lan || argLan;
            if (lanWant) { if (!mp::start(lanName(), argLanPort)) shop.notify(std::string("Сеть не включилась: ") + net::error(), 5.0f); else shop.notify("Игра по сети включена. Другие игроки в той же сети Wi-Fi появятся сами", 5.0f); }
            else { mp::syncStop(shop); mp::stop(); lentBus = -1; }
        }
        {   // шаг 5.57: имя и внешность меняют в телефоне («Сеть» - «Профиль»)
            jobs::NetState& NS = jobs::net();
            if (NS.dirty) { NS.dirty = false; gSet.nick = NS.nick; gSet.av = NS.av; gSet.av2 = NS.av2; saveSettings(); }
            else if (argName.empty() && NS.nick != lanName() && !jobs::open()) NS.nick = lanName();      // имя сменили в настройках
            if (!mp::on()) { NS.on = false; NS.peers.clear(); }
            if (jobs::open() ? NS.preview : argAvatar) {       // редактор открыт: игрок видит себя перед собой, левее телефона
                ppl::Inst me; const float sy = std::sin(yaw), cy = std::cos(yaw);
                me.pos = {player.x + sy * 2.5f - cy * 0.62f, player.y - 1.7f, player.z - cy * 2.5f - sy * 0.62f};
                me.ang = -yaw + 0.22f; me.av = gSet.av; me.av2 = gSet.av2; me.sex = (gSet.av >> 30) & 1; me.look = 12345u;
                me.clip = me.clip2 = ppl::CLIP_IDLE; me.t = me.t2 = (float)GetTime(); me.blend = 1; me.inside = gIndoor;
                framePeople.push_back(me);
            }
        }
        if (mp::on() && mp::gName != lanName()) { mp::gName = lanName(); net::setName(mp::gName); }      // сменили имя: сеть не перезапускаем
        {
            const bool mpAct = mpBtn.width > 0 && ((IsKeyPressed(KEY_E) && !shop.holdingBox()) || plat::pressedIn(mpBtn) || (argLanPax && !mp::gPaxHost));
            mpBtn = {0, 0, 0, 0}; mpHint.clear();
            if (mp::on()) {
                const uint32_t myId = net::myId();
                if (mp::gPaxHost && !mp::paxOn()) { mp::paxLeave(player); shop.notify("Водитель вышел из машины", 3.0f); }
                if (rideBus >= 0) {                                 // автобус из сети пропал - выходим там, где он был
                    const traffic::BusState b0 = traffic::busState(rideBus);
                    if (b0.puppet && !mp::busOwner(rideBus)) {
                        player = traffic::busPoint(rideBus, 1.72f, 1.7f, rideLz);
                        traffic::busSit(-1); traffic::busHold(-1); rideBus = -1; rideSeat = -1;
                        shop.notify("Автобус пропал: игрок, который в нём ехал первым, ушёл далеко или вышел из сети", 5.0f);
                    }
                }
                net::Packet me;
                const bool inH = hall::inside();
                me.zone = shop.inside ? net::Z_SHOP : inH ? net::Z_HALL : inBank ? net::Z_BANK : inAir ? net::Z_AIR : net::Z_STREET;
                me.place = shop.inside ? shop.cur : inH ? hall::entrance() : -1;
                me.x = player.x; me.y = player.y - 1.7f; me.z = player.z; me.yaw = PI - yaw;
                me.speed = dt > 1e-4f ? std::min(6.0f, std::hypot(player.x - mpLast.x, player.z - mpLast.z) / dt) : 0.0f;
                mpLast = player;
                me.look = gSet.av; me.pad0 = (uint8_t)(gSet.av2 & 255u); me.pad1 = (uint8_t)((gSet.av2 >> 8) & 255u);      // шаг 5.57: внешность из редактора
                me.clockMin = shop.clockMin; me.day = shop.day; me.weather = (uint8_t)env::S.kind; me.season = (uint8_t)env::S.season;
                const bool dark = gSky.night > 0.35f || gFx.fog > 0.5f;
                if (own::driving()) mpCar = own::current();
                if (mpCar >= own::count()) mpCar = -1;
                if (mpCar >= 0) {                                   // своя машина видна другим и тогда, когда она стоит
                    const own::Car& oc = own::car(mpCar);
                    me.carOn = 1; me.pad3 = (uint8_t)(mpCar + 1); me.cx = oc.x; me.cz = oc.z; me.cyaw = oc.ang; me.cv = own::driving() ? own::speedMs() : 0.0f;
                    std::strncpy(me.cmodel, oc.model.c_str(), sizeof me.cmodel - 1);
                    if (dark && own::driving()) me.flags |= 2;
                }
                if (flyT > 0) { me.veh = net::V_JET; me.place = flyDest; }
                else if (own::driving()) me.veh = net::V_CAR;
                else if (rideBus >= 0) {
                    const traffic::BusState b1 = traffic::busState(rideBus);
                    me.veh = net::V_BUS; me.sit = rideSeat >= 0;
                    me.host = b1.puppet ? mp::busOwner(rideBus) : myId;
                    const float rx = player.x - b1.x, rz = player.z - b1.z;
                    me.lz = rx * b1.f.x + rz * b1.f.z; me.lx = -rx * b1.f.z + rz * b1.f.x;
                    me.ly = player.y - (rideSeat >= 0 ? 1.14f : 1.56f);
                    if (!b1.puppet) { lentBus = rideBus; lentTag = b1.tag; lentIdle = 0; }
                } else if (mp::gPaxHost) { me.veh = net::V_PAX; me.host = mp::gPaxHost; }
                else if (isl::riding() || ber::riding() || bj::riding() || cq::riding()) me.veh = net::V_RIDE;
                if (lentBus >= 0) {                                 // автобус, в который я вошёл первым: его место другим игрокам сообщаю я
                    const traffic::BusState lb = traffic::busState(lentBus);
                    const bool used = rideBus == lentBus || mp::ridersOf(myId);
                    lentIdle = used ? 0.0f : lentIdle + dt;
                    if (!lb.ok || lb.puppet || lb.tag != lentTag || lentIdle > 3.0f) { lentBus = -1; traffic::busLend(-1); }
                    else { me.busOn = 1; me.bx = lb.x; me.bz = lb.z; me.byaw = lb.yaw; me.bv = lb.v; if (lb.open) me.flags |= 1; traffic::busLend(lentBus); }
                }
                mpZone = me.zone; mpPlace = me.place; mpBusHost = me.host;
                mp::tick(me, dt);
                {   // шаг 5.57: общий мир - машины, магазины, жильё, переводы
                    jobs::NetState& NS = jobs::net();
                    if (argLanPay > 0 && GetTime() > 4.0 && mp::count() > 0) { NS.payTo = mp::gPeers[0].p.id; NS.payAmt = std::min(argLanPay, shop.money); argLanPay = 0; }
                    if (NS.payTo) { mp::pay(shop, NS.payTo, NS.payAmt); NS.payTo = 0; NS.payAmt = 0; }
                    mp::sync(shop, mpCar);
                    if (argLanDbg && frame % 30 == 0) printf("LANSYNC cars=%d lots=%d homes=%d payIn=%d payAck=%d sent=%d money=%lld nethomes=%d\n", mp::gStat[0], mp::gStat[1], mp::gStat[2], mp::gStat[3], mp::gStat[4], mp::gStat[5], shop.money, hall::netHomeCount());
                }
                mp::puppets();
                for (const std::string& s : mp::gNews) shop.notify(s, 4.0f);
                mp::gNews.clear();
                const float bh = touchUI ? 50.0f : 36.0f;
                if (mp::gPaxHost) {                                 // едем пассажиром: место - справа от водителя
                    cabin::State cs;
                    if (mp::paxState(cs)) {
                        if (mpPaxWas) yaw -= cs.ang - mpPaxAng;
                        mpPaxAng = cs.ang; mpPaxWas = true;
                        player = {cs.x, 1.7f, cs.z};
                        mpBtn = {SW * 0.5f - 120, SH * 0.72f, 240, bh};
                        mpHint = touchUI ? "Выйти из машины" : "E — выйти из машины";
                        if (mpAct) { if (std::fabs(cs.speed) < 4.0f) { mp::paxLeave(player); mpPaxWas = false; } else shop.notify("На ходу не выйти: попросите водителя остановиться", 3.0f); }
                    }
                } else {
                    mpPaxWas = false;
                    if (mode == MODE_WALK && !shop.inside && !inH && rideBus < 0 && !own::driving() && flyT <= 0 && !inBank && !inAir) {
                        if (mp::Peer* q = mp::nearCar(player, 3.6f)) {
                            mpBtn = {SW * 0.5f - 170, SH * 0.72f - (busBtn.width > 0 ? bh + 8 : 0.0f), 340, bh};
                            mpHint = std::string(touchUI ? "Сесть в машину · " : "E — сесть в машину · ") + q->p.name;
                            if (mpAct) mp::gPaxHost = q->p.id;
                        }
                    }
                }
                mp::collect(framePeople, mpZone, mpPlace, rideBus, mpBusHost, player);
                if (argLanDbg && frame % 30 == 0) printf("LAN %s\n", mp::info().c_str());
            }
        }
        if (hall::inside()) hall::guestsCollect(framePeople);      // шаг 5.63: гости в своём жилье
        gPeople = &framePeople;
        ex.dyn.push_back(&shop.signs);
        ex.items = true;
        gCabOn = false;
        if (shop.editor) {
            vp = shop.editorView(aspect);
            ex.world = false; ex.ceiling = false;
            curPos = player;
        } else if (mode == MODE_WALK) {
            // шаг 5.36: в транспорте - глаза на месте водителя или пассажира, салон рисуется поверх кадра
            gCabOn = !shop.inside && !hall::inside() && (own::cabinState(gCabSt) || isl::cabinState(gCabSt) || ber::cabinState(gCabSt) || bj::cabinState(gCabSt) || (mp::on() && mp::paxState(gCabSt)));
            if (flyT > 0 && flyCabOn) { gCabOn = true; gCabSt = flyCab; }          // шаг 5.37: в полёте - кресло у окна
            {   // сел - взгляд вперёд; автобус поворачивает - взгляд поворачивается вместе с ним (машину и прокат ведут их update)
                static bool wasCab = false; static float cabAng = 0;
                if (gCabOn && !wasCab && gCabSt.kind != cabin::JET) { yaw = PI - gCabSt.ang + argCabLook[0] * DEG2RAD; pitch = argCabLook[1] * DEG2RAD - (gCabSt.kind == cabin::CAR ? 0.10f : 0.06f); }
                else if (gCabOn && gCabSt.kind == cabin::DECK) yaw -= gCabSt.ang - cabAng;
                wasCab = gCabOn; cabAng = gCabSt.ang;
            }
            if (gCabOn) player = cabin::eye(gCabSt);
            Vector3 f = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
            vp.camPos = player;
            Vector3 upv = {0, 1, 0};
            if (const float rr = gInSwiss ? sw::camRoll() : 0.0f; rr != 0.0f) upv = {std::cos(yaw) * std::sin(rr), std::cos(rr), std::sin(yaw) * std::sin(rr)};      // шаг 5.61: на лыжах камера кренится в дугу
            vp.view = MatrixLookAt(player, Vector3Add(player, f), upv);
            vp.proj = MatrixPerspective(jobs::camFov(68.0f) * DEG2RAD, aspect, 0.15, gInSwiss ? 15000.0 : 4500.0); gFarClip = gInSwiss ? 15000.0f : 4500.0f;      // шаг 5.52: горы тянутся на 9 км (шаг 5.58: камера телефона приближает)
            Vector3 ce, ca;
            if (shop.pc == 3 && shop.cctvView(ce, ca)) {            // на экране - картинка с камеры наблюдения
                vp.camPos = ce;
                vp.view = MatrixLookAt(ce, ca, {0, 1, 0});
                vp.proj = MatrixPerspective(82 * DEG2RAD, aspect, 0.1, 4500.0); gFarClip = 4500.0f;
            }
            vp.shadowExtent = perf::T.shadowExtent;
            vp.shadowFocus = {player.x + f.x * 95, 0, player.z + f.z * 95};
            curPos = player;
        } else if (mode == MODE_FLY) {
            Vector3 f = {std::sin(flyYaw) * std::cos(flyPitch), std::sin(flyPitch), -std::cos(flyYaw) * std::cos(flyPitch)};
            vp.camPos = flyPos;
            vp.view = MatrixLookAt(flyPos, Vector3Add(flyPos, f), {0, 1, 0});
            vp.proj = MatrixPerspective(62 * DEG2RAD, aspect, 0.3, gInSwiss ? 16000.0 : 6000.0); gFarClip = gInSwiss ? 16000.0f : 6000.0f;
            float E = std::clamp(120.0f + flyPos.y * 2.2f, 150.0f, 700.0f);
            vp.shadowExtent = E;
            // точка на земле, куда смотрит камера (с ограничением дальности)
            float tHit = f.y < -0.05f ? std::min(flyPos.y / -f.y, E * 0.9f) : E * 0.7f;
            vp.shadowFocus = {flyPos.x + f.x * tHit, 0, flyPos.z + f.z * tHit};
            curPos = flyPos;
        } else {
            vp.camPos = {mapX, 900, mapZ};
            vp.view = MatrixLookAt(vp.camPos, {mapX, 0, mapZ}, {0, 0, -1});
            vp.proj = MatrixOrtho(-mapSize * aspect / 2, mapSize * aspect / 2, -mapSize / 2, mapSize / 2, 1, 2000);
            vp.fog = false;
            vp.shadowExtent = std::clamp(mapSize * std::max(aspect, 1.0f) * 0.55f, 100.0f, 1300.0f);
            vp.shadowFocus = {mapX, 0, mapZ};
            curPos = {mapX, 0, mapZ};
        }

        edgeMsgT = std::max(0.0f, edgeMsgT - dt);
        ppl::setClimate(env::localTemp(), gFx.rain);          // шаг 5.16: одежда прохожих по погоде
        shop.streetMud = std::clamp(std::max(std::max(env::S.wet * 0.9f, env::S.rain), env::S.snow * 0.8f), 0.0f, 1.0f);      // шаг 5.19: следы на полу магазина
        shop.streetSlush = env::S.snow;
        if (trafficOn && !shop.editor) {        // живые улицы вокруг игрока (или камеры)
            traffic::Blocker bl[14]; int nb = 0;
            float ocx, ocz;
            if (own::carPos(ocx, ocz)) bl[nb++] = {ocx, ocz, 2.3f};          // шаг 5.18: машины тормозят перед машиной игрока, а не перед камерой за ней
            else if (mode == MODE_WALK && !shop.inside && rideBus < 0) bl[nb++] = {player.x, player.z, 0.45f};
            float tx, tz;
            if (shop.truckSpot(tx, tz)) bl[nb++] = {tx, tz, 3.4f};
            if (mp::on()) nb = mp::blockers(bl, nb, 14);
            Vector3 lookDir = mode == MODE_WALK ? Vector3{std::sin(yaw), 0, -std::cos(yaw)} : mode == MODE_FLY ? Vector3{std::sin(flyYaw), 0, -std::cos(flyYaw)} : Vector3{0, 0, -1};
            traffic::update(dt, curPos, lookDir, shop.clockMin / 60.0f, bl, nb);
            traffic::collect(framePeople);
            {   // шаг 5.12: сообщение о происшествии
                std::string nw = traffic::takeNews();
                if (!nw.empty()) shop.notify(nw, 6.0f);
            }
        }
        {   // сидящие на скамейках: днём, рядом с камерой
            float hr = shop.clockMin / 60.0f;
            if (hr > 8.0f && hr < 20.5f)
                for (const ppl::Inst& s0 : gSitters) {
                    float dx = s0.pos.x - curPos.x, dz = s0.pos.z - curPos.z;
                    if (dx * dx + dz * dz > 110.0f * 110.0f) continue;
                    ppl::Inst in = s0;
                    in.t = in.t2 = s0.t + timeSec;
                    framePeople.push_back(in);
                }
        }
        if (!shop.editor) {                 // шаг 5.16: музыканты и собаки на поводках
            {   // ---- шаг 5.18: звуки окружения (записи из assets/sound)
                static float stepAcc = 0, thunderT = -1, flashPrev = 0; static Vector3 stepPrev = player; static bool wasIn = false, wasHall = false, wasDrive = false;
                const bool inShop = shop.inside, inHall = hall::inside() || inBank || inAir, drive = own::driving(), inBus = rideBus >= 0;
                const bool under = inShop || inHall || inBus;
                const float out = under ? 0.0f : 1.0f, muf = under ? (inHall ? 0.22f : 0.35f) : 1.0f;      // под крышей улица слышна глухо
                const bool walkNow = mode == MODE_WALK && !inEditor;
                // шаги
                float mv = std::hypot(player.x - stepPrev.x, player.z - stepPrev.z);
                stepPrev = player;
                if (walkNow && !drive && !inBus && !isl::riding() && !ber::riding() && !bj::riding() && !cq::riding() && !sw::tourBusy() && mv < 1.5f) {
                    stepAcc += mv;
                    float stride = fast && !under ? 1.15f : 0.78f;
                    if (stepAcc >= stride) {
                        stepAcc = 0;
                        snd::play(under ? snd::STEP_W : gFx.snow > 0.3f ? snd::STEP_S : snd::STEP_A, under ? 0.32f : 0.42f);
                    }
                } else stepAcc = 0;
                // двери и машина
                if (inShop != wasIn || inHall != wasHall) snd::play((inShop && !wasIn) || (inHall && !wasHall) ? snd::DOOR_OPEN : snd::DOOR_CLOSE, 0.5f);
                if (drive != wasDrive) { snd::play(snd::CARDOOR, 0.7f); if (drive) snd::play(snd::ENGINE_START, 0.6f); }
                wasIn = inShop; wasHall = inHall; wasDrive = drive;
                if (drive && IsKeyPressed(KEY_G)) snd::play(snd::HORN, 0.8f);
                // погода
                snd::loop(snd::L_RAIN, walkNow || mode == MODE_FLY ? std::clamp(gFx.rain * 1.1f, 0.0f, 1.0f) * muf : 0.0f);
                snd::loop(snd::L_WIND, walkNow || mode == MODE_FLY ? std::clamp(gFx.snowfall * 0.45f + std::max(0.0f, gFx.wind - 0.45f) * 0.7f + gFx.rain * 0.15f, 0.0f, 0.6f) * muf : 0.0f);
                if (gFx.flash > 0.5f && flashPrev < 0.2f && thunderT < 0) thunderT = 0.35f + (GetRandomValue(0, 100) / 100.0f) * 1.4f;
                flashPrev = gFx.flash;
                if (thunderT >= 0) { thunderT -= dt; if (thunderT < 0) snd::play(snd::THUNDER, under ? 0.5f : 0.95f); }
                // город и птицы
                const float night = std::clamp(gSky.night, 0.0f, 1.0f);
                snd::loop(snd::L_CITY, walkNow && !isl::zone(curPos.x, curPos.z) ? (0.42f - 0.24f * night) * muf * (trafficOn ? 1.0f : 0.4f) : 0.0f);
                const bool warm = env::S.tempC > 8.0f && gFx.snow < 0.2f;
                snd::loop(snd::L_BIRDS, walkNow && warm ? std::max(0.0f, 0.3f - night * 0.4f - gFx.rain * 0.5f) * out : 0.0f);
                snd::loop(snd::L_ROOM, walkNow && (inHall || inShop) ? 0.5f : 0.0f);
                if (inShop && walkNow) snd::radio(0.13f, shop.cur + (int)(shop.clockMin / 180.0f));        // радио в магазине: мелодия меняется раз в три часа
                // двигатель: своя машина или автобус
                float kmh = own::speedKmh();
                const bool isr = isl::riding() && walkNow; const float ik = isl::rideKmh(); const int irk = isl::rideKind();     // шаг 5.29: электрокар тихий, скутер и лодка тарахтят
                snd::loop(snd::L_ENGINE, isr ? (irk == 0 ? 0.10f : 0.26f) + std::min(0.2f, ik / 150.0f) : drive ? 0.42f + std::min(0.25f, kmh / 200.0f) : inBus ? 0.4f : 0.0f,
                          isr ? (irk == 0 ? 1.5f : irk == 1 ? 1.25f : irk == 2 ? 0.95f : 0.6f) + ik / 60.0f : drive ? 0.8f + kmh / 62.0f : 0.72f);
                { float hp = 1.0f; const float hv = sw::tourSound(hp); if (hv > 0.01f) snd::loop(snd::L_ENGINE, hv, hp); }      // шаг 5.58: вертолёт
                if (sw::skiWind() > 0.02f) snd::loop(snd::L_WIND, 0.12f + 0.5f * sw::skiWind(), 0.9f + 0.5f * sw::skiWind());     // и ветер в ушах на лыжах
                snd::loop(snd::L_LIFT, hall::liftMoving() ? 0.55f : 0.0f);
                // сирена служб, едущих на вызов
                float side = 0, sd = trafficOn ? traffic::sirenNear(curPos, &side, yaw) : 1e9f;
                {   // шаг 5.27: гул самолёта
                    float jp = 1.0f, jv = city.hasAir && (walkNow || mode == MODE_FLY) ? air::jetSound(city, curPos, jp) : 0.0f;
                    if (flyT > 0) { jv = std::max(jv, flyCabOn ? 0.55f + 0.25f * std::clamp(1.0f - (flyT - FLY_T0) / 9.0f, 0.0f, 1.0f) * (flyLegNow == 0 ? 1.0f : 0.0f) : 0.3f); jp = flyCabOn ? 0.8f + 0.3f * std::clamp(flyCab.speed / 82.0f, 0.0f, 1.0f) : 1.0f; }
                    snd::loop(snd::L_JET, jv * (under ? 0.45f : 1.0f), jp);
                    float sea = 0;                                      // шаг 5.28: прибой - чем ближе к воде, тем громче
                    if (isl::zone(curPos.x, curPos.z) && (walkNow || mode == MODE_FLY)) sea = (0.14f + 0.5f * std::clamp(1.0f - isl::shore(curPos.x - isl::IX, curPos.z - isl::IZ) / 150.0f, 0.0f, 1.0f)) * (under ? 0.4f : 1.0f);
                    snd::loop(snd::L_SEA, sea);
                }
                snd::loop(snd::L_SIREN, sd < 260.0f && walkNow ? std::clamp(1.0f - sd / 260.0f, 0.0f, 1.0f) * 0.7f * muf : 0.0f, 1.0f, 0.5f - side * 0.35f);
            }
            life::In& li = gLifeIn;
            li.player = curPos; li.yaw = yaw; li.dt = dt; li.hour = shop.clockMin / 60.0f; li.time = timeSec; li.yearDay = env::S.yearDay; li.day = shop.day;
            li.rain = gFx.rain; li.snow = gFx.snowfall; li.touch = touchUI; li.SW = SW; li.SH = SH;
            li.ground = gFx.snow; li.leaf = std::max(gFx.season[0], gFx.season[1]) * (gFx.season[1] > 0.97f ? 0.0f : 1.0f);
            li.walk = mode == MODE_WALK && !shop.inside && rideBus < 0 && !hall::inside() && !jobs::open() && !own::driving() && own::actBtn().width <= 0;
            li.act = li.walk && IsKeyPressed(KEY_E) && !shop.holdingBox();
            life::update(shop, li, framePeople);
            if ((frame == 3 || frame == shotFrames - 1) && getenv("SHOPSIM_LIFEDIAG")) { printf("LIFE %s\n", life::info().c_str()); fflush(stdout); }
        }
        streetTimer -= dt;
        if (streetTimer <= 0) {
            streetTimer = 0.4f;
            const Road* r = city.nearestNamedRoad(curPos.x, curPos.z, 90.0f);
            street = r ? r->name : "";
        }

        // ============================================================ рисование
        if (hall::inside() && !shop.editor) {      // шаг 5.15: в подъезде из моделей рисуется только обстановка квартиры
            ex.dyn.clear(); ex.world = true; ex.items = true; ex.people = true; hall::collect(ex.dyn);     // шаг 5.16: за окнами - настоящая улица
            mdl::dynBegin(); hall::submitItems();
        } else {
            shop.collectDyn(ex.dyn, vp.camPos);
            shop.submitItems(vp.camPos);
        }
        if (ex.world && !shop.editor) life::collect(ex.dyn);
        if (ex.world && !shop.editor && trafficOn) bj::submit(vp.camPos, timeSec, dt, player);       // шаг 5.32: машины и автобусы Пекина
        if (ex.world && !shop.editor && trafficOn) ber::submit(vp.camPos, timeSec, dt, player);      // шаг 5.30: машины на улицах Берлина
        if (ex.world && !shop.editor) isl::submit(vp.camPos, timeSec);                   // шаг 5.28: лодки на волнах, самолёт на острове
        if (ex.world && !shop.editor) sw::submit(vp.camPos, timeSec);                    // шаг 5.58: вертолёт, лыжи, коровы и олени в Швейцарии
        if (ex.world && !shop.editor) cq::submit(vp.camPos, timeSec, dt, player, shop.clockMin / 60.0f, trafficOn);                             // шаг 5.75: кабины канатной дороги в Чунцине
        if (ex.world && !shop.editor) homes::submit(vp.camPos);                          // шаг 5.60: дворы купленных домов
        if (ex.world && !shop.editor && city.hasAir) air::submit(city, vp.camPos);       // шаг 5.27: самолёты и багаж
        if (shovelShow > 0 && ex.world && mode == MODE_WALK && !shop.inside) {       // шаг 5.13: лопата в руках
            if (shovelId == -2) shovelId = mdl::item("shovel");
            if (shovelId >= 0) {
                float u = digT > 0 ? 1.0f - digT / 0.55f : 1.0f;
                float sw = std::sin(std::min(u, 1.0f) * PI);                       // взмах: вперёд-вниз и обратно
                float fx = std::sin(yaw), fz = -std::cos(yaw);
                float lift = digT > 0 ? std::max(0.0f, u - 0.55f) * 0.8f : 0.0f;       // в конце взмаха лопата идёт вверх и в сторону: бросок
                if (shovelFull) { sw = digT > 0 ? sw : 0.0f; lift = 0.16f; }           // шаг 5.36: с грузом лопата приподнята и ждёт броска
                float hide = std::min(1.0f, shovelShow / 0.4f);
                // лопата держится относительно взгляда: черенок входит в кадр снизу справа, совок впереди
                Matrix M = MatrixMultiply(MatrixRotateX(0.25f + 0.30f * sw - lift), MatrixRotateY(0.18f - lift * 0.7f * digSide));
                M = MatrixMultiply(M, MatrixTranslate(-0.28f, -0.32f - 0.10f * sw + lift * 0.25f - (1.0f - hide) * 0.7f, 0.20f + 0.25f * sw));
                M = MatrixMultiply(M, MatrixRotateX(-pitch));
                M = MatrixMultiply(M, MatrixRotateY(std::atan2(fx, fz)));
                M = MatrixMultiply(M, MatrixTranslate(player.x, player.y, player.z));
                mdl::dynAddOut(shovelId, M);
            }
        }
        if (trafficOn && ex.world) (traffic::setDark(gSky.night > 0.35f || gFx.fog > 0.5f || gFx.rain > 0.6f), traffic::submit(vp.camPos));
        if (ex.world) { own::submit(gSky.night > 0.35f || gFx.fog > 0.5f); if (mp::on()) mp::submitCars(gSky.night > 0.35f || gFx.fog > 0.5f); jobs::prepPhoto(); }
        // шаг 5.8: следы на снегу - игрок, прохожие, колёса машин
        gIndoor = shop.inside || rideBus >= 0 || hall::inside() || inBank || inAir;
        {   // шаг 5.57: внутри частного дома сам дом не рисуется - из окон комнат видно улицу, а не изнанку фасада
            const bool was = gCutOn;
            const int he = hall::inside() && !shop.editor ? hall::entrance() - 100000 : -1;
            if (he >= 0 && he < homes::count()) {
                const homes::Home& h = homes::get(he);
                const float rx = h.nz, rz = -h.nx, mx = h.x - h.nx * 1.5f, mz = h.z - h.nz * 1.5f;
                const float ca = (h.ba0 + h.ba1) * 0.5f, cn = (h.bn0 + h.bn1) * 0.5f;
                gCutA[0] = mx + rx * ca + h.nx * cn; gCutA[1] = mz + rz * ca + h.nz * cn; gCutA[2] = rx; gCutA[3] = rz;
                gCutB[0] = (h.ba1 - h.ba0) * 0.5f + 1.3f; gCutB[1] = (h.bn1 - h.bn0) * 0.5f + 1.3f; gCutB[2] = player.y - 1.7f - 0.04f;
                gCutC[2] = gCutC[3] = 0;
                float cy = 0, hole[4];
                if (hall::houseCut(cy, hole)) {              // шаг 5.62: дом с лестницей - вырез не поднимается выше первого этажа и покрывает клетку
                    gCutB[2] = std::min(gCutB[2], cy);
                    const float ddx = hole[0] - gCutA[0], ddz = hole[1] - gCutA[1];
                    gCutB[0] = std::max(gCutB[0], std::fabs(ddx * rx + ddz * rz) + hole[2] + 0.2f);
                    gCutB[1] = std::max(gCutB[1], std::fabs(ddz * rx - ddx * rz) + hole[3] + 0.2f);
                    gCutC[0] = hole[0]; gCutC[1] = hole[1]; gCutC[2] = hole[2]; gCutC[3] = hole[3];
                }
                gCutOn = true;
            } else if (was) { gCutOn = true; cutSet(false); gCutOn = false; }
        }
        gPrecipIn = nullptr;
        if (gIndoor && !inBank && !inAir) {
            if (hall::inside()) gPrecipIn = [](float x, float y, float z) { return hall::roomPoint(x, y, z); };
            else if (shop.inside) { const Shop* sp = &shop; gPrecipIn = [sp](float x, float, float z) { return sp->inCurLot(x, z); }; }
            else if (rideBus >= 0) {
                const traffic::BusState b = traffic::busState(rideBus);
                gPrecipIn = [b](float x, float y, float z) { const float dx = x - b.x, dz = z - b.z, lz = dx * b.f.x + dz * b.f.z, lx = -dx * b.f.z + dz * b.f.x; return y < 3.4f && std::fabs(lz) < 6.3f && std::fabs(lx) < 1.4f; };
            }
        }
        if (gFx.snow > 0.04f && ex.world) {
            static Vector3 lastStep = {1e9f, 0, 1e9f}; static int foot = 0;
            if (mode == MODE_WALK && !shop.inside && rideBus < 0 && !inBank && !inAir) {
                float d = std::hypot(player.x - lastStep.x, player.z - lastStep.z);
                if (d > 3.0f) lastStep = player;
                else if (d > 0.62f) {
                    float a = std::atan2(player.x - lastStep.x, player.z - lastStep.z);
                    float sx = std::cos(a) * 0.105f * (foot ? 1 : -1), sz = -std::sin(a) * 0.105f * (foot ? 1 : -1);
                    trailStamp(player.x + sx, player.z + sz, a, 0.125f, 0.29f, 245);
                    foot ^= 1; lastStep = player;
                }
            }
            for (const ppl::Inst& in : framePeople) {
                if (in.inside || in.clip != ppl::CLIP_WALK) continue;
                if (std::fabs(in.pos.x - player.x) > 24 || std::fabs(in.pos.z - player.z) > 24 || in.pos.y > 0.2f) continue;
                float ph = timeSec * 1.85f + (in.look % 211) * 0.173f;
                if (ph - std::floor(ph) >= dt * 1.85f) continue;         // один отпечаток на шаг
                int ft = ((int)std::floor(ph)) & 1;
                float sx = std::cos(in.ang) * 0.10f * (ft ? 1 : -1), sz = -std::sin(in.ang) * 0.10f * (ft ? 1 : -1);
                trailStamp(in.pos.x + sx, in.pos.z + sz, in.ang, 0.12f, 0.28f, 225);
            }
            // шаг 5.54: колесо не только оставляет след, но и уминает снег на карте: сугроб, вал от отвала или кучу машина
            // разминает (под колёсами - до плотного слоя, между ними - до высоты днища), а не проезжает насквозь
            int pressed = 0;
            auto wheel = [&](float x, float z, float yaw, float len) {
                trailStamp(x, z, yaw, 0.21f, len, 150);
                if (snow::press(x, z, yaw, 0.17f, len + 0.3f, 0.035f, env::S.snow)) pressed++;
            };
            auto axle = [&](float x1, float z1, float x2, float z2, float yaw, float len, float clear) {
                wheel(x1, z1, yaw, len); wheel(x2, z2, yaw, len);
                if (snow::press((x1 + x2) * 0.5f, (z1 + z2) * 0.5f, yaw, std::hypot(x2 - x1, z2 - z1) * 0.5f + 0.25f, len + 0.5f, clear, env::S.snow)) pressed++;
            };
            if (trafficOn) {
                static std::vector<traffic::Mark> marks;
                marks.clear();
                traffic::wheelMarks({player.x, 0, player.z}, dt, marks);
                for (size_t i = 0; i + 1 < marks.size(); i += 2) axle(marks[i].x, marks[i].z, marks[i + 1].x, marks[i + 1].z, marks[i].yaw, marks[i].len, 0.16f);
            }
            if (ber::zone(player.x, player.z)) {          // шаг 5.34: колёса берлинских и пекинских машин тоже мнут снег
                static std::vector<ber::WheelMark> wm; wm.clear(); ber::wheelMarks({player.x, 0, player.z}, dt, wm);
                for (const ber::WheelMark& m : wm) wheel(m.x, m.z, m.yaw, m.len);
            } else if (bj::zone(player.x, player.z)) {
                static std::vector<bj::WheelMark> wm; wm.clear(); bj::wheelMarks({player.x, 0, player.z}, dt, wm);
                for (const bj::WheelMark& m : wm) wheel(m.x, m.z, m.yaw, m.len);
            }
            {   // фургон доставки: две оси, колея шире легковой
                static V2 tLast = {1e9f, 1e9f};
                V2 tp, th;
                if (shop.truckMoving(tp, th)) {
                    const float mv = std::hypot(tp.x - tLast.x, tp.z - tLast.z);
                    if (mv > 0.02f && mv < 6.0f && std::fabs(tp.x - player.x) < 90.0f && std::fabs(tp.z - player.z) < 90.0f) {
                        const float yw = std::atan2(th.x, th.z), len = std::max(0.35f, mv * 1.3f);
                        for (float ax : {1.55f, -1.45f})
                            axle(tp.x + th.x * ax + th.z * 0.86f, tp.z + th.z * ax - th.x * 0.86f, tp.x + th.x * ax - th.z * 0.86f, tp.z + th.z * ax + th.x * 0.86f, yw, len, 0.22f);
                    }
                    tLast = tp;
                } else tLast = {1e9f, 1e9f};
            }
            {   // своя машина игрока
                static V2 cLast = {1e9f, 1e9f}; static float cYaw = 0;
                float cx0, cz0;
                if (own::driving() && own::carPos(cx0, cz0)) {
                    const float mx = cx0 - cLast.x, mz = cz0 - cLast.z, mv = std::hypot(mx, mz);
                    if (mv > 0.02f && mv < 6.0f) {
                        if (mv > 0.05f) cYaw = std::atan2(mx, mz);
                        const float hx = std::sin(cYaw), hz = std::cos(cYaw), len = std::max(0.35f, mv * 1.3f);
                        for (float ax : {1.25f, -1.25f})
                            axle(cx0 + hx * ax + hz * 0.76f, cz0 + hz * ax - hx * 0.76f, cx0 + hx * ax - hz * 0.76f, cz0 + hz * ax + hx * 0.76f, cYaw, len, 0.16f);
                    }
                    cLast = {cx0, cz0};
                } else cLast = {1e9f, 1e9f};
            }
            gSnowPressed += pressed;
        }
        if (argTrailTest && frame == 1) {
            float fx = std::sin(yaw), fz = -std::cos(yaw), a = std::atan2(fx, fz);
            {   // шаг 5.54: проверка - полоса под «машиной» перед игроком уминается на карте снега
                float worst0 = 0, worst1 = 0;
                for (int i = 0; i < 12; i++) worst0 = std::max(worst0, snow::depthAt(player.x + fx * (3.0f + i * 0.5f) + fz * 2.2f, player.z + fz * (3.0f + i * 0.5f) - fx * 2.2f, env::S.snow));
                for (int i = 0; i < 12; i++) for (float s : {-0.76f, 0.76f}) snow::press(player.x + fx * (3.0f + i * 0.5f) + fz * (2.2f + s), player.z + fz * (3.0f + i * 0.5f) - fx * (2.2f + s), a, 0.17f, 0.8f, 0.035f, env::S.snow);
                for (int i = 0; i < 12; i++) snow::press(player.x + fx * (3.0f + i * 0.5f) + fz * 2.2f, player.z + fz * (3.0f + i * 0.5f) - fx * 2.2f, a, 1.0f, 0.8f, 0.16f, env::S.snow);
                for (int i = 0; i < 12; i++) worst1 = std::max(worst1, snow::depthAt(player.x + fx * (3.0f + i * 0.5f) + fz * 2.2f, player.z + fz * (3.0f + i * 0.5f) - fx * 2.2f, env::S.snow));
                printf("PRESSTEST depth before=%.3f after=%.3f %s\n", worst0, worst1, (worst0 < 0.17f || worst1 <= 0.17f) ? "PASS" : "FAIL");
            }
            for (int i = 0; i < 16; i++) {
                float sgn = (i & 1) ? 1.0f : -1.0f, d = 1.2f + i * 0.62f;
                trailStamp(player.x + fx * d + std::cos(a) * 0.105f * sgn, player.z + fz * d - std::sin(a) * 0.105f * sgn, a, 0.125f, 0.29f, 245);
            }
            for (int i = 0; i < 60; i++)
                for (int sgn = -1; sgn <= 1; sgn += 2)
                    trailStamp(player.x + fx * (5.0f + 0.72f * sgn) - fz * (-6.0f + i * 0.2f), player.z + fz * (5.0f + 0.72f * sgn) + fx * (-6.0f + i * 0.2f), a + 1.5708f, 0.21f, 0.4f, 150);
        }
        trailUpdate(mode == MODE_WALK ? player : vp.camPos, dt);
        snow::select(vp.camPos.x, vp.camPos.z);       // шаг 5.34: показываем карту снега того квартала, где камера
        snow::flush();
        gShadowDyn = &ex.dyn;
        perf::viewFarNow = (vp.fog && mode == MODE_WALK && !shop.editor && !gInSwiss && !cq::zone(player.x, player.z)) ? perf::T.viewFar : 1e9f;      // в горах даль не обрезается: иначе не видно вершин
        perfBegin();
        if (gShadows && ex.world) renderShadowMap(vp);
        perfMark("shadow");
        // шаг 5.13: отражение на мокрой земле - мир ещё раз, зеркально относительно земли, в половинном размере
        {   // шаг 5.16: снимок дома или помещения для объявления в телефоне (по одному за кадр, потом хранится)
            Vector3 pe, pa; int pk = -1;
            if (jobs::wantPhoto(pe, pa, pk) && ex.world && !inEditor) {
                RenderTexture2D prt = LoadRenderTexture(384, 240);
                if (prt.id) {
                    SetTextureFilter(prt.texture, TEXTURE_FILTER_BILINEAR);
                    ViewParams pv = vp;
                    pv.camPos = pe; pv.view = MatrixLookAt(pe, pa, {0, 1, 0});
                    pv.proj = MatrixPerspective(54 * DEG2RAD, 384.0 / 240.0, 0.3, 3000.0);
                    pv.fog = true;
                    SceneExtra px = ex;                    // свои списки: вывески и стены помещений рядом с местом снимка
                    px.dyn.clear(); px.dyn.push_back(&shop.signs); shop.collectDyn(px.dyn, pe);
                    bool wasIn = gIndoor; gIndoor = false; gReflK = 0;
                    BeginTextureMode(prt);
                    ClearBackground({(unsigned char)(std::min(1.0f, gSky.horizon.x) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.y) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.z) * 255), 255});
                    renderScene(pv, timeSec, px);
                    rlDrawRenderBatchActive();
                    EndTextureMode();
                    gIndoor = wasIn;
                    jobs::setPhoto(pk, prt);
                }
            }
        }
        gReflK = 0;
        if (gReflOn && ex.world && vp.fog && !gIndoor && !hall::inside() && gFx.wet > 0.14f && gFx.snow < 0.55f && vp.camPos.y > 0.3f && vp.camPos.y < 120.0f) {
            int rw = std::max(64, GetRenderWidth() / 2), rh = std::max(64, GetRenderHeight() / 2);
            if (gReflRT.id && (gReflRT.texture.width != rw || gReflRT.texture.height != rh)) { UnloadRenderTexture(gReflRT); gReflRT = RenderTexture2D{}; }
            if (!gReflRT.id) { gReflRT = LoadRenderTexture(rw, rh); SetTextureFilter(gReflRT.texture, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gReflRT.texture, TEXTURE_WRAP_CLAMP); }
            if (gReflRT.id) {
                ViewParams rv = vp;
                rv.view = MatrixMultiply(MatrixScale(1, -1, 1), vp.view);
                rv.camPos = {vp.camPos.x, -vp.camPos.y, vp.camPos.z};
                SceneExtra rx = ex;
                rx.refl = true; rx.ceiling = true;
                BeginTextureMode(gReflRT);
                ClearBackground({(unsigned char)(std::min(1.0f, gSky.horizon.x) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.y) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.z) * 255), 255});
                rlSetCullFace(RL_CULL_FACE_FRONT);          // зеркало меняет обход треугольников
                renderScene(rv, timeSec, rx);
                rlDrawRenderBatchActive();
                rlSetCullFace(RL_CULL_FACE_BACK);
                EndTextureMode();
                gReflK = std::clamp((gFx.wet - 0.14f) * 2.2f, 0.0f, 0.85f) * (1.0f - std::clamp((gFx.snow - 0.35f) * 5.0f, 0.0f, 1.0f));
            }
        }
        perfMark("refl+misc");
        const Color sceneBg = !ex.world ? (hall::inside() && !shop.editor ? Color{16, 16, 18, 255} : Color{27, 44, 68, 255})      // "синька" - фон чертежа
            : Color{(unsigned char)(std::min(1.0f, gSky.horizon.x) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.y) * 255), (unsigned char)(std::min(1.0f, gSky.horizon.z) * 255), 255};
        // шаг 5.20: уменьшенный буфер для 3D (телефон, слабый ПК)
        const float sceneScale = gScaleArg > 0 ? gScaleArg : SCALE_STEPS[std::clamp(gScaleStep, 0, 4)];
        // шаг 5.33: в автобусе и за рулём под дождём - капли на стекле (кадр идёт через текстуру)
        // шаг 5.36: капли только на стёклах: салон машины рисуется поверх кадра уже после капель; открытому транспорту капли не нужны
        const bool glassRide = rideBus >= 0 || (gCabOn && gCabSt.kind != cabin::OPEN);
        float dropK = gRainGlass == 1 ? std::max(gFx.rain, 0.6f) : (gRainGlass < 0 && glassRide && mode == MODE_WALK && !shop.inside && !hall::inside()) ? gFx.rain : 0.0f;
        const bool drops = dropK > 0.04f && !shop.editor && gDropShader.id;
        // шаг 5.42: объёмный свет - на улице, когда есть тени и прямой свет солнца или луны
        float volK = 0.0f;
        if (gVolShader.id && gSceneDepthTex && !drops && ex.world && vp.fog && vp.shadows && gShadows && !shop.editor && mode != MODE_MAP && (gVolArg >= 0 ? gVolArg > 0 : gVolOn)) {
            const float mx = std::max(gSky.sunCol.x, std::max(gSky.sunCol.y, gSky.sunCol.z));
            volK = std::clamp(mx / 2.2f, 0.0f, 1.0f);
            if (gSky.night > 0.8f) volK *= 2.2f;              // лунный свет слабый, но в тумане лучи от него заметны
            if (volK < 0.03f) volK = 0.0f;
        }
        // шаг 5.44: улучшенная графика работает по буферу кадра с глубиной (и на улице, и в помещениях)
        const int fxBits = (gPostShader.id && gAoShader.id && gSceneDepthTex && !shop.editor && mode != MODE_MAP) ? (gFxBits() & ~8) : 0;
        bool toRT = (sceneScale < 0.97f || drops || volK > 0.0f || fxBits) && !shop.editor;
        if (toRT) {
            int rw = std::max(160, (int)(GetRenderWidth() * sceneScale)), rh = std::max(90, (int)(GetRenderHeight() * sceneScale));
            if (gSceneRT.id && (gSceneRT.texture.width != rw || gSceneRT.texture.height != rh)) { UnloadRenderTexture(gSceneRT); gSceneRT = RenderTexture2D{}; }
            if (!gSceneRT.id) { gSceneRT = loadSceneRT(rw, rh); SetTextureFilter(gSceneRT.texture, TEXTURE_FILTER_BILINEAR); SetTextureWrap(gSceneRT.texture, TEXTURE_WRAP_CLAMP); }
            if (!gSceneRT.id) toRT = false;
        }
        if (toRT) {
            gViewW = gSceneRT.texture.width; gViewH = gSceneRT.texture.height;
            BeginTextureMode(gSceneRT);
            ClearBackground(sceneBg);
            renderScene(vp, timeSec, ex);
            rlDrawRenderBatchActive();
            EndTextureMode();
            gViewW = gViewH = 0;
        }
        // шаг 5.44: улучшенная графика - цепочка проходов по готовому кадру и его буферу глубины
        Texture2D sceneTex = gSceneRT.texture;
        if (toRT && fxBits && gSceneRT.depth.id) {
            const int rw = gSceneRT.texture.width, rh = gSceneRT.texture.height;
            auto need = [](RenderTexture2D& rt, int w, int h, int filter) {
                if (rt.id && (rt.texture.width != w || rt.texture.height != h)) { UnloadRenderTexture(rt); rt = RenderTexture2D{}; }
                if (!rt.id) { rt = LoadRenderTexture(w, h); SetTextureFilter(rt.texture, filter); SetTextureWrap(rt.texture, TEXTURE_WRAP_CLAMP); }
                return rt.id != 0;
            };
            const bool indoor = shop.inside || hall::inside() || !ex.world;
            const bool wantAo = (fxBits & 1) != 0, wantGlow = (fxBits & 2) != 0;
            bool ok = need(gPostRT, rw, rh, TEXTURE_FILTER_BILINEAR);
            if (ok && wantAo) ok = need(gAoRT, std::max(8, rw / 2), std::max(8, rh / 2), TEXTURE_FILTER_BILINEAR) && need(gAoRT2, std::max(8, rw / 2), std::max(8, rh / 2), TEXTURE_FILTER_POINT);
            if (ok && wantGlow) ok = need(gGlowRT, std::max(8, rw / 4), std::max(8, rh / 4), TEXTURE_FILTER_BILINEAR);
            if (ok) {
                if (gSceneMips) { SetTextureFilter(gSceneRT.texture, TEXTURE_FILTER_BILINEAR); gSceneMips = false; }
                const float prj[4] = {vp.proj.m10, vp.proj.m14, 1.0f / vp.proj.m0, 1.0f / vp.proj.m5};
                const float texel[2] = {1.0f / rw, 1.0f / rh};
                auto full = [](Texture2D src, RenderTexture2D& dst) {
                    DrawTexturePro(src, {0, 0, (float)src.width, -(float)src.height}, {0, 0, (float)dst.texture.width, (float)dst.texture.height}, {0, 0}, 0, WHITE);
                };
                auto u = [](Shader s, const char* n) { return GetShaderLocation(s, n); };
                rlDrawRenderBatchActive();
                rlDisableColorBlend();                      // в слоях альфа - это данные, а не прозрачность
                if (wantAo) {
                    static int l[5] = {-2};
                    if (l[0] == -2) { l[0] = u(gAoShader, "depthTex"); l[1] = u(gAoShader, "prj"); l[2] = u(gAoShader, "aoP"); l[3] = u(gAoShader, "texel"); }
                    const float aoP[4] = {indoor ? 0.80f : 0.85f, (fxBits & 1) ? 1.25f : 0.0f, indoor ? 3.6f : 2.4f, perf::T.shaderQ >= 2 ? 12.0f : 8.0f};
                    BeginTextureMode(gAoRT);
                    BeginShaderMode(gAoShader);
                    SetShaderValueTexture(gAoShader, l[0], gSceneRT.depth);
                    SetShaderValue(gAoShader, l[1], prj, SHADER_UNIFORM_VEC4); SetShaderValue(gAoShader, l[2], aoP, SHADER_UNIFORM_VEC4);
                    SetShaderValue(gAoShader, l[3], texel, SHADER_UNIFORM_VEC2);
                    full(gSceneRT.texture, gAoRT);
                    EndShaderMode();
                    EndTextureMode();
                    static int b[4] = {-2};
                    if (b[0] == -2) { b[0] = u(gAoBlurShader, "depthTex"); b[1] = u(gAoBlurShader, "prj"); b[2] = u(gAoBlurShader, "texel"); }
                    const float t2[2] = {1.0f / gAoRT.texture.width, 1.0f / gAoRT.texture.height};
                    BeginTextureMode(gAoRT2);
                    BeginShaderMode(gAoBlurShader);
                    SetShaderValueTexture(gAoBlurShader, b[0], gSceneRT.depth);
                    SetShaderValue(gAoBlurShader, b[1], prj, SHADER_UNIFORM_VEC4); SetShaderValue(gAoBlurShader, b[2], t2, SHADER_UNIFORM_VEC2);
                    full(gAoRT.texture, gAoRT2);
                    EndShaderMode();
                    EndTextureMode();
                }
                const float nightK = ex.world ? std::clamp(gSky.night, 0.0f, 1.0f) * (indoor ? 0.6f : 1.0f) : 0.0f;      // шаг 5.56: из окна ночная улица тоже светится
                if (wantGlow) {
                    static int g[3] = {-2};
                    if (g[0] == -2) { g[0] = u(gBrightShader, "texel"); g[1] = u(gBrightShader, "thr"); }
                    const float thr = indoor ? 0.90f - 0.22f * nightK : 0.76f - 0.30f * nightK;
                    BeginTextureMode(gGlowRT);
                    BeginShaderMode(gBrightShader);
                    SetShaderValue(gBrightShader, g[0], texel, SHADER_UNIFORM_VEC2); SetShaderValue(gBrightShader, g[1], &thr, SHADER_UNIFORM_FLOAT);
                    full(gSceneRT.texture, gGlowRT);
                    EndShaderMode();
                    EndTextureMode();
                    GenTextureMipmaps(&gGlowRT.texture);
                    SetTextureFilter(gGlowRT.texture, TEXTURE_FILTER_TRILINEAR);
                }
                {
                    static int q[9] = {-2};
                    if (q[0] == -2) {
                        q[0] = u(gPostShader, "depthTex"); q[1] = u(gPostShader, "aoTex"); q[2] = u(gPostShader, "glowTex"); q[3] = u(gPostShader, "prj");
                        q[4] = u(gPostShader, "fxP"); q[5] = u(gPostShader, "fxQ"); q[6] = u(gPostShader, "sunV"); q[7] = u(gPostShader, "texel"); q[8] = u(gPostShader, "dbg");
                    }
                    // контактные тени - только там, где есть настоящая тень от солнца или луны
                    float contact = 0.0f;
                    if ((fxBits & 16) && ex.world && !indoor && vp.shadows && gShadows) {
                        const float mx = std::max(gSky.sunCol.x, std::max(gSky.sunCol.y, gSky.sunCol.z));
                        contact = 0.50f * std::clamp(mx / 1.6f, 0.0f, 1.0f);
                    }
                    const Vector3 L = gSky.lightDir;
                    const Vector3 sv = {vp.view.m0 * L.x + vp.view.m4 * L.y + vp.view.m8 * L.z, vp.view.m1 * L.x + vp.view.m5 * L.y + vp.view.m9 * L.z, vp.view.m2 * L.x + vp.view.m6 * L.y + vp.view.m10 * L.z};
                    const float fogK = ex.world ? std::clamp(gSky.fogDensity * 120.0f, 0.0f, 1.0f) : 0.0f;      // шаг 5.56: дымка по глубине - и за окном (в комнате расстояния малы, её там не видно)
                    const float fxP[4] = {wantAo ? (indoor ? 0.80f : 0.74f) : 0.0f, wantGlow ? (indoor ? 0.22f + 0.30f * nightK : 0.38f + 0.40f * nightK) : 0.0f, (fxBits & 4) ? 0.55f : 0.0f, (fxBits & 4) ? 0.13f : 0.0f};
                    const float fxQ[4] = {contact, (fxBits & 4) ? 1.0f : 0.0f, 0.55f, fogK};
                    BeginTextureMode(gPostRT);
                    BeginShaderMode(gPostShader);
                    SetShaderValueTexture(gPostShader, q[0], gSceneRT.depth);
                    if (wantAo) SetShaderValueTexture(gPostShader, q[1], gAoRT2.texture);
                    if (wantGlow) SetShaderValueTexture(gPostShader, q[2], gGlowRT.texture);
                    SetShaderValue(gPostShader, q[3], prj, SHADER_UNIFORM_VEC4); SetShaderValue(gPostShader, q[4], fxP, SHADER_UNIFORM_VEC4);
                    SetShaderValue(gPostShader, q[5], fxQ, SHADER_UNIFORM_VEC4); set3(gPostShader, q[6], sv);
                    SetShaderValue(gPostShader, q[7], texel, SHADER_UNIFORM_VEC2);
                    const float dbg[2] = {indoor ? 0.0f : 0.40f, (float)((gFxBits() >> 5) & 3)};
                    SetShaderValue(gPostShader, q[8], dbg, SHADER_UNIFORM_VEC2);
                    {   // шаг 5.64: плёнка
                        static int locFilm = -2; if (locFilm == -2) locFilm = u(gPostShader, "film");
                        const bool filmOn = gFilmArg >= 0 ? gFilmArg > 0 : gFilmSet;
                        float fl[4] = {0, 0, 0, 0};
                        if (filmOn) {
                            // вечер и утро (солнце низко) - теплее; пасмурно, туман и ночь - холоднее; в помещении тон слабее
                            const float sunH = gSky.lightDir.y, day = 1.0f - std::clamp(gSky.night, 0.0f, 1.0f);
                            const float golden = day * std::clamp(1.0f - sunH / 0.42f, 0.0f, 1.0f) * (1.0f - gFx.cover);
                            const float cold = std::max(gFx.cover * 0.55f * day, 0.45f * (1.0f - day));
                            fl[0] = 0.030f + 0.018f * (1.0f - day);
                            fl[1] = ex.world ? std::clamp(golden * 0.75f - cold, -1.0f, 1.0f) * (indoor ? 0.4f : 1.0f) : 0.0f;
                            fl[2] = (float)((long long)(timeSec * 24.0) % 977);
                            fl[3] = 1.0f;
                        }
                        SetShaderValue(gPostShader, locFilm, fl, SHADER_UNIFORM_VEC4);
                    }
                    full(gSceneRT.texture, gPostRT);
                    EndShaderMode();
                    EndTextureMode();
                }
                rlEnableColorBlend();
                sceneTex = gPostRT.texture;
                perfMark("fx");
            }
        }
        BeginDrawing();
        shop.uiBegin();
        if (toRT) {
            if (drops) {
                float rs[2] = {(float)GetRenderWidth(), (float)GetRenderHeight()}, tm = (float)std::fmod(timeSec, 3600.0);
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "res"), rs, SHADER_UNIFORM_VEC2);
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "time"), &tm, SHADER_UNIFORM_FLOAT);
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "rainK"), &dropK, SHADER_UNIFORM_FLOAT);
                float fogK = (gRainGlass == 1 || rideBus >= 0) ? 1.0f : 0.45f;       // водителю стекло чистят дворники
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "fogK"), &fogK, SHADER_UNIFORM_FLOAT);
                GenTextureMipmaps(&sceneTex);                                       // запотевшее стекло - это мелкие копии кадра
                SetTextureFilter(sceneTex, TEXTURE_FILTER_TRILINEAR);
                if (sceneTex.id == gSceneRT.texture.id) gSceneMips = true; else gPostMips = true;
                float maskOn = 0.0f, glassOn = 0.0f, dropScale = 0.8f;
                float a4[4] = {0, 0, 0, 1}, b4[4] = {0, 1, 1, 9};
                BeginShaderMode(gDropShader);
                if (rideBus >= 0) {
                    traffic::BusState bs = traffic::busState(rideBus);
                    if (bs.ok) {
                        glassOn = 1.0f;
                        a4[0] = bs.x; a4[1] = 0.0f; a4[2] = bs.z; a4[3] = 1.74f; b4[0] = bs.f.x; b4[1] = bs.f.z; b4[2] = 5.75f; b4[3] = 3.4f;
                        if (gSceneDepthTex && gSceneRT.depth.id) { maskOn = 1.0f; SetShaderValueTexture(gDropShader, GetShaderLocation(gDropShader, "depthTex"), gSceneRT.depth); }
                    }
                } else if (gCabOn && gCabSt.kind != cabin::OPEN) {      // шаг 5.37: за рулём - стенки ящика вокруг водителя: лобовое в 0,9 м, боковые по ширине машины
                    const Vector3 el = cabin::eyeLocal(gCabSt);
                    const float fx = std::sin(gCabSt.ang), fz = std::cos(gCabSt.ang), front = el.z + 0.9f, back = el.z - std::max(0.8f, gCabSt.rear), mid = (front + back) * 0.5f;
                    glassOn = 1.0f;
                    a4[0] = gCabSt.x + fx * mid; a4[1] = gCabSt.y; a4[2] = gCabSt.z + fz * mid; a4[3] = std::max(0.5f, gCabSt.hw);
                    b4[0] = fx; b4[1] = fz; b4[2] = (front - back) * 0.5f; b4[3] = 50.0f;
                }
                if (glassOn > 0.5f) {
                    float cp[3] = {vp.camPos.x, vp.camPos.y, vp.camPos.z};
                    SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "camPos"), cp, SHADER_UNIFORM_VEC3);
                    SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "boxA"), a4, SHADER_UNIFORM_VEC4);
                    SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "boxB"), b4, SHADER_UNIFORM_VEC4);
                    SetShaderValueMatrix(gDropShader, GetShaderLocation(gDropShader, "invVP"), MatrixInvert(MatrixMultiply(vp.view, vp.proj)));
                }
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "maskOn"), &maskOn, SHADER_UNIFORM_FLOAT);
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "glassOn"), &glassOn, SHADER_UNIFORM_FLOAT);
                SetShaderValue(gDropShader, GetShaderLocation(gDropShader, "dropScale"), &dropScale, SHADER_UNIFORM_FLOAT);
            }
            const bool vol = volK > 0.0f && !drops && gSceneDepthTex && gSceneRT.depth.id;
            if (vol) {
                static int lD = -2, lS, lI, lL, lC, lSd, lSc, lP;
                if (lD == -2) {
                    lD = GetShaderLocation(gVolShader, "depthTex"); lS = GetShaderLocation(gVolShader, "shadowTex"); lI = GetShaderLocation(gVolShader, "invVP");
                    lL = GetShaderLocation(gVolShader, "lightVP"); lC = GetShaderLocation(gVolShader, "camPos"); lSd = GetShaderLocation(gVolShader, "sunDir");
                    lSc = GetShaderLocation(gVolShader, "shaftCol"); lP = GetShaderLocation(gVolShader, "volP");
                }
                const float mx = std::max(0.001f, std::max(gSky.sunCol.x, std::max(gSky.sunCol.y, gSky.sunCol.z)));
                const float lowSun = 1.0f - std::clamp((gSky.elev - 6.0f) / 30.0f, 0.0f, 1.0f);
                Vector3 sc = Vector3Scale(gSky.sunCol, 1.0f / mx);
                if (gSky.night > 0.8f) sc = Vector3Scale(sc, 0.5f);
                // воздух: в ясный день лучи едва заметны, в дымку, туман, после дождя и на заре - сильные
                const float dens = 0.0016f + gSky.fogDensity * 1.15f + gFx.wet * 0.0008f;
                float pv[4] = {dens, std::min(vp.shadowExtent * 1.6f, 260.0f), perf::T.shaderQ >= 2 ? 24.0f : 14.0f, volK * (1.5f + 1.3f * lowSun)};
                BeginShaderMode(gVolShader);
                SetShaderValueTexture(gVolShader, lD, gSceneRT.depth);
                Texture2D st = {}; st.id = gShadowRT.depth.id; st.width = st.height = gShadowSize; st.mipmaps = 1; st.format = 19;
                SetShaderValueTexture(gVolShader, lS, st);
                SetShaderValueMatrix(gVolShader, lI, MatrixInvert(MatrixMultiply(vp.view, vp.proj)));
                SetShaderValueMatrix(gVolShader, lL, gLightVP);
                set3(gVolShader, lC, vp.camPos); set3(gVolShader, lSd, gSky.lightDir); set3(gVolShader, lSc, sc);
                SetShaderValue(gVolShader, lP, pv, SHADER_UNIFORM_VEC4);
            }
            if (gCabOn) ClearBackground(BLACK);          // глубина экрана чистая: салон рисуется поверх кадра
            DrawTexturePro(sceneTex, {0, 0, (float)sceneTex.width, -(float)sceneTex.height}, {0, 0, (float)SW, (float)SH}, {0, 0}, 0, WHITE);
            if (drops || vol) EndShaderMode();
            if (!drops) {
                if (gSceneMips) { SetTextureFilter(gSceneRT.texture, TEXTURE_FILTER_BILINEAR); gSceneMips = false; }
                if (gPostMips && gPostRT.id) { SetTextureFilter(gPostRT.texture, TEXTURE_FILTER_BILINEAR); gPostMips = false; }
            }
        } else {
            ClearBackground(sceneBg);
            renderScene(vp, timeSec, ex);
        }
        if (gCabOn && !shop.editor) {
            gCabSt.wiper = gCabSt.kind == cabin::CAR ? std::clamp(gFx.rain * 2.5f, 0.0f, 1.0f) : 0.0f;
            cabin::draw(gCabSt, vp.view, vp.proj, 1.0f - std::clamp(gSky.night, 0.0f, 1.0f), timeSec);
        }
        if (jobs::camWant()) { rlDrawRenderBatchActive(); jobs::camTake(LoadImageFromScreen()); }      // шаг 5.58: снимок камерой телефона - кадр без интерфейса
        if (!shop.editor && shop.cur >= 0) shop.simOverlay(MatrixMultiply(vp.view, vp.proj), vp.camPos, SW, SH);
        if (!shop.editor && !shop.pc && mode != MODE_MAP && !shop.inside && !hall::inside()) jobs::drawWorld(MatrixMultiply(vp.view, vp.proj), vp.camPos, SW, SH);

        if (shop.editor) {
            shop.editorDraw(SW, SH);
            shop.drawToast(SW, SH, dt);
            text(TextFormat("%d FPS", GetFPS()), SW - 70.0f, SH - 22.0f, 13, {200, 210, 220, 160});
            EndDrawing();
            frame++;
            if (shotPath && frame >= shotFrames) {
                printf("PERF ms=%.1f tris=%ld trees full=%d mid=%d flat=%d people=%d\n", GetFrameTime() * 1000.0f, mdl::trianglesLastFrame(), mdl::statFull, mdl::statMid, mdl::statImp, gPeople ? (int)gPeople->size() : 0);
                perfMark("ui"); perfPrint();
                Image im = LoadImageFromScreen();
                ExportImage(im, shotPath);
                UnloadImage(im);
                break;
            }
            continue;
        }
        Matrix viewProj = MatrixMultiply(vp.view, vp.proj);
        auto toScreen = [&](float wx, float wy, float wz, Vector2& out) {
            Vector3 p = {wx, wy, wz};
            Quaternion q = QuaternionTransform({p.x, p.y, p.z, 1.0f}, viewProj);
            if (q.w < 0.2f) return false;
            out = {(q.x / q.w * 0.5f + 0.5f) * SW, (0.5f - q.y / q.w * 0.5f) * SH};
            return true;
        };
        const Color stateCol[3] = {{255, 206, 84, 255}, {110, 186, 255, 255}, {104, 214, 126, 255}};

        // ---------- таблички над помещениями, которые можно снять
        if (mode != MODE_MAP && !shop.inside && !hall::inside() && !inBank && !inAir) {
            for (size_t i = 0; i < city.premises.size(); i++) {
                const Premise& p = city.premises[i];
                float d = std::hypot(p.door.x - vp.camPos.x, p.door.z - vp.camPos.z);
                float lim = mode == MODE_WALK ? 85.0f : 230.0f;
                if (d > lim || (int)i == shop.nearIdx) continue;
                Vector2 sp;
                if (!toScreen(p.door.x + p.n.x * 0.4f, std::min(p.ceil + 1.25f, 4.4f), p.door.z + p.n.z * 0.4f, sp)) continue;
                if (sp.x < -80 || sp.x > SW + 80 || sp.y < 0 || sp.y > SH) continue;
                int st = shop.lots[i].state;
                float a = std::clamp((lim - d) / (lim * 0.3f), 0.0f, 1.0f);
                const bool pl = shop.lots[i].peer != 0;        // шаг 5.57: магазин другого игрока сети
                const char* l1 = st || pl ? shop.lots[i].name.c_str() : p.title.c_str();
                const char* l2 = pl ? TextFormat("магазин игрока %s", shop.lots[i].peerName.c_str()) : st == 2 ? "в собственности" : st == 1 ? "арендовано" : TextFormat("%.0f м² · %s ₽/мес", p.area, fmtMoney(p.rent));
                float fs = d < 30 ? 16.0f : 14.0f;
                Vector2 m1 = MeasureTextEx(gFontBold, l1, fs, 0), m2 = MeasureTextEx(gFont, l2, fs - 2, 0);
                float w = std::max(m1.x, m2.x) + 30, h = fs * 2 + 10;
                DrawRectangleRounded({sp.x - w / 2, sp.y - h, w, h}, 0.35f, 6, Fade({12, 16, 24, 255}, 0.74f * a));
                DrawRectangleRounded({sp.x - w / 2, sp.y - h, 6, h}, 0.9f, 4, Fade(stateCol[st], a));
                text(l1, sp.x - w / 2 + 14, sp.y - h + 3, fs, Fade(WHITE, a), true, false);
                text(l2, sp.x - w / 2 + 14, sp.y - h + 5 + fs, fs - 2, Fade(stateCol[st], a), false, false);
                DrawTriangle({sp.x - 6, sp.y}, {sp.x, sp.y + 8}, {sp.x + 6, sp.y}, Fade({12, 16, 24, 255}, 0.74f * a));
            }
        }

        // ---------- шаг 5.54: таблички у домов, которые продаются (и у своих)
        if (mode != MODE_MAP && !shop.inside && !hall::inside() && !inBank && !inAir) {
            for (int i = 0; i < homes::count(); i++) {
                const homes::Home& h = homes::get(i);
                float d = std::hypot(h.x - vp.camPos.x, h.z - vp.camPos.z);
                float lim = mode == MODE_WALK ? 95.0f : 260.0f;
                if (d > lim) continue;
                Vector2 sp;
                if (!toScreen(h.x - h.nx * 1.2f, h.y + 3.3f, h.z - h.nz * 1.2f, sp)) continue;
                if (sp.x < -80 || sp.x > SW + 80 || sp.y < 0 || sp.y > SH) continue;
                const bool mine = homes::owned(i);
                float a = std::clamp((lim - d) / (lim * 0.3f), 0.0f, 1.0f);
                const char* l1 = mine ? "Ваш дом" : "Дом продаётся";
                const char* l2 = mine ? h.title.c_str() : TextFormat("%s ₽", fmtMoney(h.price));
                float fs = d < 30 ? 16.0f : 14.0f;
                Vector2 m1 = MeasureTextEx(gFontBold, l1, fs, 0), m2 = MeasureTextEx(gFont, l2, fs - 2, 0);
                float w = std::max(m1.x, m2.x) + 30, hh = fs * 2 + 10;
                const Color cc = mine ? Color{104, 214, 126, 255} : Color{255, 150, 90, 255};
                DrawRectangleRounded({sp.x - w / 2, sp.y - hh, w, hh}, 0.35f, 6, Fade({12, 16, 24, 255}, 0.74f * a));
                DrawRectangleRounded({sp.x - w / 2, sp.y - hh, 6, hh}, 0.9f, 4, Fade(cc, a));
                text(l1, sp.x - w / 2 + 14, sp.y - hh + 3, fs, Fade(WHITE, a), true, false);
                text(l2, sp.x - w / 2 + 14, sp.y - hh + 5 + fs, fs - 2, Fade(cc, a), false, false);
                DrawTriangle({sp.x - 6, sp.y}, {sp.x, sp.y + 8}, {sp.x + 6, sp.y}, Fade({12, 16, 24, 255}, 0.74f * a));
            }
        }

        // ---------- подписи на плане
        if (mode == MODE_MAP) {
            float mpp = mapSize / SH;
            auto sx = [&](float wx) { return SW / 2.0f + (wx - mapX) / mpp; };
            auto sy = [&](float wz) { return SH / 2.0f + (wz - mapZ) / mpp; };
            const bool mapBj = bj::zone(mapX, mapZ);
            const bool mapSw = sw::zone(mapX, mapZ);
            if (mapSw) { const V2 st = sw::station(); const float x = sx(st.x), y = sy(st.z); DrawCircle((int)x, (int)y, 10, {250, 250, 250, 255}); DrawCircle((int)x, (int)y, 8, {20, 70, 160, 255}); textCentered("✈", x, y, 14, WHITE, true);
                textOutlined("Швейцария · горная деревня", SW * 0.5f, 54.0f, 18, {255, 244, 200, 255}, {0, 0, 0, 210}, true); }
            if (cq::zone(mapX, mapZ) && cq::hasFlight()) {      // шаг 5.72: Чунцин - остановки автобуса в аэропорт
                for (V2 e : cq::exits()) { const float x = sx(e.x), y = sy(e.z); DrawCircle((int)x, (int)y, 10, {250, 250, 250, 255}); DrawCircle((int)x, (int)y, 8, {20, 70, 160, 255}); textCentered("✈", x, y, 14, WHITE, true); }
                textOutlined("Чунцин · Цзефанбэй   ✈ — автобус в аэропорт", SW * 0.5f, 54.0f, 18, {255, 244, 200, 255}, {0, 0, 0, 210}, true);
            }
            const bool mapIsl = isl::zone(mapX, mapZ) || mapBj || mapSw, mapBer = ber::zone(mapX, mapZ) && !mapBj;
            if (mapBj) {     // шаг 5.32: Пекин - граница, названия, выезды в аэропорт
                const bj::Layout& JL = bj::layout();
                float ax = sx(bj::JX + JL.px0), bx = sx(bj::JX + JL.px1), ay = sy(bj::JZ + JL.pz0), by = sy(bj::JZ + JL.pz1);
                DrawRectangleLinesEx({ax, ay, bx - ax, by - ay}, 2, {255, 210, 120, 170});
                std::vector<Rectangle> placed;
                for (int pass = 0; pass < 3; pass++)
                    for (const bj::Label& lb : JL.labels) {
                        int want = pass == 0 ? lb.cls == 1 : pass == 1 ? (lb.cls == 0 || lb.cls == 2) : lb.cls == 3;
                        if (!want || (lb.cls == 3 && mapSize > 500) || (lb.cls == 2 && mapSize > 1200)) continue;
                        float x = sx(bj::JX + lb.x), y = sy(bj::JZ + lb.z);
                        if (x < -100 || y < -20 || x > SW + 100 || y > SH + 20) continue;
                        const float fs = lb.cls == 1 ? 16.0f : 14.0f;
                        Vector2 m = MeasureTextEx(lb.cls == 1 ? gFontBold : gFont, lb.text.c_str(), fs, 0);
                        Rectangle rc = {x - m.x / 2 - 3, y - m.y / 2 - 1, m.x + 6, m.y + 2};
                        bool hit = false; for (const Rectangle& o : placed) if (CheckCollisionRecs(rc, o)) { hit = true; break; }
                        if (hit) continue;
                        placed.push_back(rc);
                        textOutlined(lb.text.c_str(), x, y, fs, lb.cls == 1 ? Color{255, 244, 200, 255} : WHITE, {0, 0, 0, 210}, lb.cls == 1);
                    }
                for (V2 e : JL.exits) { float x = sx(bj::JX + e.x), y = sy(bj::JZ + e.z); DrawCircle((int)x, (int)y, 10, {250, 250, 250, 255}); DrawCircle((int)x, (int)y, 8, {20, 70, 160, 255}); textCentered("✈", x, y, 14, WHITE, true); }
                textCentered("Пекин · площадь Тяньаньмэнь   ✈ — отсюда уезжают в аэропорт", SW * 0.5f, 26, 18, WHITE, true);
            } else if (mapBer) {    // шаг 5.30: Берлин - граница квартала, названия улиц и зданий
                const ber::Layout& BL = ber::layout();
                float ax = sx(ber::BX + BL.px0), bx = sx(ber::BX + BL.px1), ay = sy(ber::BZ + BL.pz0), by = sy(ber::BZ + BL.pz1);
                const Color dk = {8, 12, 18, 150};
                if (ax > 0) DrawRectangleRec({0, 0, ax, (float)SH}, dk);
                if (bx < SW) DrawRectangleRec({bx, 0, SW - bx, (float)SH}, dk);
                float l = std::max(ax, 0.0f), r = std::min(bx, (float)SW);
                if (ay > 0 && r > l) DrawRectangleRec({l, 0, r - l, ay}, dk);
                if (by < SH && r > l) DrawRectangleRec({l, by, r - l, SH - by}, dk);
                DrawRectangleLinesEx({ax, ay, bx - ax, by - ay}, 2, {255, 210, 120, 170});
                std::vector<Rectangle> placed;
                std::vector<std::pair<std::string, Vector2>> names;
                for (int pass = 0; pass < 3; pass++)
                    for (const ber::Label& lb : BL.labels) {
                        int want = pass == 0 ? (lb.cls == 1 || lb.cls == 2) : pass == 1 ? lb.cls == 0 : lb.cls == 3;
                        if (!want || (lb.cls == 3 && mapSize > 420) || (lb.cls != 0 && lb.text.size() > 44 && mapSize > 420) || (lb.cls == 2 && mapSize > 900)) continue;
                        float x = sx(ber::BX + lb.x), y = sy(ber::BZ + lb.z);
                        if (x < -100 || y < -20 || x > SW + 100 || y > SH + 20) continue;
                        const float fs = lb.cls == 0 ? 15.0f : lb.cls == 3 ? 13.0f : 16.0f;
                        Vector2 m = MeasureTextEx(lb.cls == 0 ? gFont : gFontBold, lb.text.c_str(), fs, 0);
                        Rectangle rc = {x - m.x / 2 - 3, y - m.y / 2 - 1, m.x + 6, m.y + 2};
                        bool hit = false; for (const Rectangle& o : placed) if (CheckCollisionRecs(rc, o)) { hit = true; break; }
                        if (!hit && lb.cls == 0) for (auto& nm : names) if (nm.first == lb.text && std::hypot(nm.second.x - x, nm.second.y - y) < 260.0f) { hit = true; break; }
                        if (hit) continue;
                        placed.push_back(rc); if (lb.cls == 0) names.push_back({lb.text, {x, y}});
                        textOutlined(lb.text.c_str(), x, y, fs, lb.cls == 0 ? WHITE : lb.cls == 3 ? Color{255, 226, 170, 255} : Color{255, 244, 200, 255}, {0, 0, 0, 210}, lb.cls != 0);
                    }
                for (V2 e : BL.exits) { float x = sx(ber::BX + e.x), y = sy(ber::BZ + e.z); DrawCircle((int)x, (int)y, 10, {250, 250, 250, 255}); DrawCircle((int)x, (int)y, 8, {20, 70, 160, 255}); textCentered("✈", x, y, 14, WHITE, true); }
                textCentered("Берлин · Regierungsviertel   ✈ — отсюда уезжают в аэропорт", SW * 0.5f, 26, 18, WHITE, true);
            } else if (!mapIsl) {   // за игровой зоной - затемнение: туда не дойти (шаг 5.29: аэропорт освещён)
                float ax = sx(city.px0), bx = sx(city.px1), ay = sy(city.pz0), by = sy(city.pz1);
                const Color dk = {8, 12, 18, 150};
                const Rectangle hole = city.hasAir ? Rectangle{sx(airX0), sy(airZ0), (airX1 - airX0) / mpp, (airZ1 - airZ0) / mpp} : Rectangle{0, 0, 0, 0};
                if (ax > 0) darkRect(0, 0, ax, (float)SH, hole, dk);
                if (bx < SW) darkRect(bx, 0, SW - bx, (float)SH, hole, dk);
                float l = std::max(ax, 0.0f), r = std::min(bx, (float)SW);
                if (ay > 0 && r > l) darkRect(l, 0, r - l, ay, hole, dk);
                if (by < SH && r > l) darkRect(l, by, r - l, SH - by, hole, dk);
                DrawRectangleLinesEx({ax, ay, bx - ax, by - ay}, 2, {255, 210, 120, 170});
                if (city.hasAir) { V2 q = city.airPt(0, 23); float qx = sx(q.x), qy = sy(q.z); if (qx > -100 && qy > -20 && qx < SW + 100 && qy < SH + 20) textOutlined("Аэропорт «Самара»", qx, qy, 19, WHITE, {0, 0, 0, 210}, true); }
            } else {         // острова: подписи мест
                std::vector<Rectangle> placed;
                for (const isl::Place& pl : isl::layout().places) {
                    float x = sx(isl::IX + pl.u), y = sy(isl::IZ + pl.v);
                    if (x < -100 || y < -20 || x > SW + 100 || y > SH + 20) continue;
                    Vector2 m = MeasureTextEx(gFontBold, pl.name, 16, 0);
                    Rectangle rc = {x - m.x / 2 - 3, y - m.y / 2 - 1, m.x + 6, m.y + 2};
                    bool hit = false; for (const Rectangle& o : placed) if (CheckCollisionRecs(rc, o)) { hit = true; break; }
                    if (hit) continue;
                    placed.push_back(rc);
                    textOutlined(pl.name, x, y, 16, {255, 244, 200, 255}, {0, 0, 0, 210}, true);
                }
                textCentered("Исла-Дорада и Исла-Перла", SW * 0.5f, 26, 20, WHITE, true);
            }
            if (showLabels && !hall::inside()) {
                // подписи не должны наезжать друг на друга: сначала улицы, потом магазины
                std::vector<Rectangle> placed;
                auto tryPlace = [&](const char* s, float x, float y, float size, bool bold) {
                    Vector2 m = MeasureTextEx(bold ? gFontBold : gFont, s, size, 0);
                    Rectangle rc = {x - m.x / 2 - 3, y - m.y / 2 - 1, m.x + 6, m.y + 2};
                    for (const Rectangle& o : placed)
                        if (CheckCollisionRecs(rc, o)) return false;
                    placed.push_back(rc);
                    return true;
                };
                for (const Label& l : labels) {
                    if (mapSize > 1400 && l.cls > 2) continue;
                    float x = sx(l.x), y = sy(l.z);
                    if (x < -100 || y < -20 || x > SW + 100 || y > SH + 20) continue;
                    float fs = l.cls <= 2 ? 19.0f : 16.0f;
                    if (tryPlace(l.text.c_str(), x, y, fs, l.cls <= 2))
                        textOutlined(l.text.c_str(), x, y, fs, WHITE, {0, 0, 0, 210}, l.cls <= 2);
                }
                if (mapSize < 700) {
                    for (const Poi& p : city.pois) {
                        if (p.name.empty()) continue;
                        float x = sx(p.x), y = sy(p.z);
                        if (x < -50 || y < -20 || x > SW + 50 || y > SH + 20) continue;
                        DrawCircle((int)x, (int)y, 4, {255, 210, 60, 255});
                        DrawCircleLines((int)x, (int)y, 4, BLACK);
                        if (tryPlace(p.name.c_str(), x, y - 14, 15, false))
                            textOutlined(p.name.c_str(), x, y - 14, 15, {255, 240, 190, 255}, {0, 0, 0, 200});
                    }
                }
            }
            // помещения: жёлтые - свободны, синие - аренда, зелёные - свои
            for (size_t i = 0; i < city.premises.size(); i++) {
                const Premise& p = city.premises[i];
                float x = sx(p.door.x), y = sy(p.door.z);
                if (x < -20 || y < -20 || x > SW + 20 || y > SH + 20) continue;
                int st = shop.lots[i].state;
                float rr = st ? 8.0f : 6.0f;
                DrawCircle((int)x, (int)y, rr + 2, {0, 0, 0, 200});
                DrawCircle((int)x, (int)y, rr, stateCol[st]);
                if (mapSize < 520 || st) {
                    const char* t = st ? shop.lots[i].name.c_str() : TextFormat("%s · %.0f м²", p.title.c_str(), p.area);
                    textOutlined(t, x, y + 17, 14, stateCol[st], {0, 0, 0, 220}, st != 0);
                }
            }
            // пешеход
            float px = sx(player.x), py = sy(player.z);
            Vector2 d = {std::sin(yaw), -std::cos(yaw)}, rr = {-d.y, d.x};
            DrawCircle((int)px, (int)py, 11, {0, 0, 0, 120});
            DrawTriangle({px + d.x * 13, py + d.y * 13}, {px - d.x * 8 - rr.x * 8, py - d.y * 8 - rr.y * 8}, {px - d.x * 8 + rr.x * 8, py - d.y * 8 + rr.y * 8}, {255, 80, 60, 255});
            // масштабная линейка
            float target = mapSize / 6;
            float nice[] = {10, 20, 50, 100, 200, 500};
            float bar = 10;
            for (float v : nice) if (v <= target) bar = v;
            float bw = bar / mpp;
            DrawRectangle((int)(SW - 24 - bw), SH - 44, (int)bw, 5, WHITE);
            DrawRectangleLines((int)(SW - 24 - bw), SH - 44, (int)bw, 5, BLACK);
            text(TextFormat("%d м", (int)bar), SW - 24 - bw, SH - 36, 16, WHITE);
            // стрелка севера
            DrawTriangle({SW - 40.0f, 86}, {SW - 50.0f, 112}, {SW - 30.0f, 112}, {230, 60, 50, 255});
            textCentered("С", SW - 40.0f, 124, 18, WHITE, true);
        }

        // ---------- миникарта
        if (mode != MODE_MAP && showMini) {
            float R = 150.0f;                         // радиус обзора, м
            float size = miniS;
            float x0 = SW - size - 8, y0 = 8;
            float k = MM / miniSize;
            float ix = (curPos.x - R - (miniCx - miniSize / 2)) * k, iy = (curPos.z - R - (miniCz - miniSize / 2)) * k, is = 2 * R * k;
            const bool miniBj = bj::zone(curPos.x, curPos.z) && gBjMini.id;
            const bool miniBer = ber::zone(curPos.x, curPos.z) && gBerMini.id;
            const bool miniSw = sw::zone(curPos.x, curPos.z) && gSwMini.id;
            const bool miniIsl = isl::zone(curPos.x, curPos.z) || miniBer || miniBj || miniSw;
            if (miniSw) {                             // шаг 5.45: в Швейцарии - план долины
                const float kk = gSwMini.width / (SW_MAP[2] - SW_MAP[0]);
                DrawTexturePro(gSwMini, {(curPos.x - sw::SX - R - SW_MAP[0]) * kk, (curPos.z - sw::SZ - R - SW_MAP[1]) * kk, 2 * R * kk, 2 * R * kk}, {x0, y0, size, size}, {0, 0}, 0, {255, 255, 255, 235});
                const V2 st = sw::station(); const float sc = size / (2 * R), dx = (st.x - curPos.x) * sc, dy = (st.z - curPos.z) * sc, lim = size * 0.5f - 6;
                const float ex2 = x0 + size * 0.5f + std::clamp(dx, -lim, lim), ey2 = y0 + size * 0.5f + std::clamp(dy, -lim, lim);
                DrawCircle((int)ex2, (int)ey2, 6, {250, 250, 250, 255}); DrawCircle((int)ex2, (int)ey2, 4.5f, {20, 70, 160, 255});
            } else if (miniBj) {                             // шаг 5.32: в Пекине - план площади и кварталов
                const float kk = gBjMini.width / (BJ_MAP[2] - BJ_MAP[0]);
                DrawTexturePro(gBjMini, {(curPos.x - bj::JX - R - BJ_MAP[0]) * kk, (curPos.z - bj::JZ - R - BJ_MAP[1]) * kk, 2 * R * kk, 2 * R * kk}, {x0, y0, size, size}, {0, 0}, 0, {255, 255, 255, 235});
            } else if (miniBer) {                            // шаг 5.30: в Берлине - план квартала
                const float kk = gBerMini.width / (BER_MAP[2] - BER_MAP[0]);
                DrawTexturePro(gBerMini, {(curPos.x - ber::BX - R - BER_MAP[0]) * kk, (curPos.z - ber::BZ - R - BER_MAP[1]) * kk, 2 * R * kk, 2 * R * kk}, {x0, y0, size, size}, {0, 0}, 0, {255, 255, 255, 235});
            } else if (miniIsl) {                            // шаг 5.28: на островах своя карта
                const float kk = gIslMini.width / (ISL_MAP[2] - ISL_MAP[0]);
                DrawTexturePro(gIslMini, {(curPos.x - isl::IX - R - ISL_MAP[0]) * kk, (curPos.z - isl::IZ - R - ISL_MAP[1]) * kk, 2 * R * kk, 2 * R * kk}, {x0, y0, size, size}, {0, 0}, 0, {255, 255, 255, 235});
            } else DrawTexturePro(mini.texture, {ix, MM - iy - is, is, -is}, {x0, y0, size, size}, {0, 0}, 0, {255, 255, 255, 225});
            if (!miniIsl) {   // край игровой зоны на миникарте
                float sc = size / (2 * R);
                float ax = x0 + (city.px0 - (curPos.x - R)) * sc, bx = x0 + (city.px1 - (curPos.x - R)) * sc;
                float ay = y0 + (city.pz0 - (curPos.z - R)) * sc, by = y0 + (city.pz1 - (curPos.z - R)) * sc;
                const Color dk = {10, 12, 18, 170};
                const Rectangle hole = city.hasAir ? Rectangle{x0 + (airX0 - (curPos.x - R)) * sc, y0 + (airZ0 - (curPos.z - R)) * sc, (airX1 - airX0) * sc, (airZ1 - airZ0) * sc} : Rectangle{0, 0, 0, 0};      // шаг 5.29: аэропорт освещён
                float l = std::clamp(ax, x0, x0 + size), r = std::clamp(bx, x0, x0 + size), t = std::clamp(ay, y0, y0 + size), b = std::clamp(by, y0, y0 + size);
                if (l > x0) darkRect(x0, y0, l - x0, size, hole, dk);
                if (r < x0 + size) darkRect(r, y0, x0 + size - r, size, hole, dk);
                if (t > y0 && r > l) darkRect(l, y0, r - l, t - y0, hole, dk);
                if (b < y0 + size && r > l) darkRect(l, b, r - l, y0 + size - b, hole, dk);
            }
            DrawRectangleLinesEx({x0 - 1, y0 - 1, size + 2, size + 2}, 1, {240, 240, 240, 150});
            float cy = mode == MODE_WALK ? yaw : flyYaw;
            Vector2 c = {x0 + size / 2, y0 + size / 2}, d = {std::sin(cy), -std::cos(cy)}, rr = {-d.y, d.x};
            DrawTriangle({c.x + d.x * 11, c.y + d.y * 11}, {c.x - d.x * 7 - rr.x * 7, c.y - d.y * 7 - rr.y * 7}, {c.x - d.x * 7 + rr.x * 7, c.y - d.y * 7 + rr.y * 7}, {255, 70, 50, 255});
            textCentered("С", x0 + size / 2, y0 + 11, 15, WHITE, true);
            jobs::drawMini(x0, y0, size, R, curPos);
            if (miniBj) for (V2 e : bj::layout().exits) {
                float sc = size / (2 * R), dx = (bj::JX + e.x - curPos.x) * sc, dy = (bj::JZ + e.z - curPos.z) * sc, lim = size * 0.5f - 6;
                if (std::fabs(dx) > lim || std::fabs(dy) > lim) { float mm = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / mm; dy *= lim / mm; }
                Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
                DrawCircleV(p, 6.5f, {250, 250, 250, 255}); DrawCircleV(p, 5.0f, {20, 70, 160, 255});
            }
            if (miniBer) for (V2 e : ber::layout().exits) {          // шаг 5.31: откуда уезжают в аэропорт
                float sc = size / (2 * R), dx = (ber::BX + e.x - curPos.x) * sc, dy = (ber::BZ + e.z - curPos.z) * sc, lim = size * 0.5f - 6;
                if (std::fabs(dx) > lim || std::fabs(dy) > lim) { float mm = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / mm; dy *= lim / mm; }
                Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
                DrawCircleV(p, 6.5f, {250, 250, 250, 255}); DrawCircleV(p, 5.0f, {20, 70, 160, 255});
            }
            own::drawMini(x0, y0, size, R, curPos);
            if (mp::on()) mp::drawMini(x0, y0, size, R, curPos);
            traffic::Alert al = traffic::alert();
            if (al.on) {                                // шаг 5.12: мигающая отметка происшествия
                float sc = size / (2 * R), dx = (al.x - curPos.x) * sc, dy = (al.z - curPos.z) * sc, lim = size * 0.5f - 5;
                if (std::fabs(dx) > lim || std::fabs(dy) > lim) { float mm = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / mm; dy *= lim / mm; }
                Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
                bool bl2 = std::fmod((float)GetTime() * 2.0f, 1.0f) < 0.5f;
                Color cc = al.kind == 1 ? Color{255, 140, 30, 255} : bl2 ? Color{255, 60, 50, 255} : Color{70, 120, 255, 255};
                DrawCircleV(p, 6.0f, {12, 14, 20, 230});
                DrawCircleV(p, 4.5f, cc);
            }
        }

        // ---------- строка сводки слева сверху: деньги, день и час, уровень
        {
            const char* modeNames[3] = {"Пешком", "Дрон", "План"};
            std::string sMoney = TextFormat("%s%s ₽", shop.money < 0 ? "−" : "", fmtMoney(shop.money < 0 ? -shop.money : shop.money));
            std::string sRest = TextFormat("%s · ур. %d%s%s", shop.clockText().c_str(), shop.level(), mode != MODE_WALK ? " · " : "", mode != MODE_WALK ? modeNames[mode] : "");
            float wm = uiMeasure(sMoney.c_str(), 15, true).x, wr = uiMeasure(sRest.c_str(), 13, false).x;
            float w = std::min(hudRect.width, wm + wr + 30);
            ui::pill({hudRect.x, hudRect.y, w, hudRect.height}, {10, 14, 20, 140});
            text(sMoney.c_str(), hudRect.x + 10, hudRect.y + 5, 15, shop.money < 0 ? Color{255, 140, 130, 255} : Color{150, 235, 160, 255}, true);
            text(sRest.c_str(), hudRect.x + 20 + wm, hudRect.y + 6.5f, 13, {225, 232, 240, 255});
            // улица - одной неяркой строкой, только на улице
            // шаг 5.8: число, температура и погода - тоже одной неяркой строкой
            std::string sW = TextFormat("%s · %s", env::dateText().c_str(), (env::tropic && (env::S.kind == env::SNOW || env::S.kind == env::BLIZZARD)) ? "дождь" : env::kindName(env::S.kind));
            text(sW.c_str(), hudRect.x + 4, hudRect.y + hudRect.height + 4, 12, {214, 226, 240, 215});
            if (!shop.inside && mode != MODE_MAP && !street.empty()) text(street.c_str(), hudRect.x + 4, hudRect.y + hudRect.height + 20, 12, {235, 228, 200, 210});
        }
        if (!touchUI) {
            bool card = mode == MODE_WALK && (shop.inside || shop.nearIdx >= 0);
            if (showHelp) {
                const char* lines[] = {
                    "Tab (держать) — колесо: руки, телефон, лопата, дрон, карта · 1·2·3 — пешком / дрон / план · WASD — движение · мышь — обзор (ЛКМ захват, Esc отпустить)",
                    "Shift — быстрее · Space/Ctrl — вверх/вниз (дрон) · колесо — скорость/масштаб · план: ПКМ — перейти сюда",
                    "T — время суток (авто/день/вечер/ночь) · F2 — тени · F9 — графика «как было» · M — миникарта · L — подписи · F11 — экран · F3 — диагностика",
                    "E у двери подъезда — войти в жилой дом: лестница, лифт (колесо или ↑ ↓ — этаж, E — двери), одна квартира открыта для осмотра",
                    "P — телефон: подработка (расклейка объявлений, курьер). Точки заказа: жёлтые метки на улице и на миникарте, у точки держать E",
                    "C (держать) — лопата: зимой расчищать снег перед собой, он ложится кучей сбоку. Заваленный вход отпугивает покупателей",
                    "Помещение: вход через дверь · R аренда · B купить · X съехать · F редактор · E у компьютера · N — к следующему",
                    "Свой магазин: O — открыть/закрыть · I — панель торговли · G — дозаказать товар · − / + — общая наценка",
                    "Доставка: E — взять коробку из кузова · ЛКМ — открыть / поставить · R — повернуть · ПКМ — закрыть",
                };
                int n = 7;
                float y = SH - 14.0f - n * 17 - (card ? 44 : 0);
                ui::pill({8, y - 8, 706, n * 17 + 14.0f}, {10, 14, 20, 170});
                for (int i = 0; i < n; i++) text(lines[i], 16, y + i * 17, 12.5f, {225, 230, 235, 255});
                text(TextFormat("%s · %d FPS · версия %s", city.name.c_str(), GetFPS(), SHOPSIM_VERSION), 16, y - 26, 12, {200, 208, 218, 220});
            } else if (timeSec < 30 && !card && mode == MODE_WALK) text("H — управление", 12, SH - 24.0f, 12, {225, 230, 235, 190});
            if (gOldLook && !shotPath) text("Графика «как было» (до шага 5.44) · F9 — вернуть", SW * 0.5f - 190.0f, 10, 14, {255, 222, 130, 235});
        }
        if (!inEditor && !hall::inside() && mode == MODE_WALK && shop.inside && !shop.pc) shop.drawPriceTags(MatrixMultiply(vp.view, vp.proj), vp.camPos, SW, SH);   // шаг 5.43
        if (shop.pc && !shop.editor) shop.drawPc(SW, SH);
        else {
            if (mode == MODE_WALK && !hall::inside()) shop.drawShopChip(SW, SH, !cursorLocked || touchUI, hudRect.y + hudRect.height + 20);
            if (mode == MODE_WALK && !hall::inside()) shop.drawHold(SW, SH, !cursorLocked || touchUI);      // шаг 5.59: задержанный вор
            shop.tillView = vp.view; shop.tillProj = vp.proj;
            if (mode == MODE_WALK && !hall::inside()) shop.drawTill(SW, SH, !cursorLocked || touchUI || shotPath);
            if (mode == MODE_WALK && !hall::inside()) shop.cleanDraw(SW, SH);
            {   // шаг 5.24: у дверей банка - вход в кредитный отдел
                float ba = 0, bd = 0;
                bool bankOk = city.hasBank && mode == MODE_WALK && !hall::inside() && !shop.inside && !shop.editor && !jobs::open() && city.bankLocal(player.x, player.z, ba, bd);
                bool atCounter = bankOk && city.bankDoorOpen && city.bankInside(player.x, player.z) && bd > 9.7f && std::fabs(ba) < 11.5f;     // у стойки
                bool atShut = bankOk && !city.bankDoorOpen && bd < 5.0f && std::fabs(ba) < 3.0f;                                                // у закрытой двери
                bool atBank = atCounter || atShut;
                if (argBankUi && atBank) { shop.bankOpen = true; argBankUi = false; }
                shop.drawBank(SW, SH, !cursorLocked || touchUI || shotPath, atBank);
            }
            if (mode == MODE_WALK && !hall::inside()) shop.drawCard(SW, SH, !cursorLocked || touchUI, player, yaw);
            shop.drawDelivery(SW, SH, mode == MODE_WALK);
        }
        if (mp::on() && !inEditor && mode != MODE_MAP) {       // шаг 5.56: имена других игроков
            mp::drawTags(MatrixMultiply(vp.view, vp.proj), vp.camPos, SW, SH, mpZone, mpPlace, rideBus, mpBusHost);
            text(mp::count() ? TextFormat("Сеть: игроков рядом — %d", mp::count()) : "Сеть: пока никого", 12, SH - 46.0f, 13, {190, 222, 255, 220});
        }
        if (!inEditor && hall::inside()) hall::drawUI(MatrixMultiply(vp.view, vp.proj), vp.camPos, SW, SH, touchUI);
        if (!inEditor && airBtn.width > 0) {                           // шаг 5.27: действие в аэровокзале
            ui::pill(airBtn, {12, 16, 24, 205});
            DrawRectangleRoundedLines(airBtn, 0.35f, 6, {255, 255, 255, 60});
            textCentered(TextFormat("%s%s", touchUI ? "" : "E — ", airText.c_str()), airBtn.x + airBtn.width / 2, airBtn.y + airBtn.height / 2, 15, WHITE, true);
        }
        for (Rectangle& rc : liftBtn) rc = {0, 0, 0, 0};
        if (!inEditor && mode == MODE_WALK && isl::liftOpen()) {        // шаг 5.29: панель лифта отеля
            const float bw = touchUI ? 300.0f : 280.0f, bh = touchUI ? 46.0f : 34.0f, gap = 6.0f;
            const float px = SW * 0.5f - bw * 0.5f, ph = 44.0f + 6 * (bh + gap) + 8.0f, py = std::max(8.0f, SH * 0.66f - ph);
            ui::pill({px - 12, py, bw + 24, ph}, {12, 16, 24, 225});
            textCentered("Grand Hotel Dorada · лифт", SW * 0.5f, py + 20, 16, {230, 200, 130, 255}, true);
            for (int k = 0; k < 6; k++) {
                const int fl = 6 - k;
                Rectangle rc = {px, py + 40.0f + k * (bh + gap), bw, bh};
                liftBtn[fl - 1] = rc;
                const bool here = isl::hotelFloor() == fl;
                DrawRectangleRounded(rc, 0.3f, 6, here ? Color{60, 120, 90, 240} : Color{44, 52, 66, 240});
                int mine = 0; for (int n = 1; n <= isl::HT_ROOMS; n++) mine += isl::roomOwned(fl, n);
                const char* kind = fl == 6 ? "президентские и эконом" : "бизнес и эконом";
                const char* t = fl == 1 ? "1 · лобби, ресторан, бар" : mine ? TextFormat("%d · %s · ваших: %d", fl, kind, mine) : TextFormat("%d · %s · %d–%d", fl, kind, fl * 100 + 1, fl * 100 + isl::HT_ROOMS);
                textCentered(t, rc.x + rc.width / 2, rc.y + rc.height / 2, 15, WHITE, here);
            }
            if (!touchUI) textCentered("клавиши 1–6 — этаж, E — закрыть", SW * 0.5f, py + ph + 12, 13, {210, 216, 226, 255}, false);
        }
        if (!inEditor && mode == MODE_WALK && isl::riding()) {          // скорость прокатного транспорта
            const char* t = isl::subDepth() >= 0 ? TextFormat("%s · %d км/ч · глубина %d м · %s ₽/час", isl::vehName(isl::rideKind()), (int)std::lround(isl::rideKmh()), (int)std::lround(isl::subDepth()), fmtMoney(isl::vehPrice(isl::rideKind())))
                : TextFormat("%s · %d км/ч · %s ₽/час", isl::vehName(isl::rideKind()), (int)std::lround(isl::rideKmh()), fmtMoney(isl::vehPrice(isl::rideKind())));
            Vector2 m = MeasureTextEx(gFontBold, t, 16, 0);
            ui::pill({SW * 0.5f - m.x * 0.5f - 12, SH * 0.70f - 40, m.x + 24, 28}, {12, 16, 24, 190});
            textCentered(t, SW * 0.5f, SH * 0.70f - 26, 16, WHITE, true);
        }
        if (!inEditor && mode == MODE_WALK && !sw::tourHud().empty() && flyT <= 0) {      // шаг 5.58: полёт на вертолёте, лыжи, высота на тропе
            const char* t = sw::tourHud().c_str();
            Vector2 m = MeasureTextEx(gFontBold, t, 16, 0);
            ui::pill({SW * 0.5f - m.x * 0.5f - 12, SH * 0.70f - 40, m.x + 24, 28}, {12, 16, 24, 190});
            textCentered(t, SW * 0.5f, SH * 0.70f - 26, 16, WHITE, true);
        }
        const bool hudBj = bj::layout().ok && bj::zone(player.x, player.z);
        if (!inEditor && mode == MODE_WALK && cq::hasFlight() && cq::zone(player.x, player.z) && flyT <= 0) {      // шаг 5.72: в Чунцине видно, где автобус в аэропорт
            float bd = 0; V2 be = cq::nearestExit(player.x, player.z, bd);
            float rel = std::atan2(be.x - player.x, -(be.z - player.z)) - yaw;
            while (rel > PI) rel -= 2 * PI; while (rel < -PI) rel += 2 * PI;
            const char* dir = std::fabs(rel) < 0.5f ? "прямо" : std::fabs(rel) > 2.6f ? "позади" : rel > 0 ? "справа" : "слева";
            const char* t = cq::riding() ? cq::rideText().c_str() : TextFormat("✈ Домой — с остановки автобуса в аэропорт: %d м, %s", (int)bd, dir);      // шаг 5.75: в кабине канатной дороги - сколько осталось
            Vector2 m = MeasureTextEx(gFontBold, t, 15, 0);
            DrawRectangleRounded({SW * 0.5f - m.x * 0.5f - 12, 8, m.x + 24, 26}, 0.45f, 6, {16, 52, 120, 215});
            textCentered(t, SW * 0.5f, 21, 15, WHITE, true);
        }
        if (!inEditor && mode == MODE_WALK && ((ber::layout().ok && ber::zone(player.x, player.z)) || hudBj) && flyT <= 0) {      // шаг 5.31: в Берлине (и в Пекине) всегда видно, как вернуться домой
            float bd = 0; V2 be = hudBj ? bj::nearestExit(player.x, player.z, bd) : ber::nearestExit(player.x, player.z, bd);
            float rel = std::atan2(be.x - player.x, -(be.z - player.z)) - yaw;
            while (rel > PI) rel -= 2 * PI; while (rel < -PI) rel += 2 * PI;
            const char* dir = std::fabs(rel) < 0.5f ? "прямо" : std::fabs(rel) > 2.6f ? "позади" : rel > 0 ? "справа" : "слева";
            const char* t = TextFormat("✈ Домой — к синей стеле %s: %d м, %s", hudBj ? "PEK" : "BER", (int)bd, dir);
            Vector2 m = MeasureTextEx(gFontBold, t, 15, 0);
            DrawRectangleRounded({SW * 0.5f - m.x * 0.5f - 12, 8, m.x + 24, 26}, 0.45f, 6, {16, 52, 120, 215});
            textCentered(t, SW * 0.5f, 21, 15, WHITE, true);
        }
        if (float lf = isl::liftFade(); lf > 0.01f) DrawRectangle(0, 0, SW, SH, {8, 10, 14, (unsigned char)(lf * 255)});
        if (flyT > 0) {                                                 // шаг 5.28: перелёт
            const float TM = FLY_T0 + flyLeg[0].dur, TE = TM + flyLeg[1].dur;
            float dark = 0, white = 0;
            if (flyT < FLY_T0) dark = flyT / (FLY_T0 - 0.1f);
            else if (flyT < TM) { dark = 1.0f - (flyT - FLY_T0) / 0.9f; white = 1.0f - (TM - flyT) / 1.6f; }
            else if (flyT < TE) { white = 1.0f - (flyT - TM) / 1.6f; dark = 1.0f - (TE - flyT) / 0.9f; }
            else dark = 1.0f - (flyT - TE) / 1.5f;
            if (white > 0) DrawRectangle(0, 0, SW, SH, {236, 240, 246, (unsigned char)(std::clamp(white, 0.0f, 1.0f) * 255)});      // облака
            if (dark > 0) DrawRectangle(0, 0, SW, SH, {8, 12, 20, (unsigned char)(std::clamp(dark, 0.0f, 1.0f) * 255)});
            const char* fl = flyDest == 7 ? "Рейс VG 401 · Самара — Швейцария" : flyDest == 8 ? "Рейс VG 402 · Швейцария — Самара" : flyDest == 5 ? (cq::hasFlight() ? "Рейс VG 501 · Самара — Чунцин" : "Рейс VG 501 · Самара — Пекин") : flyDest == 6 ? (cq::hasFlight() ? "Рейс VG 502 · Чунцин — Самара" : "Рейс VG 502 · Пекин — Самара") : flyDest == 3 ? "Рейс VG 301 · Самара — Берлин" : flyDest == 4 ? "Рейс VG 302 · Берлин — Самара" : flyDest == 1 ? "Рейс VG 205 · Самара — Исла-Дорада" : "Рейс VG 206 · Исла-Дорада — Самара";
            const char* dur = flyDest >= 7 ? "в пути 4 ч 30 мин" : flyDest >= 5 ? "в пути 7 ч" : flyDest >= 3 ? "в пути 5 ч" : "в пути 3 ч 40 мин";
            if (dark > 0.6f || white > 0.75f) {
                const Color c1 = dark > 0.6f ? WHITE : Color{30, 40, 60, 255}, c2 = dark > 0.6f ? Color{200, 210, 224, 255} : Color{60, 72, 96, 255};
                textCentered(fl, SW * 0.5f, SH * 0.46f, 24, c1, true);
                textCentered(dur, SW * 0.5f, SH * 0.46f + 34, 16, c2, true);
            } else if (flyT >= FLY_T0 && flyT < TE) {
                const float us = std::clamp(SH / 720.0f, 0.8f, 1.7f);
                const char* ph = flyT < TM ? (flyLeg[0].type == 0 ? (flyCab.y - flyLeg[0].p.y < 4.0f ? "Взлёт" : "Набор высоты") : "Набор высоты") : (flyLeg[1].type == 1 ? (flyCab.y - flyLeg[1].p.y < 4.0f ? "Посадка" : "Заход на посадку") : "Снижение");
                std::string line = std::string(fl) + "  ·  " + ph + TextFormat("  ·  %d км/ч, высота %d м", (int)(flyCab.speed * 3.6f), (int)std::max(0.0f, flyCab.y - flyLeg[flyT < TM ? 0 : 1].p.y - 3.4f));
                DrawRectangle(0, (int)(SH - 58 * us), SW, (int)(58 * us), {8, 12, 20, 150});
                if (mp::on()) { const std::string jm = mp::jetMates(flyDest); if (!jm.empty()) textCentered(("Этим же рейсом летит: " + jm).c_str(), SW * 0.5f, SH - 76 * us, 15 * us, {190, 222, 255, 255}, true); }
                textCentered(line.c_str(), SW * 0.5f, SH - 40 * us, 17 * us, WHITE, true);
                textCentered(touchUI ? "мышь или палец — осмотреться · нажмите здесь, чтобы пропустить" : "мышь — осмотреться · Пробел — пропустить", SW * 0.5f, SH - 18 * us, 13 * us, {200, 210, 224, 255}, true);
            }
        }
        if (!inEditor && hallBtn.width > 0) {
            ui::pill(hallBtn, {12, 16, 24, 205});
            DrawRectangleRoundedLines(hallBtn, 0.35f, 6, {255, 255, 255, 60});
            textCentered(TextFormat("%s%s", hallHouse ? (touchUI ? "Войти в дом" : "E — войти в дом") : touchUI ? "Войти в подъезд" : "E — войти в подъезд", hallNote.c_str()), hallBtn.x + hallBtn.width / 2, hallBtn.y + hallBtn.height / 2, 15, WHITE, true);
        }
        if (!inEditor && mode == MODE_WALK && !shop.inside && !hall::inside()) life::drawUI(gLifeIn);     // шаг 5.16: музыканту можно дать денег
        if (!inEditor && mode == MODE_WALK && !shop.inside && !hall::inside() && !jobs::open()) own::drawUI(gOwnIn);
        if (gViewBtn.width > 0 && !inEditor) {
            ui::pill(gViewBtn, {12, 16, 24, 205});
            uiTextC(gFirstPerson ? "Вид: сзади" : "Вид: из салона", gViewBtn.x + gViewBtn.width * 0.5f, gViewBtn.y + gViewBtn.height * 0.5f, 14 * std::clamp(SH / 720.0f, 0.8f, 1.7f), WHITE, true);
        }
        if (mp::on() || argVoiceHud) {      // шаг 5.58: голосовой чат - держишь клавишу (или кнопку на экране) и говоришь
            bool hold = !jobs::open() && !inEditor && IsKeyDown(gSet.voiceKey);
            if (plat::touch) for (const plat::Touch& t : plat::touches()) if (CheckCollisionPointRec(t.p, voiceBtn)) hold = true;
            if (argVoiceHud) hold = true;
            if (argVoiceTone) voice::debugTone((int)(16000 * std::min(dt, 0.1f)));      // проверка: вместо микрофона - тон
            static const float VVOL[4] = {0.0f, 0.6f, 1.0f, 1.6f};
            voice::setVolume(VVOL[std::clamp(gSet.voiceVol, 0, 3)]); voice::setTalk(hold);
            std::string vpk[6]; static uint32_t vseq = 0;
            const int vn = voice::capture(vpk, 6);
            for (int i = 0; i < vn; i++) net::sendBlob(net::B_VOICE, 0, ++vseq, vpk[i]);
            const char* vt = hold ? (voice::micState() == 2 ? "Микрофон недоступен" : "Микрофон включён — вас слышат") : mp::voiceWho()[0] ? TextFormat("Говорит: %s", mp::voiceWho()) : nullptr;
            if (plat::touch || argVoiceHud) { ui::face(voiceBtn, hold ? Color{190, 50, 44, 230} : Color{10, 14, 20, 190}); textCentered("Голос", voiceBtn.x + voiceBtn.width / 2, voiceBtn.y + voiceBtn.height / 2, 13 * std::clamp(SH / 720.0f, 0.8f, 1.7f), WHITE, true); }
            if (vt) {
                Vector2 m = MeasureTextEx(gFontBold, vt, 16, 0);
                ui::pill({SW * 0.5f - m.x * 0.5f - 12, 46, m.x + 24, 28}, hold && voice::micState() != 2 ? Color{150, 30, 30, 210} : Color{12, 16, 24, 190});
                textCentered(vt, SW * 0.5f, 60, 16, WHITE, true);
            }
        }
        if (!inEditor) {        // шаг 5.9: телефон и подработка
            jobs::In ji;
            ji.player = player; ji.yaw = yaw; ji.dt = dt; ji.touch = touchUI; ji.SW = SW; ji.SH = SH;
            ji.walk = mode == MODE_WALK && !shop.inside && rideBus < 0 && !hall::inside();
            jobs::update(shop, ji);
            jobs::drawUI(shop, ji);
            DrawRectangleRounded(phoneBtn, 0.3f, 6, {10, 14, 20, (unsigned char)(jobs::open() ? 210 : 130)});
            Rectangle ic = {phoneBtn.x + phoneBtn.width * 0.5f - 6, phoneBtn.y + 5, 12, 20};
            DrawRectangleRoundedLines(ic, 0.3f, 4, {255, 255, 255, 225});
            DrawRectangleRec({ic.x + 4, ic.y + 16, 4, 1.5f}, {255, 255, 255, 225});
            if (jobs::active()) DrawCircleV({phoneBtn.x + phoneBtn.width - 5, phoneBtn.y + 6}, 4, {255, 205, 70, 255});
            // шаг 5.14: кнопка колеса вещей (на ПК - подсказка, колесо открывается клавишей Tab)
            DrawRectangleRounded(wheelBtn, 0.3f, 6, {10, 14, 20, (unsigned char)(wheelOpen ? 210 : 130)});
            {
                Vector2 c = {wheelBtn.x + wheelBtn.width * 0.5f, wheelBtn.y + wheelBtn.height * 0.5f};
                DrawRing(c, 6.5f, 9.0f, 0, 360, 24, {255, 255, 255, 225});
                for (int q = 0; q < 5; q++) { float a = (-90.0f + q * 72.0f) * DEG2RAD; DrawCircleV({c.x + std::cos(a) * 7.8f, c.y + std::sin(a) * 7.8f}, 2.0f, {255, 255, 255, 235}); }
                if (tool == 2) DrawCircleV({wheelBtn.x + wheelBtn.width - 5, wheelBtn.y + 6}, 4, {120, 200, 255, 255});
            }
        }
        wheelAnim += ((wheelOpen ? 1.0f : 0.0f) - wheelAnim) * std::min(1.0f, dt * 14.0f);
        if (argWheel >= 0) wheelAnim = 1.0f;
        if (wheelAnim > 0.02f && !inEditor) {
            const float k = wheelK, A = wheelAnim;
            auto al = [&](int v) { return (unsigned char)std::max(0.0f, std::min(255.0f, v * A)); };
            DrawRectangle(0, 0, SW, SH, {6, 8, 12, al(110)});
            const float r0 = 62 * k, r1 = 182 * k * (0.9f + 0.1f * A);
            for (int q = 0; q < 5; q++) {
                const bool on = q == wheelSel, cur = (q == 0 && tool == 0) || (q == 2 && tool == 2);
                float a0 = -90.0f + q * 72.0f - 35.0f, a1 = a0 + 70.0f;
                DrawRing(wheelC, r0, on ? r1 + 8 * k : r1, a0, a1, 24, on ? Color{60, 132, 216, al(235)} : Color{16, 20, 28, al(205)});
                DrawRingLines(wheelC, r0, on ? r1 + 8 * k : r1, a0, a1, 24, {255, 255, 255, al(on ? 150 : 46)});
                float a = (-90.0f + q * 72.0f) * DEG2RAD;
                Vector2 c = {wheelC.x + std::cos(a) * 118 * k, wheelC.y + std::sin(a) * 118 * k - 8 * k};
                const Color w = {255, 255, 255, al(on ? 255 : 215)};
                const float u = 1.5f * k;
                if (q == 0) {                                           // ладонь
                    DrawRectangleRounded({c.x - 9 * u, c.y - 3 * u, 18 * u, 15 * u}, 0.4f, 6, w);
                    for (int f = 0; f < 4; f++) DrawRectangleRounded({c.x - 9 * u + f * 4.8f * u, c.y - 13 * u + std::fabs(f - 1.5f) * 2 * u, 3.6f * u, 13 * u}, 0.9f, 6, w);
                    DrawRectangleRounded({c.x - 14 * u, c.y + 1 * u, 7 * u, 4 * u}, 0.9f, 6, w);
                } else if (q == 1) {                                    // телефон
                    DrawRectangleRounded({c.x - 7.5f * u, c.y - 13 * u, 15 * u, 26 * u}, 0.25f, 6, w);
                    DrawRectangleRec({c.x - 5.5f * u, c.y - 10 * u, 11 * u, 18 * u}, {40, 96, 170, al(255)});
                    DrawCircleV({c.x, c.y + 10.5f * u}, 1.3f * u, {30, 34, 40, al(255)});
                } else if (q == 2) {                                    // лопата
                    DrawLineEx({c.x + 9 * u, c.y - 13 * u}, {c.x - 3 * u, c.y + 3 * u}, 2.6f * u, w);
                    DrawLineEx({c.x + 5.5f * u, c.y - 15 * u}, {c.x + 12 * u, c.y - 10 * u}, 2.6f * u, w);
                    Vector2 b0 = {c.x - 3 * u, c.y + 3 * u};
                    DrawTriangle({b0.x - 5 * u, b0.y - 2 * u}, {b0.x - 9 * u, b0.y + 10 * u}, {b0.x + 3 * u, b0.y + 5 * u}, w);
                    DrawTriangle({b0.x - 5 * u, b0.y - 2 * u}, {b0.x + 3 * u, b0.y + 5 * u}, {b0.x + 1.5f * u, b0.y + 1.5f * u}, w);
                } else if (q == 3) {                                    // дрон
                    DrawLineEx({c.x - 10 * u, c.y - 7 * u}, {c.x + 10 * u, c.y + 7 * u}, 2.2f * u, w);
                    DrawLineEx({c.x - 10 * u, c.y + 7 * u}, {c.x + 10 * u, c.y - 7 * u}, 2.2f * u, w);
                    DrawRectangleRounded({c.x - 4.5f * u, c.y - 3.5f * u, 9 * u, 7 * u}, 0.4f, 6, w);
                    for (int f = 0; f < 4; f++) DrawRing({c.x + (f % 2 ? 10 : -10) * u, c.y + (f / 2 ? 7 : -7) * u}, 3.2f * u, 4.8f * u, 0, 360, 16, w);
                } else {                                                // карта
                    for (int f = 0; f < 3; f++) {
                        float x0 = c.x - 12 * u + f * 8 * u, dy = f % 2 ? 3 * u : 0;
                        DrawTriangle({x0, c.y - 10 * u + dy}, {x0, c.y + 8 * u + dy}, {x0 + 8 * u, c.y + 8 * u + 3 * u - dy}, f % 2 ? Color{210, 220, 232, al(255)} : w);
                        DrawTriangle({x0, c.y - 10 * u + dy}, {x0 + 8 * u, c.y + 8 * u + 3 * u - dy}, {x0 + 8 * u, c.y - 10 * u + 3 * u - dy}, f % 2 ? Color{210, 220, 232, al(255)} : w);
                    }
                    DrawCircleV({c.x + 1 * u, c.y - 2 * u}, 2.6f * u, {214, 60, 50, al(255)});
                }
                textCentered(WHEEL_NAMES[q], c.x, c.y + 32 * k, 15 * k, w, true);
                if (cur) DrawCircleV({c.x, c.y + 46 * k}, 3 * k, {120, 200, 255, al(255)});
            }
            DrawCircleV(wheelC, r0 - 5 * k, {12, 16, 22, al(215)});
            textCentered(wheelSel >= 0 ? WHEEL_NAMES[wheelSel] : "Выбор", wheelC.x, wheelC.y - 7 * k, 17 * k, {255, 255, 255, al(255)}, true);
            textCentered(touchUI ? "коснитесь" : "отпустите Tab", wheelC.x, wheelC.y + 13 * k, 11.5f * k, {200, 210, 224, al(220)});
        }
        shop.drawToast(SW, SH, dt);
        if (touchUI && !inEditor) {
            static const char* MODE_NAMES[3] = {"Пешком", "Дрон", "План"};
            // кнопка меню: три полоски; сами пункты видны, только пока меню открыто
            DrawRectangleRounded(menuBtn, 0.3f, 6, {10, 14, 20, (unsigned char)(menuOpen ? 210 : 130)});
            for (int k = 0; k < 3; k++) DrawRectangleRounded({menuBtn.x + 10, menuBtn.y + 8 + k * 6.0f, menuBtn.width - 20, 2.5f}, 0.5f, 4, {255, 255, 255, 220});
            if (menuOpen) {
                std::string l0 = TextFormat("Режим: %s", MODE_NAMES[mode]), l1 = TextFormat("Время: %s", timeMode < 0 ? "по часам" : (timeMode == 0 ? "день" : timeMode == 1 ? "вечер" : "ночь"));
                std::string l3 = TextFormat("Графика: %s", GFX_NAMES[gfx]), l4 = showMini ? "Скрыть карту" : "Показать карту";
                const char* labels5[6] = {l0.c_str(), l1.c_str(), "К помещению »", l3.c_str(), l4.c_str(), "Пауза · настройки"};
                for (int i = 0; i < 6; i++) {
                    Rectangle r = touchBtn(i);
                    ui::pill(r, {10, 14, 20, 215});
                    textCentered(labels5[i], r.x + r.width / 2, r.y + r.height / 2, 14, WHITE, true);
                }
            }
            auto tbtn = [&](Rectangle r, const char* label, float size, Color bg) {
                ui::face(r, bg);
                textCentered(label, r.x + r.width / 2, r.y + r.height / 2, size, WHITE, true);
            };
            if (seaBtns) { tbtn(seaUp, "▲", 24, {10, 14, 20, 190}); tbtn(seaDown, "▼", 24, {10, 14, 20, 190}); }
            if (mode == MODE_FLY) {
                tbtn(dbUp, "▲", 24, {10, 14, 20, 190});
                tbtn(dbDown, "▼", 24, {10, 14, 20, 190});
                tbtn(dbSpeed, TextFormat("Скорость %d", (int)std::lround(flySpeed)), 16, {10, 14, 20, 190});
            } else if (mode == MODE_MAP) {
                float cx = SW / 2.0f, cy = SH / 2.0f;
                DrawRing({cx, cy}, 9, 11, 0, 360, 24, {255, 255, 255, 230});
                DrawLineEx({cx - 18, cy}, {cx - 5, cy}, 2, WHITE); DrawLineEx({cx + 5, cy}, {cx + 18, cy}, 2, WHITE);
                DrawLineEx({cx, cy - 18}, {cx, cy - 5}, 2, WHITE); DrawLineEx({cx, cy + 5}, {cx, cy + 18}, 2, WHITE);
                tbtn(mapGo, "Перейти сюда пешком", 17, {36, 110, 190, 235});
            }
            if (mode != MODE_MAP) {
                // стик: пока палец не на экране - едва заметный кружок в углу
                Vector2 base = joyId >= 0 ? joyAnchor : Vector2{SW * 0.09f, SH * 0.80f};
                unsigned char ja = joyId >= 0 ? 44 : 20;
                DrawCircleV(base, joyR, {255, 255, 255, ja});
                DrawRing(base, joyR - 1.5f, joyR, 0, 360, 40, {255, 255, 255, (unsigned char)(ja * 2)});
                DrawCircleV(Vector2Add(base, Vector2Scale(joyVec, joyR)), SH * 0.036f, {255, 255, 255, (unsigned char)(joyId >= 0 ? 130 : 60)});
            }
            if (timeSec < 25 && mode == MODE_WALK && !shop.inside && shop.nearIdx < 0) {
                textCentered("Слева — ходьба, справа — обзор", SW / 2.0f, 52, 14, {255, 255, 255, 220}, true);
            }
        }
        if (shovelBtn.width > 0 && mode == MODE_WALK && !inEditor) {   // шаг 5.13: кнопка лопаты (держать)
            ui::pill(shovelBtn, {10, 14, 20, 190});
            DrawRectangleRoundedLines(shovelBtn, 0.35f, 8, {255, 255, 255, 60});
            textCentered(shovelFull ? "Бросить" : "Зачерпнуть", shovelBtn.x + shovelBtn.width / 2, shovelBtn.y + shovelBtn.height / 2, 16, WHITE, true);
        }
        if (mpBtn.width > 0 && mode == MODE_WALK && !inEditor) {       // шаг 5.56: сесть в машину другого игрока / выйти
            DrawRectangleRounded(mpBtn, 0.35f, 8, {30, 96, 170, 225});
            textCentered(mpHint.c_str(), mpBtn.x + mpBtn.width / 2, mpBtn.y + mpBtn.height / 2, 16, WHITE, true);
        }
        if (busBtn.width > 0 && mode == MODE_WALK && !inEditor) {      // шаг 5.26: кнопка "сесть / встать" (в автобус входят ногами)
            DrawRectangleRounded(busBtn, 0.35f, 8, {30, 96, 170, 225});
            textCentered(busHint == 4 ? TextFormat(touchUI ? "Войти в автобус · %d ₽" : "E — войти в автобус · %d ₽", BUS_FARE) : busHint == 2 ? (touchUI ? "Встать" : "E — встать") : (touchUI ? "Сесть" : "E — сесть"),
                         busBtn.x + busBtn.width / 2, busBtn.y + busBtn.height / 2, 16, WHITE, true);
        } else if (rideBus >= 0 && mode == MODE_WALK && !inEditor) {
            textCentered(traffic::busState(rideBus).open ? "Остановка · двери открыты" : "Маршрут 34", SW / 2.0f, SH * 0.74f, 14, {255, 255, 255, 210}, true);
        } else if (busHint == 3 && mode == MODE_WALK && !inEditor) {
            textCentered(TextFormat("Маршрут 34 · проезд %d ₽ · вход по кнопке, когда откроются двери", BUS_FARE), SW / 2.0f, SH * 0.74f, 14, {255, 255, 255, 210}, true);
        }
        if (busBtn2.width > 0 && mode == MODE_WALK && !inEditor) {     // шаг 5.29: выход из автобуса по кнопке
            DrawRectangleRounded(busBtn2, 0.35f, 8, {40, 130, 80, 225});
            textCentered(touchUI ? "Выйти" : "F — выйти", busBtn2.x + busBtn2.width / 2, busBtn2.y + busBtn2.height / 2, 16, WHITE, true);
        }
        if (payFlash > 0 && !inEditor) {                               // экран валидатора у двери
            payFlash -= GetFrameTime();
            float al = std::min(1.0f, payFlash / 0.5f);
            Rectangle r = {SW * 0.5f - 95, SH * 0.56f, 190, 58};
            DrawRectangleRounded(r, 0.22f, 8, Fade(Color{24, 28, 34, 255}, 0.92f * al));
            DrawRectangleRounded({r.x + 6, r.y + 6, r.width - 12, r.height - 12}, 0.18f, 8, Fade(Color{40, 150, 70, 255}, al));
            textCentered("ОПЛАЧЕНО", r.x + r.width / 2, r.y + 21, 16, Fade(WHITE, al), true);
            textCentered(TextFormat("%d ₽ · счастливого пути", BUS_FARE), r.x + r.width / 2, r.y + 40, 12, Fade(WHITE, al), true);
        }
        if (showDiag && !inEditor) {      // диагностика: что за устройство и на что жаловалась графика
            Rectangle r = diagRect;
            ui::pill(r, {12, 16, 24, 240});
            DrawRectangleRoundedLines(r, 0.04f, 6, {255, 255, 255, 70});
            float x = r.x + 18, y = r.y + 14;
            text("Диагностика", x, y, 20, WHITE, true); y += 30;
            auto line = [&](const std::string& s0, Color c) {
                std::string s1 = s0;
                while (s1.size() > 4 && MeasureTextEx(gFont, s1.c_str(), 14, 0).x > r.width - 36) {      // длинную строку обрезаем
                    size_t k = s1.size() - 1;
                    while (k > 0 && ((unsigned char)s1[k] & 0xC0) == 0x80) k--;                          // не резать букву UTF-8 пополам
                    s1.erase(k);
                }
                text(s1.c_str(), x, y, 14, c); y += 18;
            };
            const Color cInfo = {215, 225, 235, 255}, cWarn = {255, 190, 110, 255};
            line(std::string("Версия: ") + SHOPSIM_VERSION + (android ? " · Android" : " · ПК") + (plat::touch ? " · сенсорное управление" : ""), cInfo);
            line("Видеокарта: " + plat::logInfo(0), cInfo);
            line("OpenGL: " + plat::logInfo(1), cInfo);
            line("GLSL: " + plat::logInfo(2), cInfo);
            if (!plat::logInfo(3).empty()) line("Экран: " + plat::logInfo(3), cInfo);
            line(TextFormat("Кадр %d×%d · %d FPS · графика: %s · тени %s (%d) · детализация %.2f · текстуры до %d",
                 SW, SH, GetFPS(), GFX_NAMES[gfx], gShadows ? "вкл" : "выкл", gShadowSize, gDetail, gMaxTex > 0 ? gMaxTex : 2048), cInfo);
            line(TextFormat("Город: %d зданий, %d помещений · 3D-модели: %s · люди: %s",
                 (int)city.buildings.size(), (int)city.premises.size(), gModels ? "да" : "нет", gPeopleOk ? "да" : "нет"), cInfo);
            line(trafficOn ? TextFormat("Улицы: машин %d, прохожих %d, стоит во дворах %d", traffic::cars(), traffic::peds(), traffic::parked()) : "Улицы: движение выключено", cInfo);
            y += 6;
            const std::vector<std::string>& W = plat::logWarnings();
            if (W.empty()) line("Предупреждений нет.", {150, 235, 160, 255});
            else {
                line(TextFormat("Предупреждения (%d):", (int)W.size()), cWarn);
                for (size_t i = 0; i < W.size() && y < r.y + r.height - 76; i++) line(W[i], cWarn);
            }
            text("Если что-то выглядит не так — пришлите снимок этого окна.", x, r.y + r.height - 40, 14, {180, 195, 205, 255});
            DrawRectangleRounded(diagClose, 0.3f, 6, {60, 70, 86, 255});
            textCentered(touchUI ? "Скрыть" : "F3 · Скрыть", diagClose.x + diagClose.width / 2, diagClose.y + diagClose.height / 2, 16, WHITE, true);
            if (!touchUI && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), diagClose)) showDiag = false;
        }
        {
            static Vector3 adminHome = player; static float adminYaw = yaw; static bool adminSet = false;
            if (!adminSet && frame > 2 && !sw::zone(player.x, player.z) && !ber::zone(player.x, player.z) && !bj::zone(player.x, player.z) && !isl::zone(player.x, player.z) && !cq::zone(player.x, player.z)) { adminHome = player; adminYaw = yaw; adminSet = true; }
#include "admin.inc"
        }
        if (mode != MODE_MAP && !cursorLocked && !touchUI && !shotPath && !shop.pc && !shop.editor)
            textCentered("Нажми ЛКМ, чтобы осмотреться", SW / 2.0f, SH * 0.5f + 40.0f, 13, {255, 255, 255, 190});

        EndDrawing();

        if (testPause && frame == 3) wantPause = true;
        if (wantPause) {                    // шаг 5.8: пауза - меню поверх застывшего кадра
            wantPause = false;
            shop.save();
            hall::homeFlush();
            Image im = LoadImageFromScreen();
            Texture2D bt = LoadTextureFromImage(im);
            UnloadImage(im);
            int r = runMenu(1, 0, &bt);
            UnloadTexture(bt);
            applySettings(); gfxUser = true;
            if (r >= 2) quit = true;
            if (r == 3) break;
        }

        if (frame < 4 || frame % 4 == 0) memMark("frame done");
        gMemFrame++;
        frame++;
        if (verbose && frame % 40 == 0) { printf("T %.1f %s\n", GetTime(), shop.deliveryInfo().c_str()); fflush(stdout); }
        if (argDrive >= 0 && shotPath && frame >= shotFrames) { printf("DRIVE end %s\n", own::info().c_str()); fflush(stdout); }
        if (shotPath && frame >= shotFrames && getenv("SHOPSIM_WEARTEST")) {       // шаг 5.64: проверка следов времени (tools/regress.sh, weartest)
            extern int gGraffitiN, gWireN, gSkirtN, gTrackN, gKerbBandN;
            int cd[3]; traffic::dirtStats(cd);
            if (getenv("SHOPSIM_F9SIM")) {       // шаг 5.66: после «нажатий» F9 - что осталось включено
                const int sim = atoi(getenv("SHOPSIM_F9SIM"));
                const bool off = gOldLook && gFxBits() == 0 && gVolArg == 0 && !gPomOn && !gReliefOn && gWearK < 0.01f && gFilmArg == 0;
                const bool on = !gOldLook && gReliefOn && gWearK > 0.5f && gFilmArg != 0 && gVolArg != 0;
                printf("OLDTEST sim=%d old=%d fx=%d vol=%d pom=%d relief=%d wear=%.2f film=%d %s\n", sim, (int)gOldLook, gFxBits(), gVolArg, (int)gPomOn, (int)gReliefOn, gWearK, gFilmArg, (sim == 1 ? off : sim == 2 ? on : false) ? "PASS" : "FAIL");
            }
            const int uw = GetShaderLocation(gShader, "wear"), uf = gPostShader.id ? GetShaderLocation(gPostShader, "film") : -1;
            const bool ok = gGraffitiN > 100 && gWireN > 50 && gSkirtN > 1000 && gTrackN > 200 && gKerbBandN > 200 && cd[0] > 0 && cd[1] > 0 && cd[2] > 0 && uw >= 0 && uf >= 0 && gWearK > 0.5f;
            if (!getenv("SHOPSIM_F9SIM")) printf("WEARTEST graffiti=%d wires=%d strips=%d tracks=%d kerb=%d cars=%d/%d/%d wear=%d film=%d k=%.2f %s\n", gGraffitiN, gWireN, gSkirtN, gTrackN, gKerbBandN, cd[0], cd[1], cd[2], uw, uf, gWearK, ok ? "PASS" : "FAIL");
        }
        if (shotPath && frame >= shotFrames) {
                if (trafficOn && env::S.snow > 0.25f) printf("PLOWS %s dug=%.2f\n", traffic::plowInfo().c_str(), dugVol);
                printf("PERF ms=%.1f tris=%ld trees full=%d mid=%d flat=%d people=%d\n", GetFrameTime() * 1000.0f, mdl::trianglesLastFrame(), mdl::statFull, mdl::statMid, mdl::statImp, gPeople ? (int)gPeople->size() : 0);
                perfMark("ui"); perfPrint();
            Image im = LoadImageFromScreen();
            ExportImage(im, shotPath);
            UnloadImage(im);
            static std::string nextShot2;
            if (cqNextShot(player, yaw, pitch, shop.clockMin, nextShot2, shotPath)) { shotPath = nextShot2.c_str(); frame = std::max(0, shotFrames - 5); continue; }
            break;
        }
    }
    snd::close();
    shop.simClear(); shop.save(); hall::homeFlush();     // товар из корзин - обратно на полки, выручка и остатки - в сохранение
    CloseWindow();
    return 0;
}
