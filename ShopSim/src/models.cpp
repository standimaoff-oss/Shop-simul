// ShopSim - 3D-модели: загрузка .ssm, расстановка копий, отрисовка (instancing), дальние импосторы деревьев
#include "models.h"
#include "perf.h"
#include "city.h"
#include "plat.h"
#include "rlgl.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
#include <cmath>

namespace mdl {

enum { SF_ALPHA = 1, SF_TWOSIDED = 2, SF_FOLIAGE = 4, SF_EMISSIVE = 8, SF_GLASS = 16, SF_EVERGREEN = 32, SF_NIGHTWIN = 64, SF_ROOMS = 128 };
const int F_CQROOMS = 32768;      // шаг 5.70: за стеклом видны комнаты (маска комнат - texture1, атлас cq_rooms.png - texture2)
const int F_NIGHTWIN = 8192;       // шаг 5.20: бит режима шейдера: по маске (texture1) ночью светятся окна
const int F_EVERGREEN = 4096;      // бит режима шейдера: хвоя не желтеет и не облетает (шаг 5.12)

struct Part {
    Mesh mesh{};
    int mode = 0;       // флаги основного шейдера
    Material mat{}, depthMat{};
    int tris = 0;
};

struct Inst { float x, z, r; Matrix m; };

struct Def {
    std::string name;
    std::vector<Part> parts;
    BoundingBox bb{};
    float nearDist = 60;      // до этого расстояния - полная модель
    float farDist = 0;        // до этого - импостор (0 = нет импостора)
    float shadowDist = 30;    // полная модель в карте теней
    bool tree = false, evergreen = false;
    bool hidden = false;      // шаг 5.33: модель временно не рисуется (новогодняя ёлка стоит только зимой)
    bool building = false;    // шаг 5.20: дом - рисуется на всю дальность обзора, со своим оттенком стен
    float wearKind = 0, wearFlag = 0;      // шаг 5.64: следы времени на модели (вид и признак, см. uniform wear)
    Vector3 tint{1, 1, 1};
    int mid = -1;             // шаг 5.7: упрощённая модель для средней дистанции (номер в gDefs) и её дальность
    float midDist = 0;
    std::vector<Inst> inst;
    // импостор
    Mesh impMesh{};
    Material impMat{}, impDepthMat{};
    RenderTexture2D impRT{};
    bool hasImp = false;
    bool farAll = false;       // шаг 5.67: видна на всю дальность (здания Чунцина)
};

static std::vector<Def> gDefs;
static std::map<std::string, int> gIndex;
static std::map<std::string, Texture2D> gTexCache;
static std::map<std::string, Mesh> gMeshCache;        // шаг 5.34: перекрашенные копии одной модели (машины разных цветов) делят одну сетку
int maxTex = 0;
static Shader gSh, gShDepth;
static int gLocMode = -1, gLocAvg = -1, gLocDMode = -1;
static std::string gDir;
static long gTris = 0;
static std::vector<Matrix> gScratch, gScratch2, gScratch3;
int statFull = 0, statMid = 0, statImp = 0;

static Texture2D loadTexture(const std::string& file, bool alpha) {
    auto it = gTexCache.find(file);
    if (it != gTexCache.end()) return it->second;
    Image im = LoadImage((gDir + file).c_str());
    if (!im.data) im = GenImageColor(8, 8, {160, 160, 160, 255});
    if (maxTex > 0 && std::max(im.width, im.height) > maxTex) {          // шаг 5.34: предел размера текстур действует и на модели
        float k = (float)maxTex / (float)std::max(im.width, im.height);
        ImageResize(&im, std::max(1, (int)(im.width * k)), std::max(1, (int)(im.height * k)));
    }
    Texture2D t = LoadTextureFromImage(im);
    UnloadImage(im);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    if (!alpha) SetTextureFilter(t, TEXTURE_FILTER_ANISOTROPIC_4X);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    gTexCache[file] = t;
    return t;
}

#pragma pack(push, 1)
struct SsmVert { unsigned short p[3]; signed char n[3]; unsigned char pad; unsigned short t[2]; };
#pragma pack(pop)

// шаг 5.62: плотная запись SSM2 (tools/pack_ssm.py) - те же данные, но полосами и разностями, чтобы архив сжимал их лучше.
// Разворачивает один кусок обратно в вид SSM1: nv вершин по 14 байт, за ними ni индексов.
static void ssm2Unpack(const unsigned char* s, unsigned nv, unsigned ni, std::vector<unsigned char>& out) {
    out.assign((size_t)nv * sizeof(SsmVert) + (size_t)ni * 2, 0);
    SsmVert* v = (SsmVert*)out.data();
    auto u16 = [&](const unsigned char* lo, unsigned n, unsigned i) { return (unsigned short)(lo[i] | (lo[n + i] << 8)); };
    for (int c = 0; c < 3; c++) {
        const unsigned char* a = s + (size_t)c * 2 * nv;
        unsigned short acc = 0;
        for (unsigned i = 0; i < nv; i++) { acc = (unsigned short)(acc + u16(a, nv, i)); v[i].p[c] = acc; }
    }
    for (int c = 0; c < 3; c++) {
        const unsigned char* a = s + (size_t)(6 + c) * nv;
        unsigned char acc = 0;
        for (unsigned i = 0; i < nv; i++) { acc = (unsigned char)(acc + a[i]); v[i].n[c] = (signed char)acc; }
    }
    for (int c = 0; c < 2; c++) {
        const unsigned char* a = s + (size_t)(9 + c * 2) * nv;
        unsigned short acc = 0;
        for (unsigned i = 0; i < nv; i++) { acc = (unsigned short)(acc + u16(a, nv, i)); v[i].t[c] = acc; }
    }
    const unsigned char* a = s + (size_t)13 * nv;
    unsigned short* ix = (unsigned short*)(out.data() + (size_t)nv * sizeof(SsmVert));
    unsigned short acc = 0;
    for (unsigned i = 0; i < ni; i++) {
        const unsigned short z = u16(a, ni, i);
        acc = (unsigned short)(acc + (unsigned short)((z >> 1) ^ (unsigned short)(0 - (z & 1))));
        ix[i] = acc;
    }
}

static std::string gSkin;        // шаг 5.8: перекраска - текстура x.png заменяется на x__<skin>.png, если такая есть
static bool loadSsm(const std::string& name, Def& d) {
    int size = 0;
    unsigned char* data = LoadFileData((gDir + name + ".ssm").c_str(), &size);
    if (!data || size < 32 || (memcmp(data, "SSM1", 4) != 0 && memcmp(data, "SSM2", 4) != 0)) {
        if (data) UnloadFileData(data);
        return false;
    }
    const bool v2 = data[3] == '2';                                  // шаг 5.62: плотная запись
    const size_t vsz = v2 ? 13 : sizeof(SsmVert);
    std::vector<unsigned char> unp;
    const unsigned char* p = data + 4;
    const unsigned char* end = data + size;
    auto rd = [&](void* dst, size_t n) { if (p + n > end) return false; memcpy(dst, p, n); p += n; return true; };
    unsigned nparts = 0;
    float bb[6];
    rd(&nparts, 4); rd(bb, 24);
    d.name = name;
    d.bb = {{bb[0], bb[1], bb[2]}, {bb[3], bb[4], bb[5]}};
    for (unsigned k = 0; k < nparts; k++) {
        unsigned char nl = 0;
        if (!rd(&nl, 1)) break;
        std::string tex((const char*)p, nl); p += nl;
        unsigned flags = 0, nv = 0, ni = 0;
        float q[10];
        if (!rd(&flags, 4) || !rd(&nv, 4) || !rd(&ni, 4) || !rd(q, 40)) break;
        if (p + (size_t)nv * vsz + (size_t)ni * 2 > end) break;
        Part part;
        Mesh& m = part.mesh;
        std::string meshKey = name + "#" + std::to_string(k);
        auto mc = gMeshCache.find(meshKey);
        if (mc != gMeshCache.end()) { m = mc->second; p += (size_t)nv * vsz + (size_t)ni * 2; }
        else {
        m.vertexCount = (int)nv; m.triangleCount = (int)ni / 3;
        m.vertices = (float*)MemAlloc(nv * 3 * sizeof(float));
        m.normals = (float*)MemAlloc(nv * 3 * sizeof(float));
        m.texcoords = (float*)MemAlloc(nv * 2 * sizeof(float));
        m.indices = (unsigned short*)MemAlloc(ni * sizeof(unsigned short));
        if (v2) ssm2Unpack(p, nv, ni, unp);
        const SsmVert* v = (const SsmVert*)(v2 ? unp.data() : p);
        for (unsigned i = 0; i < nv; i++) {
            for (int c = 0; c < 3; c++) {
                m.vertices[i * 3 + c] = q[c] + (q[3 + c] - q[c]) * (v[i].p[c] / 65535.0f);
                m.normals[i * 3 + c] = v[i].n[c] / 127.0f;
            }
            m.texcoords[i * 2 + 0] = q[6] + (q[8] - q[6]) * (v[i].t[0] / 65535.0f);
            m.texcoords[i * 2 + 1] = q[7] + (q[9] - q[7]) * (v[i].t[1] / 65535.0f);
        }
        memcpy(m.indices, v2 ? unp.data() + (size_t)nv * sizeof(SsmVert) : p + (size_t)nv * sizeof(SsmVert), (size_t)ni * 2);
        p += (size_t)nv * vsz + (size_t)ni * 2;
        UploadMesh(&m, false);
        // индексы оставляем в памяти: raylib рисует по индексам только если mesh.indices != NULL
        MemFree(m.vertices); MemFree(m.normals); MemFree(m.texcoords);
        m.vertices = nullptr; m.normals = nullptr; m.texcoords = nullptr;
        gMeshCache[meshKey] = m;
        }
        part.tris = (int)ni / 3;
        int mode = 0;
        if (flags & SF_ALPHA) mode |= F_ALPHA;
        if (flags & SF_TWOSIDED) mode |= F_TWOSIDED;
        if (flags & SF_FOLIAGE) mode |= F_FOLIAGE;
        if (flags & SF_EVERGREEN) { mode |= F_EVERGREEN; d.evergreen = true; }
        if (flags & SF_EMISSIVE) mode |= F_UNLIT;
        part.mode = mode;
        if (!gSkin.empty()) {
            size_t dot = tex.rfind('.');
            std::string alt = tex.substr(0, dot) + "__" + gSkin + (dot == std::string::npos ? "" : tex.substr(dot));
            if (gTexCache.count(alt) || plat::exists(gDir + alt)) tex = alt;
        }
        Texture2D t = loadTexture(tex, (flags & SF_ALPHA) != 0);
        Texture2D maskT{};
        if (flags & (SF_NIGHTWIN | SF_ROOMS)) {     // маска окон (или комнат - шаг 5.70) лежит рядом: <текстура>_m.png
            std::string mf = tex.substr(0, tex.rfind('.')) + "_m.png";
            auto it = gTexCache.find(mf);
            if (it != gTexCache.end()) maskT = it->second;
            else {
                Image im = LoadImage((gDir + mf).c_str());
                if (im.data) {
                    maskT = LoadTextureFromImage(im); UnloadImage(im);
                    SetTextureFilter(maskT, TEXTURE_FILTER_BILINEAR); SetTextureWrap(maskT, TEXTURE_WRAP_REPEAT);
                }
                gTexCache[mf] = maskT;
            }
            if (maskT.id) part.mode |= (flags & SF_ROOMS) ? F_CQROOMS : F_NIGHTWIN;
        }
        Texture2D roomsT{};
        if ((part.mode & F_CQROOMS) != 0) {         // атлас комнат - один на все здания; предел размера текстур для него вдвое мягче (иначе комнаты - каша)
            auto it = gTexCache.find("cq_rooms.png");
            if (it != gTexCache.end()) roomsT = it->second;
            else {
                Image im = LoadImage((gDir + "cq_rooms.jpg").c_str());     // шаг 5.74: атлас комнат - JPEG (втрое легче) и отдельная маска прозрачности слоя мебели
                if (im.data) {
                    Image al = LoadImage((gDir + "cq_rooms_a.png").c_str());
                    if (al.data && al.width == im.width && al.height == im.height) { ImageFormat(&al, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE); ImageAlphaMask(&im, al); }
                    if (al.data) UnloadImage(al);
                }
                else im = LoadImage((gDir + "cq_rooms.png").c_str());        // прежний PNG с прозрачностью читается, если JPEG нет
                if (im.data) {
                    if (maxTex > 0 && std::max(im.width, im.height) > maxTex * 2) {
                        float k = (float)(maxTex * 2) / (float)std::max(im.width, im.height);
                        ImageResize(&im, std::max(1, (int)(im.width * k)), std::max(1, (int)(im.height * k)));
                    }
                    roomsT = LoadTextureFromImage(im); UnloadImage(im);
                    GenTextureMipmaps(&roomsT); SetTextureFilter(roomsT, TEXTURE_FILTER_TRILINEAR); SetTextureWrap(roomsT, TEXTURE_WRAP_CLAMP);
                }
                gTexCache["cq_rooms.png"] = roomsT;
            }
            if (!roomsT.id) part.mode &= ~F_CQROOMS;
        }
        part.mat = LoadMaterialDefault();
        part.mat.shader = gSh;
        part.mat.maps[MATERIAL_MAP_DIFFUSE].texture = t;
        part.depthMat = LoadMaterialDefault();
        if (maskT.id) part.mat.maps[MATERIAL_MAP_SPECULAR].texture = maskT;
        if (roomsT.id) part.mat.maps[MATERIAL_MAP_NORMAL].texture = roomsT;
        part.depthMat.shader = gShDepth;
        part.depthMat.maps[MATERIAL_MAP_DIFFUSE].texture = t;
        d.parts.push_back(part);
    }
    UnloadFileData(data);
    return !d.parts.empty();
}

bool init(const std::string& dir, Shader instShader, Shader instDepth) {
    gDir = dir;
    gSh = instShader; gShDepth = instDepth;
    gLocMode = GetShaderLocation(gSh, "mode");
    gLocAvg = GetShaderLocation(gSh, "avgLum");
    gLocDMode = GetShaderLocation(gShDepth, "mode");
    struct Cfg { const char* name; float nearD, farD, shadowD; bool tree; };
    static const Cfg cfg[] = {
        // шаг 5.9: берёза, липа, тополь, берёза-2, клён, рябина (tools/make_trees.py)
        // шаг 5.18: полная модель дерева до 80 м (было 26), упрощённая до 200 м (было 70) - вблизи и на средней дальности модели не меняются
        // шаг 5.33: деревья и кусты из набора Shapespark (tools/make_sketchfab.py): 400-650 треугольников на дерево,
        // поэтому полная модель видна до 190 м, а упрощённая больше не нужна
        {"tree_a", 190, 640, 36, true}, {"tree_b", 190, 640, 36, true}, {"tree_c", 190, 640, 36, true},
        {"tree_d", 190, 640, 36, true}, {"tree_e", 190, 640, 36, true}, {"tree_f", 190, 640, 32, true},
        {"tree_g", 190, 640, 36, true}, {"tree_h", 190, 640, 36, true}, {"tree_i", 190, 640, 36, true},
        {"palm_a", 170, 640, 36, true}, {"palm_b", 170, 640, 36, true}, {"palm_c", 170, 640, 36, true}, {"palm_d", 170, 640, 36, true},
        {"bamboo_a", 46, 420, 26, true}, {"bamboo_b", 46, 420, 26, true}, {"bamboo_c", 46, 420, 26, true}, {"bamboo_bush", 90, 300, 0, true},
        {"xmas_tree", 420, 0, 70, false},
        {"plant_clover_a", 0, 0, 0, false}, {"plant_clover_b", 0, 0, 0, false}, {"plant_tall", 0, 0, 0, false}, {"plant_tall_b", 0, 0, 0, false},
        {"plant_daisy", 0, 0, 0, false}, {"plant_daisy_b", 0, 0, 0, false},
        {"plant_leaf_a", 0, 0, 0, false}, {"plant_leaf_b", 0, 0, 0, false}, {"plant_leaf_c", 0, 0, 0, false}, {"plant_leaf_d", 0, 0, 0, false}, {"plant_leaf_e", 0, 0, 0, false},
        // шаг 5.12: ели - обыкновенная и голубая (tools/make_spruce.py)
        {"spruce", 80, 620, 34, true}, {"spruce_b", 80, 620, 34, true}, {"spruce_m", 0, 0, 0, true}, {"spruce_b_m", 0, 0, 0, true},
        {"bush_a", 150, 340, 0, true}, {"bush_b", 150, 340, 0, true}, {"bush_c", 150, 340, 0, true}, {"bush_d", 150, 340, 0, true}, {"bush_e", 150, 340, 0, true},
        {"lamp_park", 280, 0, 40, false}, {"bench", 190, 0, 30, false}, {"bench_wood", 190, 0, 30, false},
        {"bin", 150, 0, 24, false}, {"bin_rust", 150, 0, 24, false}, {"bin_street", 150, 0, 24, false},
        {"utility_box_a", 220, 0, 30, false}, {"utility_box_b", 220, 0, 30, false},
        {"lamp_street", 460, 0, 44, false}, {"hydrant", 140, 0, 20, false}, {"cone", 140, 0, 18, false}, {"barrier", 190, 0, 24, false},
        {"car_cover", 340, 0, 50, false}, {"planter", 180, 0, 26, false}, {"trashbag", 120, 0, 18, false},
    };
    int ok = 0;
    for (const Cfg& c : cfg) {
        Def d;
        if (!loadSsm(c.name, d)) { TraceLog(LOG_WARNING, "нет модели %s", c.name); continue; }
        d.nearDist = c.nearD; d.farDist = c.farD; d.shadowDist = c.shadowD; d.tree = c.tree;
        {   // шаг 5.64: следы времени
            const std::string n = c.name;
            if (n == "bench" || n == "bench_wood") { d.wearKind = 5; d.wearFlag = 1; }
            else if (n == "bin" || n == "bin_street" || n == "utility_box_a" || n == "utility_box_b" || n == "hydrant" || n == "barrier") { d.wearKind = 4; d.wearFlag = 0.7f; }
            else if (n == "lamp_park" || n == "lamp_street" || n == "planter") { d.wearKind = 7; }
        }
        gIndex[c.name] = (int)gDefs.size();
        gDefs.push_back(std::move(d));
        ok++;
        plat::tick();
    }
    // шаг 5.7: у деревьев три уровня - полная модель рядом, упрощённая до 58 м, дальше плоский заменитель
    for (const char* t : {"tree_a", "tree_b", "tree_c", "tree_d", "tree_e", "tree_f", "spruce", "spruce_b"}) {
        auto a = gIndex.find(t), b = gIndex.find(std::string(t) + "_m");
        if (a != gIndex.end() && b != gIndex.end()) { gDefs[a->second].mid = b->second; gDefs[a->second].midDist = 200; }

    }
    return ok > 0;
}

bool has(const char* name) { return gIndex.count(name) > 0; }
void setVisible(const char* name, bool on) { auto it = gIndex.find(name); if (it != gIndex.end()) gDefs[it->second].hidden = !on; }
int count() { int n = 0; for (auto& d : gDefs) n += (int)d.inst.size(); return n; }
long trianglesLastFrame() { return gTris; }

void add(const char* name, float x, float z, float ang, float scale, float yscale) {
    auto it = gIndex.find(name);
    if (it == gIndex.end()) return;
    if (name[0] == 't' && !strncmp(name, "tree_", 5) && name[5] >= 'a' && name[5] <= 'c' && !name[6]) {       // шаг 5.33: у трёх главных пород по две формы кроны
        unsigned h = (unsigned)(int)(x * 7.0f) * 73856093u ^ (unsigned)(int)(z * 7.0f) * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        if (h % 100 < 40) { static const char* ALT[3] = {"tree_g", "tree_h", "tree_i"}; auto jt = gIndex.find(ALT[name[5] - 'a']); if (jt != gIndex.end()) it = jt; }
    }
    Def& d = gDefs[it->second];
    Inst in;
    in.x = x; in.z = z;
    float ex = std::max(std::max(std::fabs(d.bb.min.x), std::fabs(d.bb.max.x)), std::max(std::fabs(d.bb.min.z), std::fabs(d.bb.max.z)));
    in.r = std::max(ex, d.bb.max.y * yscale) * scale * 1.2f;
    in.m = MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale * yscale, scale), MatrixRotateY(-ang)), MatrixTranslate(x, 0, z));
    {   // шаг 5.64: столбы, урны, гидранты и конусы стоят не идеально ровно: у каждого свой небольшой наклон (по месту)
        float tilt = 0;
        if (!strncmp(name, "lamp_", 5)) tilt = 1.3f; else if (!strncmp(name, "bin", 3) || !strcmp(name, "hydrant")) tilt = 3.0f;
        else if (!strcmp(name, "cone") || !strcmp(name, "barrier")) tilt = 4.0f; else if (!strncmp(name, "utility_box", 11)) tilt = 1.6f;
        if (tilt > 0) {
            unsigned h = (unsigned)(int)std::lround(x * 10.0f) * 73856093u ^ (unsigned)(int)std::lround(z * 10.0f) * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            const float tx = (((h & 1023) / 1023.0f) - 0.5f) * 2.0f * tilt * DEG2RAD, tz = ((((h >> 10) & 1023) / 1023.0f) - 0.5f) * 2.0f * tilt * DEG2RAD;
            in.m = MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale * yscale, scale), MatrixRotateY(-ang)), MatrixRotateXYZ({tx, 0, tz})), MatrixTranslate(x, 0, z));
        }
    }
    d.inst.push_back(in);
}

// шаг 5.33: модель на высоте (вывески на стенах)
void addAt(const char* name, float x, float y, float z, float ang, float scale, float yscale) {
    auto it = gIndex.find(name);
    if (it == gIndex.end()) return;
    Def& d = gDefs[it->second];
    Inst in;
    in.x = x; in.z = z;
    float ex = std::max(std::max(std::fabs(d.bb.min.x), std::fabs(d.bb.max.x)), std::max(std::fabs(d.bb.min.z), std::fabs(d.bb.max.z)));
    in.r = (std::max(ex, d.bb.max.y * yscale) * scale + y) * 1.2f;
    in.m = MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale * yscale, scale), MatrixRotateY(-ang)), MatrixTranslate(x, y, z));
    d.inst.push_back(in);
}

// шаг 5.67: здания и памятники Чунцина - по одной модели на здание, загрузка по имени при расстановке
bool addFar(const char* name, float x, float y, float z, float ang) {
    auto it = gIndex.find(name);
    if (it == gIndex.end()) {
        Def d;
        if (!loadSsm(name, d)) { TraceLog(LOG_WARNING, "нет модели %s", name); return false; }
        d.farAll = true; d.nearDist = 1.0e6f; d.farDist = 0; d.shadowDist = 700;
        gIndex[name] = (int)gDefs.size();
        gDefs.push_back(std::move(d));
    }
    addAt(name, x, y, z, ang, 1.0f, 1.0f);
    return true;
}
void limitFar(const char* name, float dist) {
    auto it = gIndex.find(name);
    if (it == gIndex.end()) return;
    Def& d = gDefs[(size_t)it->second]; d.farAll = false; d.nearDist = dist; d.shadowDist = std::min(d.shadowDist, dist * 0.5f);
}

// шаг 5.20: дома из готовых моделей. Один файл на число этажей, шесть оттенков стен; секция растягивается под дом.
void addBuilding(int levels, int variant, float x, float z, float ang, float sDepth, float sLen) {
    static const Vector3 TINTS[6] = {{1.0f, 1.0f, 1.0f}, {1.0f, 0.95f, 0.85f}, {0.90f, 0.93f, 0.97f}, {0.93f, 0.98f, 0.90f}, {0.82f, 0.82f, 0.81f}, {1.0f, 0.90f, 0.87f}};
    variant = ((variant % 6) + 6) % 6;
    std::string key = TextFormat("bld_%d#%d", levels, variant);
    auto it = gIndex.find(key);
    if (it == gIndex.end()) {
        Def d;
        if (!loadSsm(TextFormat("bld_%d", levels), d)) { TraceLog(LOG_WARNING, "нет модели bld_%d", levels); return; }
        d.building = true; d.tint = TINTS[variant];
        d.nearDist = 1.0e6f; d.farDist = 0; d.shadowDist = 1500;
        gIndex[key] = (int)gDefs.size();
        gDefs.push_back(std::move(d));
        it = gIndex.find(key);
    }
    Def& d = gDefs[it->second];
    const float c = std::cos(ang), s = std::sin(ang);
    const float depth = (d.bb.max.x - d.bb.min.x) * sDepth, len = (d.bb.max.z - d.bb.min.z) * sLen;
    Inst in;
    in.x = x - c * depth * 0.5f; in.z = z - s * depth * 0.5f;        // середина секции: по ней отсекается невидимое
    in.r = std::max(0.5f * std::hypot(depth, len) + 1.0f, d.bb.max.y) * 1.15f;
    in.m = MatrixMultiply(MatrixMultiply(MatrixScale(sDepth, 1.0f, sLen), MatrixRotateY(-ang)), MatrixTranslate(x, 0, z));
    d.inst.push_back(in);
}

// ------------------------------------------------------------------ импосторы
static const char* VS_IMP = SHOPSIM_GLSL_VS R"(
in vec3 vertexPosition; in vec2 vertexTexCoord; in vec3 vertexNormal;
uniform mat4 mvp;
out vec2 vUV; out vec3 vN;
void main() { vUV = vertexTexCoord; vN = vertexNormal; gl_Position = mvp * vec4(vertexPosition, 1.0); }
)";
static const char* FS_IMP = SHOPSIM_GLSL_FS R"(
in vec2 vUV; in vec3 vN;
uniform sampler2D texture0;
uniform int alphaTest;
out vec4 finalColor;
void main() {
    vec4 t = texture(texture0, vUV);
    if (alphaTest != 0 && t.a < 0.4) discard;
    float k = 0.80 + 0.20 * clamp(normalize(vN).y * 0.5 + 0.5, 0.0, 1.0);
    finalColor = vec4(t.rgb * k, 1.0);
}
)";

void finalize() {
    Shader sh = LoadShaderFromMemory(VS_IMP, FS_IMP);
    int locA = GetShaderLocation(sh, "alphaTest");
    const int S = impSize;          // шаг 5.47: на компьютере картинки дальних деревьев вдвое подробнее
    for (Def& d : gDefs) {
        if (d.farDist <= 0 || d.inst.empty()) continue;
        float hw = std::max(std::max(std::fabs(d.bb.min.x), std::fabs(d.bb.max.x)), std::max(std::fabs(d.bb.min.z), std::fabs(d.bb.max.z)));
        float H = d.bb.max.y;
        d.impRT = LoadRenderTexture(S * 3, S);
        BeginTextureMode(d.impRT);
        ClearBackground({70, 92, 48, 0});
        rlDrawRenderBatchActive();
        rlEnableDepthTest();
        rlDisableBackfaceCulling();
        rlDisableColorBlend();
        for (int view = 0; view < 3; view++) {      // спереди, сбоку, сверху
            rlViewport(view * S, 0, S, S);
            rlMatrixMode(RL_PROJECTION);
            rlPushMatrix();
            rlLoadIdentity();
            if (view < 2) rlOrtho(-hw, hw, 0, H, 0.1, hw * 2 + 60.0);
            else rlOrtho(-hw, hw, -hw, hw, 0.1, H + 60.0);
            rlMatrixMode(RL_MODELVIEW);
            rlLoadIdentity();
            Matrix vm;
            if (view == 0) vm = MatrixLookAt({0, 0, hw + 30}, {0, 0, 0}, {0, 1, 0});
            else if (view == 1) vm = MatrixLookAt({hw + 30, 0, 0}, {0, 0, 0}, {0, 1, 0});
            else vm = MatrixLookAt({0, H + 30, 0}, {0, 0, 0}, {0, 0, -1});
            rlMultMatrixf(MatrixToFloatV(vm).v);
            for (Part& p : d.parts) {
                Material m = p.mat;
                m.shader = sh;
                int a = (p.mode & F_ALPHA) ? 1 : 0;
                SetShaderValue(sh, locA, &a, SHADER_UNIFORM_INT);
                DrawMesh(p.mesh, m, MatrixIdentity());
            }
            rlDrawRenderBatchActive();
            rlMatrixMode(RL_PROJECTION);
            rlPopMatrix();
            rlMatrixMode(RL_MODELVIEW);
            rlLoadIdentity();
        }
        rlEnableColorBlend();
        rlEnableBackfaceCulling();
        rlDisableDepthTest();
        EndTextureMode();
        GenTextureMipmaps(&d.impRT.texture);
        SetTextureFilter(d.impRT.texture, TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(d.impRT.texture, TEXTURE_WRAP_CLAMP);
        // шаг 5.47: буфер глубины нужен был только для съёмки - освобождаем (остаётся одна цветная картинка)
        rlUnloadFramebuffer(d.impRT.id); d.impRT.id = 0; d.impRT.depth.id = 0;

        // два скрещённых вертикальных прямоугольника + горизонтальный (вид сверху, для дрона и плана)
        Mesh m = {};
        m.vertexCount = 12; m.triangleCount = 6;
        m.vertices = (float*)MemAlloc(12 * 3 * sizeof(float));
        m.normals = (float*)MemAlloc(12 * 3 * sizeof(float));
        m.texcoords = (float*)MemAlloc(12 * 2 * sizeof(float));
        m.indices = (unsigned short*)MemAlloc(18 * sizeof(unsigned short));
        const float e = 0.004f, T = 1.0f / 3.0f;
        float yt = H * 0.62f;
        float vx[12][5] = {
            {-hw, 0, 0, 0 + e, 0}, {hw, 0, 0, T - e, 0}, {hw, H, 0, T - e, 1}, {-hw, H, 0, 0 + e, 1},
            {0, 0, hw, T + e, 0}, {0, 0, -hw, 2 * T - e, 0}, {0, H, -hw, 2 * T - e, 1}, {0, H, hw, T + e, 1},
            {-hw, yt, hw, 2 * T + e, 0}, {hw, yt, hw, 1 - e, 0}, {hw, yt, -hw, 1 - e, 1}, {-hw, yt, -hw, 2 * T + e, 1},
        };
        for (int i = 0; i < 12; i++) {
            m.vertices[i * 3] = vx[i][0]; m.vertices[i * 3 + 1] = vx[i][1]; m.vertices[i * 3 + 2] = vx[i][2];
            m.normals[i * 3] = 0; m.normals[i * 3 + 1] = 1; m.normals[i * 3 + 2] = 0;
            m.texcoords[i * 2] = vx[i][3]; m.texcoords[i * 2 + 1] = vx[i][4];
        }
        unsigned short idx[18] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7, 8, 9, 10, 8, 10, 11};
        memcpy(m.indices, idx, sizeof(idx));
        UploadMesh(&m, false);
        d.impMesh = m;
        d.impMat = LoadMaterialDefault();
        d.impMat.shader = gSh;
        d.impMat.maps[MATERIAL_MAP_DIFFUSE].texture = d.impRT.texture;
        d.impDepthMat = LoadMaterialDefault();
        d.impDepthMat.shader = gShDepth;
        d.impDepthMat.maps[MATERIAL_MAP_DIFFUSE].texture = d.impRT.texture;
        d.hasImp = true;
    }
    UnloadShader(sh);
}

static bool sphereVisible(const Frustum& f, float x, float y, float z, float r) {
    for (int i = 0; i < 6; i++) {
        const Vector4& p = f.p[i];
        float l = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
        if (p.x * x + p.y * y + p.z * z + p.w < -r * l) return false;
    }
    return true;
}

int treeQ = 0, impSize = 256;
// шаг 5.64: следы времени на моделях: дома - как стены, скамейки - облупившаяся краска, урны и столбы - ржавчина, машины - пыль и грязь
float wearK = 0.0f; bool wearFlat = true;
static int gLocWear = -2;
static void setWear(float kind, float flag, float low) {
    if (gLocWear == -2) gLocWear = GetShaderLocation(gSh, "wear");
    if (gLocWear < 0) return;
    float w[4] = {kind, wearK, flag, low};
    SetShaderValue(gSh, gLocWear, w, SHADER_UNIFORM_VEC4);
}
void draw(Vector3 cam, const Frustum& fr, float detail) {
    gTris = 0;
    statFull = statMid = statImp = 0;
    float avg = 0.5f;
    SetShaderValue(gSh, gLocAvg, &avg, SHADER_UNIFORM_FLOAT);
    for (Def& d : gDefs) {
        if (d.inst.empty() || d.hidden) continue;
        gScratch.clear(); gScratch2.clear(); gScratch3.clear();
        float nd = d.nearDist * detail, fd = std::min(d.farDist, perf::viewFarNow);
        if (d.building || d.farAll) nd = std::min(1.0e6f, perf::viewFarNow + 70.0f);
        float md = d.mid >= 0 ? std::max(d.midDist * detail, nd) : 0;
        // шаг 5.47: деревья. ULTRA - полные модели до полукилометра, упрощённые кроны ещё дальше. В обычном режиме с высоты
        // (дрон, горы) упрощённые объёмные кроны рисуются под камерой и вокруг - сверху плоская картинка выглядит картонкой
        float hk = 1.0f;                // насколько высота камеры «отодвигает» дерево
        if (d.tree) {
            // шаг 5.49: ULTRA - предела нет: любое дерево на любом расстоянии рисуется полной моделью, как вблизи
            if (treeQ) { nd = std::min(1.0e6f, perf::viewFarNow); md = 0.0f; hk = 0.0f; }
            else if (cam.y > 25.0f && d.mid >= 0) { md = std::max(md, std::min(200.0f + cam.y * 1.2f, 420.0f)); hk = 0.5f; }
            fd = std::max(fd, std::min(perf::viewFarNow, treeQ ? 1.0e6f : fd));
        }
        // с высоты (дрон) полные модели не нужны так далеко
        float nd2 = nd * nd, fd2 = fd * fd, md2 = md * md;
        for (const Inst& in : d.inst) {
            float dx = in.x - cam.x, dz = in.z - cam.z, dy = cam.y;
            float d2 = dx * dx + dz * dz + dy * dy, d2m = dx * dx + dz * dz + dy * dy * hk * hk;
            if (treeQ && d.tree) d2 = d2m;
            if (d2 < nd2) {
                if (sphereVisible(fr, in.x, in.r * 0.5f, in.z, in.r)) gScratch.push_back(in.m);
            } else if (d2m < md2) {
                if (sphereVisible(fr, in.x, in.r * 0.5f, in.z, in.r)) gScratch3.push_back(in.m);
            } else if (d.hasImp && d2 < fd2) {
                if (sphereVisible(fr, in.x, in.r * 0.5f, in.z, in.r)) gScratch2.push_back(in.m);
            }
        }
        if (!gScratch.empty()) {
            static int locTint = -2;
            if (locTint == -2) locTint = GetShaderLocation(gSh, "matTint");
            if (d.building && locTint >= 0) SetShaderValue(gSh, locTint, &d.tint, SHADER_UNIFORM_VEC3);
            const float wkind = d.building ? 1.0f : d.wearKind;
            if (wkind > 0) setWear(wkind, d.wearFlag, wearFlat ? 1.0f : 0.0f);
            for (Part& p : d.parts) {
                SetShaderValue(gSh, gLocMode, &p.mode, SHADER_UNIFORM_INT);
                if (p.mode & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
                DrawMeshInstanced(p.mesh, p.mat, gScratch.data(), (int)gScratch.size());
                gTris += (long)p.tris * (long)gScratch.size();
            }
            if (d.building && locTint >= 0) { Vector3 one = {1, 1, 1}; SetShaderValue(gSh, locTint, &one, SHADER_UNIFORM_VEC3); }
            if (wkind > 0) setWear(0, 0, 0);
        }
        if (!gScratch3.empty()) {
            for (Part& p : gDefs[d.mid].parts) {
                SetShaderValue(gSh, gLocMode, &p.mode, SHADER_UNIFORM_INT);
                if (p.mode & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
                DrawMeshInstanced(p.mesh, p.mat, gScratch3.data(), (int)gScratch3.size());
                gTris += (long)p.tris * (long)gScratch3.size();
            }
        }
        if (!gScratch2.empty()) {
            int mode = F_ALPHA | F_TWOSIDED | F_FOLIAGE | (d.evergreen ? F_EVERGREEN : 0);
            SetShaderValue(gSh, gLocMode, &mode, SHADER_UNIFORM_INT);
            rlDisableBackfaceCulling();
            DrawMeshInstanced(d.impMesh, d.impMat, gScratch2.data(), (int)gScratch2.size());
            gTris += 6 * (long)gScratch2.size();
        }
        if (d.tree) { statFull += (int)gScratch.size(); statMid += (int)gScratch3.size(); statImp += (int)gScratch2.size(); }
    }
    rlEnableBackfaceCulling();
}


// ------------------------------------------------------------------ трава "крестиками"
// Карта газонов (1 клетка = 1 м): где трава, а где асфальт, дом или площадка. Пучки ставятся каждый кадр по сетке
// вокруг камеры (место, поворот и размер - из хэша клетки, поэтому трава "стоит на месте"), рисуются копиями.
static std::vector<unsigned char> gLawn;
static int gLawnW = 0, gLawnH = 0;
static float gLawnX = 0, gLawnZ = 0;
static Mesh gTuft[2];
static Material gTuftMat;
static bool gGrassOk = false;
static int gLocMatTint = -2;
static std::vector<Matrix> gTuftM[2];

// шаг 5.33: трава растёт не только в Самаре - у островов, Берлина и Пекина свои карты газонов
struct LawnMap { float x0, z0; int w, h, kind; std::vector<unsigned char> c;  std::vector<float> y; };
static std::vector<LawnMap> gZoneLawn;
static const LawnMap* gLawnCur = nullptr;      // карта той местности, где сейчас камера (nullptr - Самара)

static inline bool lawnAt(float x, float z) {
    if (gLawnCur) {
        int ix = (int)std::floor(x - gLawnCur->x0), iz = (int)std::floor(z - gLawnCur->z0);
        if (ix < 0 || iz < 0 || ix >= gLawnCur->w || iz >= gLawnCur->h) return false;
        return gLawnCur->c[(size_t)iz * gLawnCur->w + ix] != 0;
    }
    int ix = (int)std::floor(x - gLawnX), iz = (int)std::floor(z - gLawnZ);
    if (ix < 0 || iz < 0 || ix >= gLawnW || iz >= gLawnH) return false;
    return gLawn[(size_t)iz * gLawnW + ix] != 0;
}

void grassZoneMap(float x0, float z0, int w, int h, int kind, std::vector<unsigned char> cells) {
    if (w <= 2 || h <= 2 || (size_t)w * h != cells.size()) return;
    std::vector<unsigned char> er(cells.size(), 0);          // край газона - без пучков: трава не вылезает на бордюр
    for (int iz = 1; iz + 1 < h; iz++)
        for (int ix = 1; ix + 1 < w; ix++) {
            size_t k = (size_t)iz * w + ix;
            er[k] = cells[k] && cells[k - 1] && cells[k + 1] && cells[k - w] && cells[k + w];
        }
    for (LawnMap& m : gZoneLawn) if (m.x0 == x0 && m.z0 == z0 && m.w == w && m.h == h) { m.c.swap(er); m.kind = kind; return; }
    gZoneLawn.push_back({x0, z0, w, h, kind, std::move(er)});
}
// шаг 5.50: то же для местности с рельефом (Швейцария): ys - высота земли в середине каждой клетки
void grassZoneMapH(float x0, float z0, int w, int h, int kind, std::vector<unsigned char> cells, std::vector<float> ys) {
    if ((size_t)w * h != ys.size()) return;
    grassZoneMap(x0, z0, w, h, kind, std::move(cells));
    for (LawnMap& m : gZoneLawn) if (m.x0 == x0 && m.z0 == z0 && m.w == w && m.h == h) m.y = std::move(ys);
}
static inline float lawnY(float x, float z) {
    if (!gLawnCur || gLawnCur->y.empty()) return 0.0f;
    const LawnMap& m = *gLawnCur;
    const float fx = x - m.x0 - 0.5f, fz = z - m.z0 - 0.5f;
    const int ix = std::clamp((int)std::floor(fx), 0, m.w - 2), iz = std::clamp((int)std::floor(fz), 0, m.h - 2);
    const float tx = std::clamp(fx - ix, 0.0f, 1.0f), tz = std::clamp(fz - iz, 0.0f, 1.0f);
    const float* p = &m.y[(size_t)iz * m.w + ix];
    return (p[0] * (1 - tx) + p[1] * tx) * (1 - tz) + (p[m.w] * (1 - tx) + p[m.w + 1] * tx) * tz;
}
int grassZoneCount(float x, float z) {            // для проверок: сколько клеток травы в карте, накрывающей точку
    for (const LawnMap& m : gZoneLawn) if (x >= m.x0 && z >= m.z0 && x < m.x0 + m.w && z < m.z0 + m.h) { int n = 0; for (unsigned char v : m.c) n += v != 0; return n; }
    return -1;
}

bool (*grassSkip)(float x, float z) = nullptr;
void grassInit(const City& city) {
    gLawnX = std::floor(city.minx); gLawnZ = std::floor(city.minz);
    gLawnW = (int)std::ceil(city.maxx - gLawnX) + 1; gLawnH = (int)std::ceil(city.maxz - gLawnZ) + 1;
    if (gLawnW <= 0 || gLawnH <= 0 || (long)gLawnW * gLawnH > 40000000L) return;
    gLawn.assign((size_t)gLawnW * gLawnH, 1);       // шаг 5.26: трава растёт везде, где нет твёрдого покрытия, а не только на размеченных газонах
    auto cellRange = [&](float x0, float z0, float x1, float z1, int& ax, int& az, int& bx, int& bz) {
        ax = std::max(0, (int)std::floor(x0 - gLawnX)); az = std::max(0, (int)std::floor(z0 - gLawnZ));
        bx = std::min(gLawnW - 1, (int)std::floor(x1 - gLawnX)); bz = std::min(gLawnH - 1, (int)std::floor(z1 - gLawnZ));
    };
    auto fillPoly = [&](const Poly& p, unsigned char v) {
        if (p.rings.empty() || p.rings[0].size() < 3) return;
        float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
        for (const V2& q : p.rings[0]) { x0 = std::min(x0, q.x); z0 = std::min(z0, q.z); x1 = std::max(x1, q.x); z1 = std::max(z1, q.z); }
        int ax, az, bx, bz;
        cellRange(x0, z0, x1, z1, ax, az, bx, bz);
        std::vector<float> xs;
        for (int iz = az; iz <= bz; iz++) {             // построчная заливка
            float z = gLawnZ + iz + 0.5f;
            xs.clear();
            for (const auto& r : p.rings)
                for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
                    if ((r[i].z > z) != (r[j].z > z)) xs.push_back((r[j].x - r[i].x) * (z - r[i].z) / (r[j].z - r[i].z) + r[i].x);
            std::sort(xs.begin(), xs.end());
            for (size_t k = 0; k + 1 < xs.size(); k += 2) {
                int cx0 = std::max(ax, (int)std::ceil(xs[k] - gLawnX - 0.5f)), cx1 = std::min(bx, (int)std::floor(xs[k + 1] - gLawnX - 0.5f));
                for (int ix = cx0; ix <= cx1; ix++) gLawn[(size_t)iz * gLawnW + ix] = v;
            }
        }
    };
    auto stampSeg = [&](V2 a, V2 b, float r) {
        int ax, az, bx, bz;
        cellRange(std::min(a.x, b.x) - r, std::min(a.z, b.z) - r, std::max(a.x, b.x) + r, std::max(a.z, b.z) + r, ax, az, bx, bz);
        for (int iz = az; iz <= bz; iz++)
            for (int ix = ax; ix <= bx; ix++)
                if (distPointSeg(gLawnX + ix + 0.5f, gLawnZ + iz + 0.5f, a, b) < r) gLawn[(size_t)iz * gLawnW + ix] = 0;
    };
    for (const Area& a : city.areas) fillPoly(a.poly, (a.type >= 0 && a.type <= 2) ? 1 : 0);        // газоны, парки, дворы
    for (const Poly& rv : city.rivers) { fillPoly(rv, 0); if (!rv.rings.empty()) { const auto& r = rv.rings[0]; for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) if (city.inPlay(r[i].x, r[i].z, -80.0f)) stampSeg(r[j], r[i], 1.2f); } }      // шаг 5.35: на реке травы нет
    for (const Road& r : city.roads) {
        float hw = r.w * 0.5f + ((r.cls <= 2 && !r.dirt) ? 3.6f : r.cls >= 5 ? 0.35f : 0.6f);        // вдоль улиц ещё и тротуар
        for (size_t i = 0; i + 1 < r.pts.size(); i++) stampSeg(r.pts[i], r.pts[i + 1], hw);
    }
    for (const Building& b : city.buildings) {
        fillPoly(b.poly, 0);
        if (!b.poly.rings.empty()) {
            const auto& r = b.poly.rings[0];
            for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) stampSeg(r[j], r[i], 1.6f);       // отмостка
        }
    }
    for (const ParkRow& pr : city.parkRows) {
        V2 e0 = pr.o, e1 = {pr.o.x + pr.along.x * pr.bw * pr.n, pr.o.z + pr.along.z * pr.bw * pr.n};
        V2 m0 = {e0.x + pr.deep.x * pr.bd * 0.5f, e0.z + pr.deep.z * pr.bd * 0.5f}, m1 = {e1.x + pr.deep.x * pr.bd * 0.5f, e1.z + pr.deep.z * pr.bd * 0.5f};
        stampSeg(m0, m1, pr.bd * 0.5f + 0.5f);
    }
    for (const Obj& o : city.objs) {
        const std::string& t = o.type;
        if (t == "tree" || t == "spruce" || t == "bush" || t == "clothesline" || t == "carpet_bar" || t == "mushroom" || t == "zebra") continue;
        float r = (t == "entrance" || t == "busstop" || t == "shopdoor" || t == "containers") ? 3.5f : (t == "shell_garage" || t == "slide" || t == "car_cover") ? 3.2f :
                  t == "monument" ? 4.6f : t == "fountain" ? 4.2f : t == "gazebo" ? 3.4f : t == "stand" ? 3.4f : (t == "floodlight" || t == "hoop") ? 0.6f : (t == "sandbox" || t == "swing") ? 2.6f : (t == "carousel" || t == "seesaw") ? 2.0f : (t == "rocket" || t == "yard_table" || t == "goal" || t == "palisade" || t == "flowerbed") ? 1.6f :
                  (t == "lamp" || t == "lamp_yard" || t == "lamp_park" || t == "tlight" || t == "sign_cross" || t == "bollard" || t == "tyre_bed" || t == "bin" || t == "trashbag") ? 0.6f : 1.3f;
        stampSeg({o.x, o.z}, {o.x, o.z}, r);
    }
    for (const Fence& f : city.fences) for (size_t i = 0; i + 1 < f.pts.size(); i++) stampSeg(f.pts[i], f.pts[i + 1], 0.45f);
    for (const Premise& p : city.premises) {                     // киоски и павильоны стоят на своей площадке
        for (size_t i = 0, j = p.pts.size() - 1; i < p.pts.size(); j = i++) stampSeg(p.pts[j], p.pts[i], 1.3f);
        Poly pp; pp.rings.push_back(p.pts); fillPoly(pp, 0);
    }
    if (city.hasBank) stampSeg(city.bankPt(-13.5f, 2.6f), city.bankPt(13.5f, 2.6f), 3.2f);          // площадка перед банком
    if (city.hasAir)                                             // шаг 5.27: на асфальте и бетоне аэропорта трава не растёт
        for (int iz = 0; iz < gLawnH; iz++) for (int ix = 0; ix < gLawnW; ix++) {
            size_t k = (size_t)iz * gLawnW + ix;
            if (gLawn[k] && city.airPaved(gLawnX + ix + 0.5f, gLawnZ + iz + 0.5f)) gLawn[k] = 0;
        }
    for (const City::Station& st : city.stations)                 // шаг 5.12: на площадках станций трава не растёт
        stampSeg({st.o.x - st.n.x, st.o.z - st.n.z}, {st.o.x + st.n.x * 11.5f, st.o.z + st.n.z * 11.5f}, 11.5f);
    for (const Premise& p : city.premises) stampSeg(p.door, {p.door.x + p.n.x * 4.0f, p.door.z + p.n.z * 4.0f}, 2.5f);
    // край газона оставляем без пучков: иначе трава вылезает на бордюр
    std::vector<unsigned char> er(gLawn.size(), 0);
    for (int iz = 1; iz + 1 < gLawnH; iz++)
        for (int ix = 1; ix + 1 < gLawnW; ix++) {
            size_t k = (size_t)iz * gLawnW + ix;
            er[k] = gLawn[k] && gLawn[k - 1] && gLawn[k + 1] && gLawn[k - gLawnW] && gLawn[k + gLawnW];
        }
    gLawn.swap(er);
    if (const char* dump = std::getenv("SHOPSIM_LAWNDUMP")) {       // отладка: карта газонов картинкой
        Image im = GenImageColor(gLawnW, gLawnH, BLACK);
        for (int iz = 0; iz < gLawnH; iz++) for (int ix = 0; ix < gLawnW; ix++) if (gLawn[(size_t)iz * gLawnW + ix]) ImageDrawPixel(&im, ix, iz, GREEN);
        ExportImage(im, dump); UnloadImage(im);
        printf("LAWN origin %.0f %.0f size %d %d\n", gLawnX, gLawnZ, gLawnW, gLawnH);
    }

    for (int v = 0; v < 2; v++) {       // 0 - трава, 1 - с цветами (правая половина текстуры)
        Mesh m = {};
        m.vertexCount = 8; m.triangleCount = 4;
        m.vertices = (float*)MemAlloc(8 * 3 * sizeof(float));
        m.normals = (float*)MemAlloc(8 * 3 * sizeof(float));
        m.texcoords = (float*)MemAlloc(8 * 2 * sizeof(float));
        m.indices = (unsigned short*)MemAlloc(12 * sizeof(unsigned short));
        const float w = 0.5f, h = 0.5f, u0 = v * 0.5f + 0.004f, u1 = v * 0.5f + 0.496f;
        float vx[8][5] = {
            {-w, 0, 0, u0, 1}, {w, 0, 0, u1, 1}, {w, h, 0, u1, 0.01f}, {-w, h, 0, u0, 0.01f},
            {0, 0, -w, u0, 1}, {0, 0, w, u1, 1}, {0, h, w, u1, 0.01f}, {0, h, -w, u0, 0.01f},
        };
        for (int i = 0; i < 8; i++) {
            m.vertices[i * 3] = vx[i][0]; m.vertices[i * 3 + 1] = vx[i][1]; m.vertices[i * 3 + 2] = vx[i][2];
            m.normals[i * 3] = 0; m.normals[i * 3 + 1] = 1; m.normals[i * 3 + 2] = 0;       // светится как земля под ним
            m.texcoords[i * 2] = vx[i][3]; m.texcoords[i * 2 + 1] = vx[i][4];
        }
        unsigned short idx[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
        memcpy(m.indices, idx, sizeof(idx));
        UploadMesh(&m, false);
        gTuft[v] = m;
    }
    Texture2D t = loadTexture("grass_tuft.png", true);
    SetTextureWrap(t, TEXTURE_WRAP_CLAMP);
    gTuftMat = LoadMaterialDefault();
    gTuftMat.shader = gSh;
    gTuftMat.maps[MATERIAL_MAP_DIFFUSE].texture = t;
    gGrassOk = plat::exists(gDir + "grass_tuft.png");
}

// шаг 5.33: мелкие растения на газонах (клевер, ромашки, высокая трава, лопухи) - модели из tools/make_sketchfab.py
struct PlantKind { const char* name; float wTemp, wTrop, smin, smax; int def; std::vector<Matrix> m; };
static PlantKind gPlants[] = {
    {"plant_clover_a", 3.0f, 0.6f, 0.7f, 1.3f, -1, {}}, {"plant_clover_b", 3.0f, 0.6f, 0.7f, 1.3f, -1, {}},
    {"plant_tall", 3.0f, 2.0f, 0.7f, 1.35f, -1, {}}, {"plant_tall_b", 3.0f, 2.0f, 0.7f, 1.35f, -1, {}},
    {"plant_daisy", 2.2f, 0.3f, 0.8f, 1.25f, -1, {}}, {"plant_daisy_b", 2.2f, 0.3f, 0.7f, 1.2f, -1, {}},
    {"plant_leaf_a", 1.0f, 2.2f, 0.75f, 1.25f, -1, {}}, {"plant_leaf_b", 0.6f, 3.0f, 0.7f, 1.3f, -1, {}}, {"plant_leaf_c", 0.6f, 3.0f, 0.7f, 1.3f, -1, {}},
    {"plant_leaf_d", 0.5f, 3.0f, 0.7f, 1.3f, -1, {}}, {"plant_leaf_e", 0.8f, 2.0f, 0.75f, 1.25f, -1, {}},
};
static bool gPlantsReady = false;
int statTufts = 0, statPlants = 0;

void drawGrass(Vector3 cam, const Frustum& fr, float detail, float amount, Vector3 tint) {
    statTufts = statPlants = 0;
    if (!gGrassOk || amount <= 0.02f || cam.y > 90.0f) return;
    gLawnCur = nullptr;
    for (const LawnMap& m : gZoneLawn) if (cam.x > m.x0 - 200 && cam.z > m.z0 - 200 && cam.x < m.x0 + m.w + 200 && cam.z < m.z0 + m.h + 200) { gLawnCur = &m; break; }
    const bool trop = gLawnCur && gLawnCur->kind == 1;
    const bool alp = gLawnCur && gLawnCur->kind == 2;      // шаг 5.50: альпийский луг - цветов больше, земля с рельефом
    cam.y -= lawnY(cam.x, cam.z);                           // дальше cam.y - высота камеры над землёй
    // шаг 5.26: трава гуще; на слабых настройках (телефон) - небольшой круг вокруг игрока и пучки пореже, зато она есть
    // шаг 5.33: трава выше, а за ближним кругом - второй, дальний: редкие широкие пучки до 150 м, газон не "лысеет" в сорока шагах
    const float R = std::clamp(44.0f * detail, 15.0f, 62.0f), cell = detail < 0.45f ? 0.72f : 0.5f;
    const float RF = detail < 0.45f ? 0.0f : std::clamp(135.0f * detail, 0.0f, 150.0f) * std::clamp(1.0f - (cam.y - 6.0f) / 16.0f, 0.0f, 1.0f);    // с высоты дальние пучки выглядят палочками - убираем
    gTuftM[0].clear(); gTuftM[1].clear();
    int cx = (int)std::floor(cam.x / cell), cz = (int)std::floor(cam.z / cell), n = (int)(R / cell) + 1;
    float R2 = R * R;
    for (int dz = -n; dz <= n; dz++)
        for (int dx = -n; dx <= n; dx++) {
            int gx = cx + dx, gz = cz + dz;
            unsigned h = (unsigned)gx * 73856093u ^ (unsigned)gz * 19349663u;
            h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;       // шаг 5.26: хорошее перемешивание - без полос
            float jx = (h & 1023) / 1023.0f, jz = ((h >> 10) & 1023) / 1023.0f;
            float x = (gx + jx) * cell, z = (gz + jz) * cell;
            float ex = x - cam.x, ez = z - cam.z, d2 = ex * ex + ez * ez + cam.y * cam.y;
            if (d2 > R2) continue;
            if (!lawnAt(x, z)) continue;
            if (grassSkip && grassSkip(x, z)) continue;
            const float gy = lawnY(x, z);
            float dist = std::sqrt(d2);
            // дальше от камеры пучки реже, но крупнее - без резкой границы
            float keep = dist < R * 0.4f ? 1.0f : 1.0f - 0.66f * (dist - R * 0.4f) / (R * 0.6f);
            {   // поляны: где-то трава гуще и выше, где-то выстрижена почти под ноль
                int px = (int)std::floor(x / 5.0f), pz = (int)std::floor(z / 5.0f);
                unsigned ph = (unsigned)px * 2654435761u ^ (unsigned)pz * 40503u; ph ^= ph >> 15; ph *= 0x2c1b3c6du; ph ^= ph >> 12;
                keep *= 0.66f + 0.34f * ((ph & 255) / 255.0f);
            }
            float hk = ((h >> 20) & 255) / 255.0f;
            if (hk > keep) continue;
            if (!sphereVisible(fr, x, gy + 0.3f, z, 1.1f)) continue;
            float fade = RF > R ? 1.0f : std::min(1.0f, (R - dist) / (R * 0.22f));
            float sz = (0.6f + 0.55f * ((h >> 4) & 63) / 63.0f) * (1.0f + 0.5f * (1.0f - keep)) * (cell > 0.6f ? 1.25f : 1.0f);
            if (((h >> 14) & 31) == 0) sz *= 1.6f;                // изредка - высокий бурьян
            float hy = sz * (0.78f + 0.62f * jz) * fade * amount;
            float ang = jx * 6.2831853f, c = std::cos(ang) * sz, s = std::sin(ang) * sz;
            Matrix m = {c, 0, s, x, 0, hy, 0, gy, -s, 0, c, z, 0, 0, 0, 1};
            gTuftM[((h >> 28) & 15) < (alp ? 3u : 1u) ? 1 : 0].push_back(m);
        }
    if (RF > R + 10.0f) {                 // дальний круг
        const float cf = 1.7f, in0 = R * 0.72f, RF2 = RF * RF;
        int fx = (int)std::floor(cam.x / cf), fz = (int)std::floor(cam.z / cf), fn = (int)(RF / cf) + 1;
        for (int dz = -fn; dz <= fn; dz++)
            for (int dx = -fn; dx <= fn; dx++) {
                int gx = fx + dx, gz = fz + dz;
                float ax = (gx + 0.5f) * cf - cam.x, az = (gz + 0.5f) * cf - cam.z, a2 = ax * ax + az * az + cam.y * cam.y;
                if (a2 > RF2 || a2 < in0 * in0 * 0.8f) continue;
                unsigned h = (unsigned)gx * 2246822519u ^ (unsigned)gz * 3266489917u;
                h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
                float jx = (h & 1023) / 1023.0f, jz = ((h >> 10) & 1023) / 1023.0f;
                float x = (gx + jx) * cf, z = (gz + jz) * cf;
                if (!lawnAt(x, z) || !lawnAt(x - 1.0f, z) || !lawnAt(x + 1.0f, z) || !lawnAt(x, z - 1.0f) || !lawnAt(x, z + 1.0f)) continue;
                if (grassSkip && grassSkip(x, z)) continue;
                const float gy = lawnY(x, z);
                float ex = x - cam.x, ez = z - cam.z, dist = std::sqrt(ex * ex + ez * ez + cam.y * cam.y);
                if (dist < in0 || dist > RF) continue;
                float keep = 1.0f - 0.55f * (dist - in0) / (RF - in0);
                if (((h >> 20) & 255) / 255.0f > keep) continue;
                if (!sphereVisible(fr, x, gy + 0.3f, z, 2.0f)) continue;
                float fade = std::min(1.0f, (dist - in0) / (R * 0.26f)) * std::min(1.0f, (RF - dist) / (RF * 0.2f));
                float sz = 2.1f + 1.3f * ((h >> 4) & 63) / 63.0f;
                float hy = (1.05f + 0.75f * jz) * fade * amount;
                float ang = jx * 6.2831853f, c = std::cos(ang) * sz, s = std::sin(ang) * sz;
                Matrix m = {c, 0, s, x, 0, hy, 0, gy, -s, 0, c, z, 0, 0, 0, 1};
                gTuftM[0].push_back(m);
            }
    }
    // растения: сетка 2,6 м, растут пятнами (где клевер, где ромашки, где лопухи), на островах - больше широких листьев
    if (!gPlantsReady) { gPlantsReady = true; for (PlantKind& k : gPlants) { auto it = gIndex.find(k.name); k.def = it == gIndex.end() ? -1 : it->second; } }
    const float RP = std::clamp(80.0f * detail, 14.0f, 95.0f), cp = 2.6f;
    float wsum = 0;
    for (PlantKind& k : gPlants) { k.m.clear(); if (k.def >= 0) wsum += trop ? k.wTrop : k.wTemp; }
    if (wsum > 0 && amount > 0.3f) {
        const int NK = (int)(sizeof(gPlants) / sizeof(gPlants[0]));
        int px0 = (int)std::floor(cam.x / cp), pz0 = (int)std::floor(cam.z / cp), pn = (int)(RP / cp) + 1;
        for (int dz = -pn; dz <= pn; dz++)
            for (int dx = -pn; dx <= pn; dx++) {
                int gx = px0 + dx, gz = pz0 + dz;
                unsigned h = (unsigned)gx * 3266489917u ^ (unsigned)gz * 668265263u;
                h ^= h >> 15; h *= 0x85ebca6bu; h ^= h >> 13; h *= 0xc2b2ae35u; h ^= h >> 16;
                int qx = (int)std::floor(gx * cp / 11.0f), qz = (int)std::floor(gz * cp / 11.0f);            // пятно 11 x 11 м
                unsigned ph = (unsigned)qx * 374761393u ^ (unsigned)qz * 1274126177u; ph ^= ph >> 13; ph *= 0x5bd1e995u; ph ^= ph >> 15;
                float dens = (ph & 255) / 255.0f;
                float chance = dens > 0.62f ? 0.62f : dens > 0.3f ? 0.2f : 0.05f;
                if (trop) chance = std::min(0.8f, chance * 1.5f);
                if (alp) chance = std::min(0.8f, chance * 1.8f);          // альпийский луг: кустиков и цветов больше
                if ((h & 1023) / 1023.0f > chance) continue;
                float jx = ((h >> 10) & 1023) / 1023.0f, jz = ((h >> 20) & 1023) / 1023.0f;
                float x = (gx + jx) * cp, z = (gz + jz) * cp;
                float ex = x - cam.x, ez = z - cam.z, d2 = ex * ex + ez * ez + cam.y * cam.y;
                if (d2 > RP * RP) continue;
                if (!lawnAt(x, z) || !lawnAt(x - 0.8f, z) || !lawnAt(x + 0.8f, z) || !lawnAt(x, z - 0.8f) || !lawnAt(x, z + 0.8f)) continue;
                if (grassSkip && grassSkip(x, z)) continue;      // шаг 5.63: высокие травы тоже не растут в гараже и на площадке под машину
                const float gy = lawnY(x, z);
                if (!sphereVisible(fr, x, gy + 0.5f, z, 2.0f)) continue;
                unsigned hs = h * 2654435761u; hs ^= hs >> 15;
                // в пятне преобладает один вид
                int kind = -1;
                float pick = (((hs >> 4) & 255) < 165 ? ((ph >> 8) & 1023) : (hs >> 12 & 1023)) / 1023.0f * wsum;
                for (int i = 0; i < NK; i++) { if (gPlants[i].def < 0) continue; float w = trop ? gPlants[i].wTrop : gPlants[i].wTemp; kind = i; if (pick < w) break; pick -= w; }
                if (kind < 0) continue;
                PlantKind& k = gPlants[kind];
                float dist = std::sqrt(d2), fade = std::min(1.0f, (RP - dist) / (RP * 0.2f));
                float sc = (k.smin + (k.smax - k.smin) * ((hs >> 22) & 255) / 255.0f), sy = sc * fade * std::min(1.0f, amount * 1.2f);
                float ang = jz * 6.2831853f, c = std::cos(ang) * sc, s = std::sin(ang) * sc;
                Matrix m = {c, 0, s, x, 0, sy, 0, gy, -s, 0, c, z, 0, 0, 0, 1};
                k.m.push_back(m);
            }
    }
    if (std::getenv("SHOPSIM_GRASSDBG")) { static int once = 0; if (once++ < 3) { int np = 0; for (PlantKind& k : gPlants) np += (int)k.m.size(); printf("GRASSDBG tufts=%d+%d plants=%d R=%.1f RF=%.1f zone=%d cam=%.1f %.1f lawnAt=%d\n", (int)gTuftM[0].size(), (int)gTuftM[1].size(), np, R, RF, gLawnCur ? gLawnCur->kind + 1 : 0, cam.x, cam.z, (int)lawnAt(cam.x, cam.z)); } }
    if (gLocMatTint == -2) gLocMatTint = GetShaderLocation(gSh, "matTint");
    float tv[3] = {tint.x, tint.y, tint.z}, one[3] = {1, 1, 1};
    rlDisableBackfaceCulling();
    if (!gTuftM[0].empty() || !gTuftM[1].empty()) {
        int mode = F_ALPHA;                 // пластины видны с обеих сторон, но нормаль не переворачиваем: свет как у газона
        SetShaderValue(gSh, gLocMode, &mode, SHADER_UNIFORM_INT);
        if (gLocMatTint >= 0) SetShaderValue(gSh, gLocMatTint, tv, SHADER_UNIFORM_VEC3);
        for (int v = 0; v < 2; v++) {
            if (gTuftM[v].empty()) continue;
            DrawMeshInstanced(gTuft[v], gTuftMat, gTuftM[v].data(), (int)gTuftM[v].size());
            gTris += 4L * (long)gTuftM[v].size();
            statTufts += (int)gTuftM[v].size();
        }
    }
    // растения подкрашиваются вполсилы: в засуху и осенью желтеют вместе с газоном, но не сливаются с ним
    float tp[3] = {0.5f + 0.5f * tint.x, 0.5f + 0.5f * tint.y, 0.5f + 0.5f * tint.z};
    if (gLocMatTint >= 0) SetShaderValue(gSh, gLocMatTint, tp, SHADER_UNIFORM_VEC3);
    for (PlantKind& k : gPlants) {
        if (k.m.empty() || k.def < 0) continue;
        for (Part& p : gDefs[k.def].parts) {
            SetShaderValue(gSh, gLocMode, &p.mode, SHADER_UNIFORM_INT);
            DrawMeshInstanced(p.mesh, p.mat, k.m.data(), (int)k.m.size());
            gTris += (long)p.tris * (long)k.m.size();
        }
        statPlants += (int)k.m.size();
    }
    if (gLocMatTint >= 0) SetShaderValue(gSh, gLocMatTint, one, SHADER_UNIFORM_VEC3);
    rlEnableBackfaceCulling();
}

static void shadowDynOut();
void drawShadow(Vector3 focus, float extent, Vector3 cam) {
    float lim = extent * 1.45f;
    for (Def& d : gDefs) {
        if (d.inst.empty() || d.hidden) continue;
        gScratch.clear(); gScratch2.clear(); gScratch3.clear();
        const float sk = perf::T.modelShadowK;
        float sd2 = d.shadowDist * d.shadowDist * sk * sk;
        float ms2 = d.mid >= 0 ? 95.0f * 95.0f * sk * sk : 0;       // тень от упрощённой модели: издалека разницы не видно
        for (const Inst& in : d.inst) {
            if (std::fabs(in.x - focus.x) > lim || std::fabs(in.z - focus.z) > lim) continue;
            float dx = in.x - cam.x, dz = in.z - cam.z, dy = cam.y;
            float d2 = dx * dx + dz * dz + dy * dy;
            if (d2 < sd2) gScratch.push_back(in.m);
            else if (d2 < ms2) gScratch3.push_back(in.m);
            else if (d.hasImp && d.farDist > 300) gScratch2.push_back(in.m);
        }
        if (!gScratch3.empty()) {
            for (Part& p : gDefs[d.mid].parts) {
                int a = p.mode & F_ALPHA;
                SetShaderValue(gShDepth, gLocDMode, &a, SHADER_UNIFORM_INT);
                if (p.mode & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
                DrawMeshInstanced(p.mesh, p.depthMat, gScratch3.data(), (int)gScratch3.size());
            }
        }
        if (!gScratch.empty()) {
            for (Part& p : d.parts) {
                if (p.mode & F_UNLIT) continue;
                int a = p.mode & F_ALPHA;
                SetShaderValue(gShDepth, gLocDMode, &a, SHADER_UNIFORM_INT);
                if (p.mode & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
                DrawMeshInstanced(p.mesh, p.depthMat, gScratch.data(), (int)gScratch.size());
            }
        }
        if (!gScratch2.empty()) {
            int a = 1;
            SetShaderValue(gShDepth, gLocDMode, &a, SHADER_UNIFORM_INT);
            rlDisableBackfaceCulling();
            DrawMeshInstanced(d.impMesh, d.impDepthMat, gScratch2.data(), (int)gScratch2.size());
        }
    }
    shadowDynOut();
    rlEnableBackfaceCulling();
}

// ------------------------------------------------------------------ предметы в помещении
struct ItemModel {
    Def d;
    Def lod;                  // упрощённая копия для показа издалека (есть не у всех)
    bool hasLod = false;
    std::vector<Matrix> inst;
    std::vector<Matrix> instOut;      // копии на улице
    std::vector<unsigned char> instOutB;      // шаг 5.65: у каждой копии машины своя степень грязи (0 чистая, 1 обычная, 2 грязная)
    int shadowProxy = -1;             // чья сетка рисуется в карту теней (-1 своя, -2 без тени)
    float dirt = 0;                   // шаг 5.64: насколько машина грязная (0 - не машина); меньше нуля - колесо (грязь ровным слоем)
    RenderTexture2D thumb{};
    bool hasThumb = false;
};
static std::vector<ItemModel*> gItems;
static std::map<std::string, int> gItemIndex;
static struct { int id = -1; Matrix m; Color tint; float k = 0; } gGhost;
static int gLocTint = -2;
static Shader gThumbSh{};
static bool gThumbShOk = false;

// тени от предметов на улице (грузовик, коробки в кузове)
static void shadowDynOut() {
    for (ItemModel* im : gItems) {
        if (im->instOut.empty() || im->shadowProxy == -2) continue;
        Def& sd = im->shadowProxy >= 0 && im->shadowProxy < (int)gItems.size() ? gItems[im->shadowProxy]->d : im->d;
        for (Part& p : sd.parts) {
            if (p.mode & F_UNLIT) continue;
            int a = p.mode & F_ALPHA;
            SetShaderValue(gShDepth, gLocDMode, &a, SHADER_UNIFORM_INT);
            rlDisableBackfaceCulling();
            DrawMeshInstanced(p.mesh, p.depthMat, im->instOut.data(), (int)im->instOut.size());
        }
    }
}

int item(const char* name) {
    auto it = gItemIndex.find(name);
    if (it != gItemIndex.end()) return it->second;
    int id = -1;
    if (gSh.id) {
        ItemModel* im = new ItemModel();
        std::string full = name, base = full;
        size_t at = full.find('@');
        gSkin.clear();
        if (at != std::string::npos) { base = full.substr(0, at); gSkin = full.substr(at + 1); }
        bool ok = loadSsm(base, im->d);
        gSkin.clear();
        if (ok) {
            id = (int)gItems.size();
            if (plat::exists(gDir + name + "_lod.ssm")) im->hasLod = loadSsm(std::string(name) + "_lod", im->lod);
            gItems.push_back(im);
        }
        else { delete im; TraceLog(LOG_WARNING, "нет модели предмета %s", name); }
    }
    gItemIndex[name] = id;
    return id;
}

void dynBegin() {
    for (ItemModel* im : gItems) { im->inst.clear(); im->instOut.clear(); im->instOutB.clear(); }
    gGhost.id = -1;
}

void dynAdd(int id, const Matrix& m) {
    if (id >= 0 && id < (int)gItems.size()) gItems[id]->inst.push_back(m);
}

void dynAddOut(int id, const Matrix& m, int dirtB) {
    if (id >= 0 && id < (int)gItems.size()) { gItems[id]->instOut.push_back(m); gItems[id]->instOutB.push_back((unsigned char)dirtB); }
}

void setDirt(int id, float k) { if (id >= 0 && id < (int)gItems.size()) gItems[id]->dirt = k; }
void setShadowProxy(int id, int proxy) { if (id >= 0 && id < (int)gItems.size()) gItems[id]->shadowProxy = proxy; }

void dynGhost(int id, const Matrix& m, Color tint, float k) {
    gGhost.id = id; gGhost.m = m; gGhost.tint = tint; gGhost.k = k;
}

static void drawItemParts(Def& d, const Matrix* mats, int n, bool outdoor = false) {
    for (Part& p : d.parts) {
        int mode = outdoor ? p.mode : (p.mode | F_INTERIOR);
        SetShaderValue(gSh, gLocMode, &mode, SHADER_UNIFORM_INT);
        if (p.mode & F_TWOSIDED) rlDisableBackfaceCulling(); else rlEnableBackfaceCulling();
        DrawMeshInstanced(p.mesh, p.mat, mats, n);
        gTris += (long)p.tris * n;
    }
}

void drawDyn(Vector3 cam, const Frustum& fr, float detail) {
    if (!gSh.id) return;
    float gLodDist = 22.0f * detail;          // шаг 5.18: было 5.5 м
    if (gLocTint == -2) gLocTint = GetShaderLocation(gSh, "tint");
    float avg = 0.5f;
    SetShaderValue(gSh, gLocAvg, &avg, SHADER_UNIFORM_FLOAT);
    float zero[4] = {0, 0, 0, 0};
    SetShaderValue(gSh, gLocTint, zero, SHADER_UNIFORM_VEC4);
    for (ItemModel* im : gItems) {
        if (im->inst.empty()) continue;
        const BoundingBox& bb = im->d.bb;
        Vector3 c = {(bb.min.x + bb.max.x) / 2, (bb.min.y + bb.max.y) / 2, (bb.min.z + bb.max.z) / 2};
        float r = Vector3Length(Vector3Subtract(bb.max, bb.min)) * 0.5f;
        float far2 = r < 0.5f ? perf::T.itemSmallFar * perf::T.itemSmallFar : perf::T.itemFar * perf::T.itemFar;       // мелочь издалека не рисуем
        float lod2 = im->hasLod ? gLodDist * gLodDist : 1e12f;
        gScratch.clear(); gScratch2.clear();
        for (const Matrix& m : im->inst) {
            Vector3 w = Vector3Transform(c, m);
            float dx = w.x - cam.x, dy = w.y - cam.y, dz = w.z - cam.z;
            float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > far2) continue;
            if (!sphereVisible(fr, w.x, w.y, w.z, r)) continue;
            if (d2 > lod2) gScratch2.push_back(m); else gScratch.push_back(m);
        }
        if (!gScratch.empty()) drawItemParts(im->d, gScratch.data(), (int)gScratch.size());
        if (!gScratch2.empty()) drawItemParts(im->lod, gScratch2.data(), (int)gScratch2.size());
    }
    for (ItemModel* im : gItems) {
        if (im->instOut.empty()) continue;
        const BoundingBox& bb = im->d.bb;
        Vector3 c = {(bb.min.x + bb.max.x) / 2, (bb.min.y + bb.max.y) / 2, (bb.min.z + bb.max.z) / 2};
        float r = Vector3Length(Vector3Subtract(bb.max, bb.min)) * 0.5f * 1.3f;
        // шаг 5.65: машины одной модели запылены по-разному. Копии делятся на три группы (чистая, обычная, грязная), каждая
        // рисуется своим вызовом; у остальных предметов группа одна
        static const float DK[3] = {0.25f, 0.75f, 1.20f};
        const int nb = im->dirt != 0 ? 3 : 1;
        for (int b = 0; b < nb; b++) {
            gScratch.clear();
            for (size_t q = 0; q < im->instOut.size(); q++) {
                if (nb > 1 && im->instOutB[q] != b) continue;
                const Matrix& m = im->instOut[q];
                Vector3 w = Vector3Transform(c, m);
                if (sphereVisible(fr, w.x, w.y, w.z, r)) gScratch.push_back(m);
            }
            if (gScratch.empty()) continue;
            if (im->dirt != 0) setWear(8, std::min(1.0f, std::fabs(im->dirt) * DK[b]), im->dirt < 0 ? 2.0f : 1.0f);
            drawItemParts(im->d, gScratch.data(), (int)gScratch.size(), true);
        }
        if (im->dirt != 0) setWear(0, 0, 0);
    }
    if (gGhost.id >= 0 && gGhost.id < (int)gItems.size()) {
        float t[4] = {gGhost.tint.r / 255.0f, gGhost.tint.g / 255.0f, gGhost.tint.b / 255.0f, gGhost.k};
        SetShaderValue(gSh, gLocTint, t, SHADER_UNIFORM_VEC4);
        drawItemParts(gItems[gGhost.id]->d, &gGhost.m, 1);
        SetShaderValue(gSh, gLocTint, zero, SHADER_UNIFORM_VEC4);
    }
    rlEnableBackfaceCulling();
}

static const char* FS_THUMB = SHOPSIM_GLSL_FS R"(
in vec2 vUV; in vec3 vN;
uniform sampler2D texture0;
out vec4 finalColor;
void main() {
    vec4 t = texture(texture0, vUV);
    vec3 n = normalize(vN);
    if (!gl_FrontFacing) n = -n;
    float k = 0.62 + 0.30 * max(dot(n, normalize(vec3(0.35, 0.8, 0.5))), 0.0) + 0.14 * max(dot(n, normalize(vec3(-0.7, 0.2, 0.3))), 0.0);
    finalColor = vec4(min(t.rgb * k * 1.12, vec3(1.0)), 1.0);
}
)";

Texture2D thumbReady(int id) {
    if (id < 0 || id >= (int)gItems.size() || !gItems[id]->hasThumb) return Texture2D{};
    return gItems[id]->thumb.texture;
}
Texture2D thumb(int id) {
    if (id < 0 || id >= (int)gItems.size()) return Texture2D{};
    ItemModel& im = *gItems[id];
    if (im.hasThumb) return im.thumb.texture;
    if (!gThumbShOk) { gThumbSh = LoadShaderFromMemory(VS_IMP, FS_THUMB); gThumbShOk = true; }
    const int S = 256;
    const BoundingBox& bb = im.d.bb;
    Vector3 c = {(bb.min.x + bb.max.x) / 2, (bb.min.y + bb.max.y) / 2, (bb.min.z + bb.max.z) / 2};
    Vector3 dir = Vector3Normalize({0.55f, 0.42f, 1.0f});
    Vector3 eye = Vector3Add(c, Vector3Scale(dir, 30.0f));
    Matrix vm = MatrixLookAt(eye, c, {0, 1, 0});
    // размер кадра - по проекции углов габарита
    float ext = 0.01f;
    for (int k = 0; k < 8; k++) {
        Vector3 q = {k & 1 ? bb.max.x : bb.min.x, k & 2 ? bb.max.y : bb.min.y, k & 4 ? bb.max.z : bb.min.z};
        Vector3 v = Vector3Transform(q, vm);
        ext = std::max(ext, std::max(std::fabs(v.x), std::fabs(v.y)));
    }
    ext *= 1.06f;
    im.thumb = LoadRenderTexture(S, S);
    BeginTextureMode(im.thumb);
    ClearBackground({0, 0, 0, 0});
    rlDrawRenderBatchActive();
    rlEnableDepthTest();
    rlDisableBackfaceCulling();
    rlDisableColorBlend();
    rlMatrixMode(RL_PROJECTION);
    rlPushMatrix();
    rlLoadIdentity();
    rlOrtho(-ext, ext, -ext, ext, 0.1, 80.0);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloatV(vm).v);
    for (Part& p : im.d.parts) {
        Material m = p.mat;
        m.shader = gThumbSh;
        DrawMesh(p.mesh, m, MatrixIdentity());
    }
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION);
    rlPopMatrix();
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlEnableColorBlend();
    rlEnableBackfaceCulling();
    rlDisableDepthTest();
    EndTextureMode();
    GenTextureMipmaps(&im.thumb.texture);
    SetTextureFilter(im.thumb.texture, TEXTURE_FILTER_TRILINEAR);
    im.hasThumb = true;
    return im.thumb.texture;
}

}  // namespace mdl
