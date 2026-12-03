// ShopSim - люди: загрузка .ssk, внешность по зерну, анимация, отрисовка со скелетом
#include "people.h"
#include "perf.h"
#include "plat.h"
#include "rlgl.h"
#include "raymath.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace ppl {

static const int MAXJ = 24, NPAL = 64, NKIND = 8;

struct Clip { char name[17]; float fps; int frames; bool loop; float speed; std::vector<float> m; };   // m: кадр * кость * 12
struct Slot { unsigned char r, g, b, role; };
struct Part { char name[25]; int kind; std::vector<Slot> slots; Mesh mesh; int tris; };
enum { AC_BEANIE = 0, AC_POMPOM, AC_USHANKA, AC_HOOD, AC_CAP, AC_SCARF, AC_UMBRELLA, AC_GUITAR, AC_ACCORDION, AC_COUNT };
struct Pack {
    Mesh acc[AC_COUNT] = {};         // шаг 5.16: шапки, шарф, зонт, инструменты - привязаны к кости головы или груди
    bool accOk = false;
    // шаг 5.43: руки. Кости плеча, предплечья и кисти и точки суставов в позе привязки (руки в стороны) - чтобы
    // согнуть руку под зонт или под коробку. side 0 - левая (корзина), 1 - правая (пакет).
    struct Arm { int sh = -1, up = -1, lo = -1, wr = -1; Vector3 ps{}, pe{}, pw{}; float sgn = 1; bool ok = false; } arm[2];
    Vector3 umbHand{};               // где кисть левой руки держит зонт (в осях привязки)
    bool ok = false;
    int joints = 0;
    float scale = 1, height = 1.7f;
    std::vector<Clip> clips;
    std::vector<Part> parts;
    std::vector<int> byKind[8];
};

static Pack gPack[2];
static Shader gSkin, gDepth;
static Material gMat, gMatDepth;
static int gLocBones = -1, gLocPal = -1, gLocBonesD = -1, gLocTint = -1, gLocPuff = -1;
static float gTemp = 20, gRain = 0;
static bool gReady = false;
static int gDrawn = 0;

static bool loadPack(const std::string& file, Pack& P) {
    // файл читается целиком через raylib (на телефоне он лежит внутри APK), дальше разбор из памяти
    std::vector<unsigned char> buf;
    if (!plat::readBytes(file, buf)) return false;
    size_t rp = 0;
    auto rd = [&](void* dst, size_t sz, size_t cnt) -> size_t {
        size_t need = sz * cnt;
        if (need > buf.size() - rp) return 0;
        if (need) memcpy(dst, buf.data() + rp, need);
        rp += need;
        return cnt;
    };
    char magic[4];
    unsigned hdr[3];
    float fl[2];
    bool ok = rd(magic, 1, 4) == 4 && !memcmp(magic, "SSK1", 4) && rd(hdr, 4, 3) == 3 && rd(fl, 4, 2) == 2;
    if (!ok || hdr[0] > (unsigned)MAXJ || hdr[1] > 16 || hdr[2] > 200) { return false; }
    P.joints = (int)hdr[0]; P.scale = fl[0]; P.height = fl[1];
    for (unsigned c = 0; c < hdr[1] && ok; c++) {
        Clip cl{};
        unsigned u[2];
        ok = rd(cl.name, 1, 16) == 16 && rd(&cl.fps, 4, 1) == 1 && rd(u, 4, 2) == 2 && rd(&cl.speed, 4, 1) == 1;
        if (!ok || u[0] == 0 || u[0] > 2000) { ok = false; break; }
        cl.frames = (int)u[0]; cl.loop = u[1] != 0;
        cl.m.resize((size_t)cl.frames * P.joints * 12);
        ok = rd(cl.m.data(), 4, cl.m.size()) == cl.m.size();
        P.clips.push_back(std::move(cl));
    }
    for (unsigned p = 0; p < hdr[2] && ok; p++) {
        Part pt{};
        unsigned u[4];
        ok = rd(pt.name, 1, 24) == 24 && rd(u, 4, 4) == 4;
        if (!ok || u[0] > 7 || u[1] > 8 || u[2] == 0 || u[2] > 65535 || u[3] > 400000) { ok = false; break; }
        pt.kind = (int)u[0];
        pt.slots.resize(u[1]);
        ok = rd(pt.slots.data(), 4, u[1]) == u[1];
        int nv = (int)u[2], ni = (int)u[3];
        Mesh m{};
        m.vertexCount = nv; m.triangleCount = ni / 3;
        m.vertices = (float*)MemAlloc(nv * 12);
        m.normals = (float*)MemAlloc(nv * 12);
        m.texcoords = (float*)MemAlloc(nv * 8);
        m.colors = (unsigned char*)MemAlloc(nv * 4);       // здесь - номера костей
        m.tangents = (float*)MemAlloc(nv * 16);            // здесь - веса костей
        m.indices = (unsigned short*)MemAlloc(ni * 2);
        std::vector<unsigned char> sl(nv), wt((size_t)nv * 4);
        ok = ok && rd(m.vertices, 12, nv) == (size_t)nv && rd(m.normals, 12, nv) == (size_t)nv &&
             rd(sl.data(), 1, nv) == (size_t)nv && rd(m.colors, 4, nv) == (size_t)nv &&
             rd(wt.data(), 4, nv) == (size_t)nv && rd(m.indices, 2, ni) == (size_t)ni;
        if (!ok) break;
        for (int i = 0; i < nv; i++) {
            m.texcoords[i * 2] = (float)(pt.kind * 8 + sl[i]);
            m.texcoords[i * 2 + 1] = 0;
            float s = 0;
            for (int k = 0; k < 4; k++) s += wt[(size_t)i * 4 + k];
            if (s < 1) s = 1;
            for (int k = 0; k < 4; k++) m.tangents[i * 4 + k] = wt[(size_t)i * 4 + k] / s;
            for (int k = 0; k < 4; k++) if (m.colors[i * 4 + k] >= P.joints) m.colors[i * 4 + k] = 0;
        }
        UploadMesh(&m, false);      // массивы остаются в памяти: индексы нужны raylib при отрисовке
        pt.mesh = m; pt.tris = ni / 3;
        if (pt.kind >= 0 && pt.kind < 8) P.byKind[pt.kind].push_back((int)P.parts.size());
        P.parts.push_back(std::move(pt));
    }
    P.ok = ok && P.clips.size() >= 3 && !P.byKind[0].empty() && !P.byKind[1].empty() && !P.byKind[2].empty() && !P.byKind[3].empty();
    return P.ok;
}

// шаг 5.43: поза руки с зонтом (плечо и предплечье, в осях привязки; x умножается на знак стороны)
static const Vector3 UMB_D1 = {0.10f, -0.90f, 0.42f}, UMB_D2 = {-0.05f, 0.62f, 0.78f};

// ---- шаг 5.16: вещи, которых нет в наборе моделей: строятся здесь и «надеваются» на кость
struct AccB {
    std::vector<float> v, n, t; std::vector<unsigned short> idx;
    int pal = 60;
    void vert(Vector3 p, Vector3 nn) { v.insert(v.end(), {p.x, p.y, p.z}); n.insert(n.end(), {nn.x, nn.y, nn.z}); t.insert(t.end(), {(float)pal, 0}); }
    void tri(Vector3 a, Vector3 b, Vector3 c) {
        Vector3 nn = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        unsigned short k = (unsigned short)(v.size() / 3);
        vert(a, nn); vert(b, nn); vert(c, nn);
        idx.insert(idx.end(), {k, (unsigned short)(k + 1), (unsigned short)(k + 2)});
    }
    void quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d) { tri(a, b, c); tri(a, c, d); }
    void box(Vector3 c, Vector3 ax, Vector3 ay, Vector3 az) {       // центр и три полуоси
        auto P = [&](float i, float j, float k) { return Vector3{c.x + ax.x * i + ay.x * j + az.x * k, c.y + ax.y * i + ay.y * j + az.y * k, c.z + ax.z * i + ay.z * j + az.z * k}; };
        quad(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1)); quad(P(1, -1, -1), P(-1, -1, -1), P(-1, 1, -1), P(1, 1, -1));
        quad(P(1, -1, 1), P(1, -1, -1), P(1, 1, -1), P(1, 1, 1)); quad(P(-1, -1, -1), P(-1, -1, 1), P(-1, 1, 1), P(-1, 1, -1));
        quad(P(-1, 1, 1), P(1, 1, 1), P(1, 1, -1), P(-1, 1, -1)); quad(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1));
    }
    // купол: часть эллипсоида от широты la0 до la1 (рад, 0 = экватор, PI/2 = макушка); keep(p) - оставить ли грань
    template <class F> void dome(Vector3 c, float rx, float ry, float rz, float la0, float la1, int seg, int rings, F keep) {
        for (int r = 0; r < rings; r++) {
            float a0 = la0 + (la1 - la0) * r / rings, a1 = la0 + (la1 - la0) * (r + 1) / rings;
            for (int k = 0; k < seg; k++) {
                float b0 = 2 * PI * k / seg, b1 = 2 * PI * (k + 1) / seg;
                auto P = [&](float la, float lo) { return Vector3{c.x + rx * std::cos(la) * std::sin(lo), c.y + ry * std::sin(la), c.z + rz * std::cos(la) * std::cos(lo)}; };
                Vector3 p00 = P(a0, b0), p01 = P(a0, b1), p10 = P(a1, b0), p11 = P(a1, b1);
                Vector3 mid = {(p00.x + p11.x) * 0.5f, (p00.y + p11.y) * 0.5f, (p00.z + p11.z) * 0.5f};
                if (!keep(mid)) continue;
                tri(p00, p01, p11);
                if (r + 1 < rings || la1 < PI / 2 - 0.01f) tri(p00, p11, p10);
            }
        }
    }
    void ring(Vector3 c, float rx, float rz, float h, int seg, float rx2 = -1, float rz2 = -1) {     // поясок: низ шире или уже верха
        if (rx2 < 0) { rx2 = rx; rz2 = rz; }
        for (int k = 0; k < seg; k++) {
            float b0 = 2 * PI * k / seg, b1 = 2 * PI * (k + 1) / seg;
            quad({c.x + rx * std::sin(b0), c.y, c.z + rz * std::cos(b0)}, {c.x + rx * std::sin(b1), c.y, c.z + rz * std::cos(b1)},
                 {c.x + rx2 * std::sin(b1), c.y + h, c.z + rz2 * std::cos(b1)}, {c.x + rx2 * std::sin(b0), c.y + h, c.z + rz2 * std::cos(b0)});
        }
    }
    Mesh make(int joint) {
        Mesh m{};
        int nv = (int)(v.size() / 3), ni = (int)idx.size();
        if (!nv) return m;
        m.vertexCount = nv; m.triangleCount = ni / 3;
        m.vertices = (float*)MemAlloc(nv * 12); m.normals = (float*)MemAlloc(nv * 12); m.texcoords = (float*)MemAlloc(nv * 8);
        m.colors = (unsigned char*)MemAlloc(nv * 4); m.tangents = (float*)MemAlloc(nv * 16); m.indices = (unsigned short*)MemAlloc(ni * 2);
        memcpy(m.vertices, v.data(), nv * 12); memcpy(m.normals, n.data(), nv * 12); memcpy(m.texcoords, t.data(), nv * 8); memcpy(m.indices, idx.data(), ni * 2);
        for (int i = 0; i < nv; i++) {
            m.colors[i * 4] = (unsigned char)joint; m.colors[i * 4 + 1] = m.colors[i * 4 + 2] = m.colors[i * 4 + 3] = 0;
            m.tangents[i * 4] = 1; m.tangents[i * 4 + 1] = m.tangents[i * 4 + 2] = m.tangents[i * 4 + 3] = 0;
        }
        UploadMesh(&m, false);
        return m;
    }
};

static void buildAcc(Pack& P) {
    if (!P.ok) return;
    // кость и размеры головы; кость груди - по вершинам тела на высоте груди
    std::vector<double> wHead(P.joints, 0.0), wChest(P.joints, 0.0);
    Vector3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
    float bodyTop = -1e9f;
    for (int pi : P.byKind[2]) {
        const Mesh& m = P.parts[pi].mesh;
        for (int i = 0; i < m.vertexCount; i++) {
            const float* v = &m.vertices[i * 3];
            lo = Vector3Min(lo, {v[0], v[1], v[2]}); hi = Vector3Max(hi, {v[0], v[1], v[2]});
            for (int k = 0; k < 4; k++) wHead[m.colors[i * 4 + k]] += m.tangents[i * 4 + k];
        }
    }
    for (int pi : P.byKind[0]) { const Mesh& m = P.parts[pi].mesh; for (int i = 0; i < m.vertexCount; i++) bodyTop = std::max(bodyTop, m.vertices[i * 3 + 1]); }
    const float u = 1.0f / std::max(1e-4f, P.scale);            // метр в единицах модели
    const float chestY = bodyTop - 0.22f * u;
    for (int pi : P.byKind[0]) {
        const Mesh& m = P.parts[pi].mesh;
        for (int i = 0; i < m.vertexCount; i++) {
            const float* v = &m.vertices[i * 3];
            if (std::fabs(v[1] - chestY) > 0.07f * u || std::fabs(v[0]) > 0.10f * u) continue;
            for (int k = 0; k < 4; k++) wChest[m.colors[i * 4 + k]] += m.tangents[i * 4 + k];
        }
    }
    int jh = (int)(std::max_element(wHead.begin(), wHead.end()) - wHead.begin());
    int jc = (int)(std::max_element(wChest.begin(), wChest.end()) - wChest.begin());
    // шаг 5.43: размеры берём по самой голове, а не по общей рамке всех причёсок. Раньше макушкой считался верх
    // самого высокого ирокеза, а шириной - поля самой широкой шляпы: шапки выходили на треть больше головы и
    // висели над ней, шарф закрывал лицо.
    Vector3 sLo = {1e9f, 1e9f, 1e9f}, sHi = {-1e9f, -1e9f, -1e9f};
    std::vector<float> tops, backs;
    for (int pi : P.byKind[2]) {
        const Part& pt = P.parts[pi];
        const Mesh& m = pt.mesh;
        float tp = -1e9f, bk = 1e9f;
        for (int i = 0; i < m.vertexCount; i++) {
            const float* v = &m.vertices[i * 3];
            tp = std::max(tp, v[1]); bk = std::min(bk, v[2]);
            int sl = (int)m.texcoords[i * 2] - 16;
            if (sl >= 0 && sl < (int)pt.slots.size() && pt.slots[sl].role == 1) { sLo = Vector3Min(sLo, {v[0], v[1], v[2]}); sHi = Vector3Max(sHi, {v[0], v[1], v[2]}); }
        }
        tops.push_back(tp); backs.push_back(bk);
    }
    std::sort(tops.begin(), tops.end()); std::sort(backs.begin(), backs.end());
    if (sHi.x < sLo.x) { sLo = lo; sHi = hi; }
    const float top = tops.empty() ? hi.y : std::min(tops[tops.size() / 2], sHi.y + 0.06f * u);
    const float zBack = backs.empty() ? lo.z : std::max(backs[backs.size() / 2], sLo.z - 0.07f * u), zFront = sHi.z + 0.006f * u;
    const Vector3 c = {0, 0, (zBack + zFront) * 0.5f};
    const float hh = std::clamp(top - sLo.y, 0.24f * u, 0.32f * u);
    const float rx = std::clamp((sHi.x - sLo.x) * 0.5f, 0.085f * u, 0.11f * u) * 1.09f, rz = std::clamp((zFront - zBack) * 0.5f, 0.11f * u, 0.145f * u) * 1.04f;
    const float neckY = sLo.y;
    auto all = [](Vector3) { return true; };
    {   // руки: кисть - кость пакета (правая) и корзины (левая); выше по цепочке - предплечье, плечо, ключица
        for (int side = 0; side < 2; side++) {
            Pack::Arm& A = P.arm[side];
            const std::vector<int>& bk = P.byKind[side == 0 ? 5 : 4];
            if (bk.empty() || P.byKind[0].empty()) continue;
            const Mesh& hm = P.parts[bk[0]].mesh;
            if (!hm.vertexCount) continue;
            A.wr = hm.colors[0]; A.lo = A.wr - 1; A.up = A.wr - 2; A.sh = A.wr - 3;
            if (A.sh < 0) continue;
            const Mesh& m = P.parts[P.byKind[0][0]].mesh;
            float mn[3] = {1e9f, 1e9f, 1e9f}; Vector3 sum[3] = {}; float cnt[3] = {0, 0, 0}, sx = 0;
            for (int i = 0; i < m.vertexCount; i++) {
                const float* v = &m.vertices[i * 3];
                for (int q = 0; q < 3; q++) {
                    const int j = q == 0 ? A.up : q == 1 ? A.lo : A.wr;
                    float w = 0;
                    for (int k = 0; k < 4; k++) if (m.colors[i * 4 + k] == j) w += m.tangents[i * 4 + k];
                    if (w < 0.5f) continue;
                    mn[q] = std::min(mn[q], std::fabs(v[0])); sum[q] = Vector3Add(sum[q], {v[0], v[1], v[2]}); cnt[q] += 1;
                    if (q == 2) sx += v[0];
                }
            }
            if (cnt[0] < 8 || cnt[1] < 8 || cnt[2] < 8 || !(mn[0] < mn[1] && mn[1] < mn[2])) continue;
            A.sgn = sx >= 0 ? 1.0f : -1.0f;
            A.ps = {A.sgn * (mn[0] + 0.012f * u), sum[0].y / cnt[0], sum[0].z / cnt[0]};
            A.pe = {A.sgn * mn[1], sum[1].y / cnt[1], sum[1].z / cnt[1] - 0.02f * u};
            A.pw = {A.sgn * mn[2], sum[2].y / cnt[2], sum[2].z / cnt[2] - 0.02f * u};
            A.ok = true;
        }
    }
    {   // шапка-«бини»: купол и отворот
        AccB b; b.pal = 60;
        Vector3 cc = {c.x, top - 0.31f * hh, c.z};
        b.dome(cc, rx, 0.355f * hh, rz, 0.0f, PI / 2, 10, 4, all);
        b.pal = 61; b.ring({cc.x, cc.y - 0.030f * u, cc.z}, rx * 1.04f, rz * 1.04f, 0.05f * u, 10);
        P.acc[AC_BEANIE] = b.make(jh);
    }
    {   // помпон
        AccB b; b.pal = 61;
        Vector3 cc = {c.x, top + 0.035f * u, c.z};
        b.dome(cc, 0.036f * u, 0.036f * u, 0.036f * u, -PI / 2 + 0.01f, PI / 2, 6, 4, all);
        P.acc[AC_POMPOM] = b.make(jh);
    }
    {   // ушанка: купол пониже, козырёк-отворот спереди и уши
        AccB b; b.pal = 60;
        Vector3 cc = {c.x, top - 0.30f * hh, c.z};
        b.dome(cc, rx * 1.04f, 0.345f * hh, rz * 1.04f, 0.0f, PI / 2, 10, 3, all);
        b.pal = 61;
        b.box({cc.x, cc.y + 0.03f * u, cc.z + rz * 1.03f}, {rx * 0.8f, 0, 0}, {0, 0.038f * u, 0}, {0, 0, 0.014f * u});
        for (int sg = -1; sg <= 1; sg += 2) b.box({cc.x + sg * rx * 1.04f, cc.y - 0.045f * u, cc.z - rz * 0.1f}, {0.014f * u, 0, 0}, {0, 0.075f * u, 0}, {0, 0, rz * 0.55f});
        b.box({cc.x, cc.y - 0.02f * u, cc.z - rz * 1.03f}, {rx * 0.85f, 0, 0}, {0, 0.06f * u, 0}, {0, 0, 0.014f * u});
        P.acc[AC_USHANKA] = b.make(jh);
    }
    {   // капюшон: оболочка вокруг головы с вырезом для лица
        AccB b; b.pal = 60;
        Vector3 cc = {c.x, top - 0.52f * hh, c.z - 0.012f * u};
        float fz = cc.z + rz * 0.50f, fy = top - 0.16f * hh;
        b.dome(cc, rx * 1.14f, 0.58f * hh, rz * 1.10f, -1.05f, PI / 2, 10, 6, [&](Vector3 m) { return !(m.z > fz && m.y < fy); });
        P.acc[AC_HOOD] = b.make(jh);
    }
    {   // кепка с козырьком
        AccB b; b.pal = 60;
        Vector3 cc = {c.x, top - 0.25f * hh, c.z};
        b.dome(cc, rx * 1.02f, 0.29f * hh, rz * 1.02f, 0.0f, PI / 2, 10, 3, all);
        b.pal = 61;
        b.box({cc.x, cc.y + 0.006f * u, cc.z + rz * 1.30f}, {rx * 0.72f, 0, 0}, {0, 0.006f * u, 0}, {0, 0, rz * 0.36f});
        P.acc[AC_CAP] = b.make(jh);
    }
    {   // шарф: кольцо на шее и свисающий конец
        AccB b; b.pal = 61;
        float y = neckY - 0.035f * u;                  // на шее, под подбородком
        const float nz = c.z - 0.012f * u;
        b.ring({c.x, y, nz}, rx * 0.80f, rx * 0.84f, 0.07f * u, 10, rx * 0.66f, rx * 0.70f);
        b.box({c.x + rx * 0.36f, y - 0.085f * u, nz + rx * 0.82f}, {0.03f * u, 0, 0}, {0, 0.095f * u, 0}, {0, 0, 0.011f * u});
        P.acc[AC_SCARF] = b.make(jc);
    }
    {   // зонт: купол из клиньев, спица и ручка. шаг 5.43: ручка в кисти согнутой левой руки (см. armPose), а не «в плече»
        AccB b; b.pal = 62;
        const int seg = 8;
        const Pack::Arm& A = P.arm[0];
        Vector3 hand = {c.x - 0.13f * u, top - 0.46f * u, c.z + 0.10f * u};
        if (A.ok) {
            Vector3 d1 = Vector3Normalize({A.sgn * UMB_D1.x, UMB_D1.y, UMB_D1.z}), d2 = Vector3Normalize({A.sgn * UMB_D2.x, UMB_D2.y, UMB_D2.z});
            Vector3 pe = Vector3Add(A.ps, Vector3Scale(d1, Vector3Distance(A.pe, A.ps)));
            Vector3 pw = Vector3Add(pe, Vector3Scale(d2, Vector3Distance(A.pw, A.pe)));
            hand = Vector3Add(pw, Vector3Scale(d2, 0.085f * u));
        }
        P.umbHand = hand;
        const float R = 0.54f * u, yTop = top + 0.40f * u, yRim = top + 0.23f * u;
        // купол - над головой; трость идёт к нему от кисти наклонно, как носят зонт на самом деле
        const Vector3 ctr = {hand.x * 0.25f, 0, c.z + 0.07f * u};
        for (int k = 0; k < seg; k++) {
            float a0 = 2 * PI * k / seg, a1 = 2 * PI * (k + 1) / seg, am = (a0 + a1) * 0.5f;
            Vector3 t = {ctr.x, yTop, ctr.z};
            Vector3 p0 = {ctr.x + R * std::sin(a0), yRim, ctr.z + R * std::cos(a0)}, p1 = {ctr.x + R * std::sin(a1), yRim, ctr.z + R * std::cos(a1)};
            Vector3 pm = {ctr.x + R * 0.62f * std::sin(am), yTop - (yTop - yRim) * 0.42f, ctr.z + R * 0.62f * std::cos(am)};      // выпуклость клина
            b.tri(t, p0, pm); b.tri(t, pm, p1); b.tri(pm, p0, p1);
        }
        b.pal = 63;
        const Vector3 tip = {ctr.x, yTop, ctr.z};
        Vector3 ax = Vector3Normalize(Vector3Subtract(tip, hand));
        const Vector3 low = Vector3Subtract(hand, Vector3Scale(ax, 0.09f * u));
        Vector3 sx = Vector3Normalize(Vector3CrossProduct(ax, {0, 0, 1})), sz = Vector3CrossProduct(sx, ax);
        auto rod = [&](Vector3 a, Vector3 bb, float r) {
            Vector3 mid = Vector3Scale(Vector3Add(a, bb), 0.5f), half = Vector3Scale(Vector3Subtract(bb, a), 0.5f);
            b.box(mid, Vector3Scale(sx, r), half, Vector3Scale(sz, r));
        };
        rod(low, Vector3Add(tip, Vector3Scale(ax, 0.05f * u)), 0.008f * u);
        rod(Vector3Subtract(low, Vector3Scale(ax, 0.05f * u)), Vector3Add(low, Vector3Scale(ax, 0.05f * u)), 0.016f * u);
        P.acc[AC_UMBRELLA] = b.make(A.ok ? A.sh : jh);
    }
    {   // гитара на ремне: корпус-«восьмёрка», гриф влево-вверх, розетка
        AccB b; b.pal = 60;
        const float ca = std::cos(0.52f), sa = std::sin(0.52f);
        const Vector3 o = {c.x - 0.03f * u, chestY - 0.20f * u, c.z + 0.17f * u};
        auto R = [&](float x, float y, float z) { return Vector3{o.x + (x * ca - y * sa) * u, o.y + (x * sa + y * ca) * u, o.z + z * u}; };
        auto bx = [&](float x, float y, float z, float hx, float hy, float hz) {
            Vector3 cc = R(x, y, z), e = R(x + hx, y, z), f = R(x, y + hy, z);
            b.box(cc, Vector3Subtract(e, cc), Vector3Subtract(f, cc), {0, 0, hz * u});
        };
        auto lobe = [&](float cx, float r, float hz, int pFace) {             // круглая часть корпуса: призма вдоль оси z
            const int seg = 10;
            for (int k = 0; k < seg; k++) {
                float a0 = 2 * PI * k / seg, a1 = 2 * PI * (k + 1) / seg;
                float x0 = cx + r * std::cos(a0), y0 = r * std::sin(a0), x1 = cx + r * std::cos(a1), y1 = r * std::sin(a1);
                b.pal = 60; b.quad(R(x0, y0, -hz), R(x0, y0, hz), R(x1, y1, hz), R(x1, y1, -hz));
                b.tri(R(cx, 0, -hz), R(x0, y0, -hz), R(x1, y1, -hz));
                b.pal = pFace; b.tri(R(cx, 0, hz), R(x1, y1, hz), R(x0, y0, hz));
            }
        };
        lobe(-0.09f, 0.185f, 0.05f, 61); lobe(0.12f, 0.14f, 0.05f, 61);
        b.pal = 63;
        bx(0.02f, 0, 0.052f, 0.045f, 0.045f, 0.002f);                       // розетка
        bx(-0.14f, 0, 0.055f, 0.012f, 0.06f, 0.005f);                       // подставка
        bx(0.46f, 0, 0.035f, 0.24f, 0.026f, 0.014f);                        // гриф
        bx(0.75f, 0, 0.03f, 0.06f, 0.038f, 0.012f);                         // головка грифа
        b.pal = 61;
        bx(0.30f, 0, 0.060f, 0.42f, 0.010f, 0.001f);                        // струны
        P.acc[AC_GUITAR] = b.make(jc);
    }
    {   // гармонь: два корпуса и мех
        AccB b;
        const Vector3 o = {c.x, chestY - 0.13f * u, c.z + 0.20f * u};
        auto bx = [&](float x, float y, float z, float hx, float hy, float hz) { b.box({o.x + x * u, o.y + y * u, o.z + z * u}, {hx * u, 0, 0}, {0, hy * u, 0}, {0, 0, hz * u}); };
        b.pal = 60; bx(-0.17f, 0, 0, 0.05f, 0.16f, 0.09f); bx(0.17f, 0, 0, 0.05f, 0.16f, 0.09f);
        b.pal = 63; for (int k = -3; k <= 3; k++) bx(k * 0.034f, 0, 0, 0.011f, 0.15f - 0.012f * (k & 1), 0.085f - 0.012f * (k & 1));
        b.pal = 61; bx(-0.225f, 0, 0.03f, 0.006f, 0.13f, 0.03f); bx(0.225f, 0.02f, 0.02f, 0.006f, 0.10f, 0.035f);
        P.acc[AC_ACCORDION] = b.make(jc);
    }
    P.accOk = true;
    TraceLog(LOG_INFO, "ShopSim: люди - кость головы %d, груди %d, голова %.2f x %.2f x %.2f м", jh, jc, (hi.x - lo.x) * P.scale, (hi.y - lo.y) * P.scale, (hi.z - lo.z) * P.scale);
}

void setClimate(float tempC, float rain) { gTemp = tempC; gRain = rain; }

bool init(const std::string& dir, Shader skin, Shader depth, Texture2D white) {
    gSkin = skin; gDepth = depth;
    gLocBones = GetShaderLocation(skin, "bones");
    gLocPal = GetShaderLocation(skin, "pal");
    gLocTint = GetShaderLocation(skin, "tint");
    gLocBonesD = GetShaderLocation(depth, "bones");
    gMat = LoadMaterialDefault();
    gMat.shader = skin;
    gMat.maps[MATERIAL_MAP_DIFFUSE].texture = white;
    gMatDepth = LoadMaterialDefault();
    gMatDepth.shader = depth;
    gMatDepth.maps[MATERIAL_MAP_DIFFUSE].texture = white;
    bool a = loadPack(dir + "men.ssk", gPack[0]);
    bool b = loadPack(dir + "women.ssk", gPack[1]);
    if (!a) TraceLog(LOG_WARNING, "ShopSim: нет моделей людей %smen.ssk", dir.c_str());
    if (!b) TraceLog(LOG_WARNING, "ShopSim: нет моделей людей %swomen.ssk", dir.c_str());
    gLocPuff = GetShaderLocation(skin, "puff");
    buildAcc(gPack[0]); buildAcc(gPack[1]);
    if (a && !b) gPack[1] = gPack[0];
    if (b && !a) gPack[0] = gPack[1];
    gReady = (a || b) && gLocBones >= 0;
    if (gReady) {
        float z[4] = {0, 0, 0, 0};
        SetShaderValue(gSkin, gLocTint, z, SHADER_UNIFORM_VEC4);
    }
    return gReady;
}

bool ready() { return gReady; }
int drawnLastFrame() { return gDrawn; }

float clipLen(int sex, int clip) {
    const Pack& P = gPack[sex & 1];
    if (!P.ok || clip < 0 || clip >= (int)P.clips.size()) return 1;
    const Clip& c = P.clips[clip];
    return (c.loop ? c.frames : c.frames - 1) / c.fps;
}
bool clipLoops(int sex, int clip) {
    const Pack& P = gPack[sex & 1];
    return P.ok && clip >= 0 && clip < (int)P.clips.size() && P.clips[clip].loop;
}
float walkSpeed(int sex) {
    const Pack& P = gPack[sex & 1];
    return P.ok && P.clips.size() > 1 && P.clips[1].speed > 0.2f ? P.clips[1].speed : 1.1f;
}

// --- внешность
static unsigned hashU(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
struct Rnd {
    unsigned s;
    unsigned next() { s = hashU(s + 0x9e3779b9U); return s; }
    float f() { return (next() >> 8) / 16777216.0f; }
    int n(int k) { return (int)(next() % (unsigned)k); }
};
struct C3 { float r, g, b; };
static const C3 SKIN[] = {{0.93f, 0.78f, 0.66f}, {0.90f, 0.74f, 0.61f}, {0.86f, 0.69f, 0.56f}, {0.80f, 0.63f, 0.50f}, {0.70f, 0.52f, 0.40f}, {0.55f, 0.39f, 0.29f}};
static const C3 HAIR[] = {{0.10f, 0.08f, 0.07f}, {0.22f, 0.15f, 0.10f}, {0.36f, 0.25f, 0.16f}, {0.55f, 0.42f, 0.26f}, {0.78f, 0.66f, 0.42f},
                          {0.60f, 0.60f, 0.60f}, {0.52f, 0.25f, 0.12f}, {0.16f, 0.12f, 0.10f}};
static const C3 TOPS[] = {{0.16f, 0.20f, 0.33f}, {0.82f, 0.82f, 0.80f}, {0.12f, 0.12f, 0.13f}, {0.42f, 0.44f, 0.47f}, {0.55f, 0.16f, 0.18f},
                          {0.24f, 0.36f, 0.26f}, {0.72f, 0.62f, 0.46f}, {0.25f, 0.42f, 0.62f}, {0.80f, 0.55f, 0.20f}, {0.50f, 0.36f, 0.52f},
                          {0.62f, 0.70f, 0.78f}, {0.34f, 0.24f, 0.18f}, {0.70f, 0.30f, 0.34f}, {0.30f, 0.50f, 0.52f}};
static const C3 LEGS[] = {{0.20f, 0.27f, 0.42f}, {0.13f, 0.14f, 0.17f}, {0.30f, 0.38f, 0.52f}, {0.36f, 0.36f, 0.38f}, {0.45f, 0.40f, 0.30f},
                          {0.22f, 0.20f, 0.18f}, {0.16f, 0.20f, 0.30f}};
static const C3 SHOES[] = {{0.10f, 0.10f, 0.10f}, {0.30f, 0.20f, 0.13f}, {0.80f, 0.80f, 0.78f}, {0.35f, 0.35f, 0.37f}, {0.18f, 0.20f, 0.30f}, {0.48f, 0.14f, 0.14f}};
static const C3 BAGS[] = {{0.93f, 0.93f, 0.90f}, {0.92f, 0.86f, 0.30f}, {0.30f, 0.60f, 0.36f}, {0.86f, 0.36f, 0.26f}, {0.56f, 0.44f, 0.30f}};
#define PICK(arr, r) arr[(r).n((int)(sizeof(arr) / sizeof(arr[0])))]

struct Look { int part[NKIND]; float pal[NPAL * 3]; float scale; int hat = -1; bool pompom = false, scarf = false, umbrella = false; float puff = 0; };

static bool nameHas(const Part& p, const char* s) { return strstr(p.name, s) != nullptr; }

static const C3 TOPX[2] = {{0.93f, 0.93f, 0.90f}, {0.95f, 0.82f, 0.30f}};      // шаг 5.57: к 14 цветам верха - белый и жёлтый (всего 16)
static C3 topColor(int i) { i = ((i % 16) + 16) % 16; return i < 14 ? TOPS[i] : TOPX[i - 14]; }
void avPack(const Avatar& a, unsigned& av, unsigned& av2) {
    av = 0x80000000u | (a.part[0] & 15u) | ((a.part[1] & 15u) << 4) | ((a.part[2] & 15u) << 8) | ((a.part[3] & 15u) << 12) | ((a.skin & 7u) << 16) | ((a.hair & 7u) << 19)
         | ((a.top & 15u) << 22) | ((a.top2 & 15u) << 26) | ((a.sex & 1u) << 30);
    av2 = (a.leg & 7u) | ((a.shoe & 7u) << 3) | ((a.height & 7u) << 6) | ((a.hat & 7u) << 9);
}
Avatar avUnpack(unsigned av, unsigned av2) {
    Avatar a;
    a.part[0] = av & 15; a.part[1] = (av >> 4) & 15; a.part[2] = (av >> 8) & 15; a.part[3] = (av >> 12) & 15;
    a.skin = (av >> 16) & 7; a.hair = (av >> 19) & 7; a.top = (av >> 22) & 15; a.top2 = (av >> 26) & 15; a.sex = (av >> 30) & 1;
    a.leg = av2 & 7; a.shoe = (av2 >> 3) & 7; a.height = (av2 >> 6) & 7; a.hat = (av2 >> 9) & 7;
    return a;
}
int partCount(int sex, int kind) { return kind < 0 || kind > 3 ? 0 : (int)gPack[sex & 1].byKind[kind].size(); }
const char* partName(int sex, int kind, int i) {
    const Pack& P = gPack[sex & 1];
    if (kind < 0 || kind > 3 || P.byKind[kind].empty()) return "";
    return P.parts[P.byKind[kind][((i % (int)P.byKind[kind].size()) + (int)P.byKind[kind].size()) % (int)P.byKind[kind].size()]].name;
}
void avColor(int what, int i, float rgb[3]) {
    C3 c = what == 0 ? SKIN[((i % 6) + 6) % 6] : what == 1 ? HAIR[((i % 8) + 8) % 8] : what == 2 ? topColor(i) : what == 3 ? LEGS[((i % 7) + 7) % 7] : SHOES[((i % 6) + 6) % 6];
    rgb[0] = c.r; rgb[1] = c.g; rgb[2] = c.b;
}

static Look makeLook(const Pack& P, unsigned seed, bool old = false, bool outdoors = true, bool plain = false, bool vest = false, int uni = 0, unsigned av = 0, unsigned av2 = 0) {
    const unsigned look = seed;
    const bool cust = (av & 0x80000000u) != 0;          // шаг 5.57: внешность выбрана игроком
    const Avatar A = avUnpack(av, av2);
    Look L{};
    Rnd r{hashU(seed * 2654435761U + 17)};
    // тело; рабочий в жилете встречается редко и всегда в каске
    int body = P.byKind[0][r.n((int)P.byKind[0].size())];
    for (int k = 0; k < 6 && nameHas(P.parts[body], "Worker") && r.f() > 0.25f; k++) body = P.byKind[0][r.n((int)P.byKind[0].size())];
    if (vest) for (int i : P.byKind[0]) if (nameHas(P.parts[i], "Worker")) { body = i; break; }      // шаг 5.19: дворник всегда в жилете
    // шаг 5.27: форма (uni: 4 - синяя авиакомпании и банка, 5 - чёрная охраны, 6 - белая с фартуком буфета); не строитель
    if (uni) for (int k = 0; k < 12 && (nameHas(P.parts[body], "Worker") || nameHas(P.parts[body], "Punk") || nameHas(P.parts[body], "Farmer")); k++) body = P.byKind[0][(seed + k) % P.byKind[0].size()];
    bool worker = nameHas(P.parts[body], "Worker");
    auto choose = [&](int kind) {
        const std::vector<int>& v = P.byKind[kind];
        if (worker) for (int i : v) if (nameHas(P.parts[i], "Worker")) return i;
        int best = v[r.n((int)v.size())];
        for (int k = 0; k < 8; k++) {
            const Part& p = P.parts[best];
            bool rare = nameHas(p, "Punk") || nameHas(p, "Farmer");
            if (nameHas(p, "Worker") || (rare && r.f() > 0.2f)) best = v[r.n((int)v.size())]; else break;
        }
        if (nameHas(P.parts[best], "Worker")) for (int i : v) if (!nameHas(P.parts[i], "Worker")) { best = i; break; }
        return best;
    };
    L.part[0] = body; L.part[1] = choose(1); L.part[2] = choose(2); L.part[3] = choose(3);
    if (old) {      // пожилые: без панков, шорт и касок; у женщин голова, под которую сделан платок
        auto pick = [&](int kind, const char* a, const char* b) {
            const std::vector<int>& v = P.byKind[kind];
            const char* want = r.f() < 0.5f ? a : b;
            for (int i : v) if (nameHas(P.parts[i], want)) return i;
            for (int i : v) if (nameHas(P.parts[i], a)) return i;
            return v[0];
        };
        bool scarf = !P.byKind[7].empty();
        worker = false;
        L.part[0] = pick(0, scarf ? "Formal" : "Suit", scarf ? "Suit" : "Hoodie");
        L.part[1] = pick(1, scarf ? "Formal" : "Suit", scarf ? "Suit" : "Casual");
        L.part[2] = scarf ? P.byKind[2][0] : pick(2, "Suit", "Farmer");
        L.part[3] = pick(3, scarf ? "Formal" : "Suit", scarf ? "Suit" : "Farmer");
    }
    // ---- шаг 5.16: одежда по погоде (свой счётчик случайных чисел: лицо и рост человека от погоды не зависят)
    Rnd w{hashU(seed * 747796405U + 2891336453U)};
    const int cold = gTemp < 4.0f ? 2 : gTemp < 14.0f ? 1 : 0;
    const bool hasScarf = old && !P.byKind[7].empty();
    const float wr[8] = {w.f(), w.f(), w.f(), w.f(), w.f(), w.f(), w.f(), w.f()};
    const bool rainy = gRain > 0.22f && cold < 2 && outdoors && !plain;
    const bool raincoat = rainy && wr[0] < 0.11f;
    L.umbrella = rainy && !raincoat && wr[0] < 0.11f + 0.52f + 0.25f * std::min(1.0f, gRain);
    if (cold > 0 && !old && !worker) {         // в холод - без шорт и маек: тело и ноги из «тёплых» комплектов
        auto warm = [&](int kind, int cur) {
            const Part& p = P.parts[cur];
            if (nameHas(p, "Hoodie") || nameHas(p, "Suit") || nameHas(p, "Formal")) return cur;
            const std::vector<int>& v = P.byKind[kind];
            std::vector<int> ok;
            for (int i : v) if (nameHas(P.parts[i], "Hoodie") || nameHas(P.parts[i], "Suit") || nameHas(P.parts[i], "Formal")) ok.push_back(i);
            return ok.empty() ? cur : ok[w.n((int)ok.size())];
        };
        L.part[0] = warm(0, L.part[0]); L.part[3] = warm(3, L.part[3]);
        if (cold == 2) L.part[1] = warm(1, L.part[1]);
    }
    if (!plain) {
        if (cold == 2) {
            L.puff = 0.15f + 0.10f * wr[1];
            if (!hasScarf) L.hat = wr[2] < 0.62f ? AC_BEANIE : wr[2] < 0.78f ? AC_USHANKA : wr[2] < 0.94f ? AC_HOOD : -1;
            L.pompom = L.hat == AC_BEANIE && wr[3] < 0.35f;
            L.scarf = L.hat != AC_HOOD && wr[4] < 0.6f;
        } else if (cold == 1) {
            L.puff = 0.05f + 0.07f * wr[1];
            if (!hasScarf) L.hat = wr[2] < 0.24f ? AC_BEANIE : wr[2] < 0.36f ? AC_HOOD : wr[2] < 0.42f ? AC_CAP : -1;
            L.scarf = L.hat != AC_HOOD && wr[4] < 0.22f;
        } else if (!hasScarf && !worker && wr[2] < 0.13f) L.hat = AC_CAP;
        if (raincoat) { L.hat = AC_HOOD; L.pompom = L.scarf = false; L.puff = std::max(L.puff, 0.10f); }
    }
    if (cust) {                                          // части тела и шапка - как выбрал игрок (зонт в дождь остаётся)
        for (int k = 0; k < 4; k++) if (!P.byKind[k].empty()) L.part[k] = P.byKind[k][A.part[k] % (int)P.byKind[k].size()];
        worker = false;
        if (A.hat == 1) { L.hat = -1; L.pompom = false; }
        else if (A.hat >= 2) { L.hat = A.hat == 2 ? AC_CAP : A.hat == 3 ? AC_BEANIE : A.hat == 4 ? AC_USHANKA : AC_HOOD; L.pompom = A.hat == 3 && (av2 & 1u); if (L.hat == AC_HOOD) L.scarf = false; }
    }
    if (worker && L.hat != AC_HOOD) { L.hat = -1; L.pompom = false; }
    L.part[4] = P.byKind[4].empty() ? -1 : P.byKind[4][0];
    for (int k = 5; k < NKIND; k++) L.part[k] = P.byKind[k].empty() ? -1 : P.byKind[k][0];
    float sk = r.f();
    C3 skin = SKIN[sk < 0.34f ? 0 : sk < 0.62f ? 1 : sk < 0.82f ? 2 : sk < 0.93f ? 3 : sk < 0.98f ? 4 : 5];
    C3 hair = PICK(HAIR, r);
    C3 top = PICK(TOPS, r), top2 = PICK(TOPS, r), leg = PICK(LEGS, r), shoe = PICK(SHOES, r), bag = PICK(BAGS, r);
    bool keepTop = r.f() < 0.22f, keepLeg = r.f() < 0.25f;
    const bool custRain = cust;
    {   // шаг 5.16: цвета по сезону. Зимой куртки тёмные и плотные (изредка яркий пуховик), летом одежда светлее и пестрее
        static const C3 WINTER[] = {{0.10f, 0.10f, 0.12f}, {0.13f, 0.16f, 0.26f}, {0.20f, 0.21f, 0.23f}, {0.24f, 0.19f, 0.15f}, {0.17f, 0.24f, 0.19f}, {0.33f, 0.13f, 0.15f},
                                    {0.36f, 0.33f, 0.27f}, {0.28f, 0.30f, 0.36f}, {0.62f, 0.12f, 0.12f}, {0.12f, 0.30f, 0.55f}, {0.72f, 0.56f, 0.14f}, {0.82f, 0.80f, 0.76f},
                                    {0.36f, 0.20f, 0.36f}, {0.10f, 0.34f, 0.36f}};
        static const C3 SUMMER[] = {{0.93f, 0.93f, 0.90f}, {0.95f, 0.82f, 0.30f}, {0.55f, 0.76f, 0.92f}, {0.94f, 0.62f, 0.68f}, {0.60f, 0.86f, 0.72f}, {0.95f, 0.55f, 0.25f},
                                    {0.80f, 0.20f, 0.22f}, {0.30f, 0.62f, 0.38f}, {0.72f, 0.60f, 0.86f}, {0.20f, 0.45f, 0.78f}, {0.88f, 0.86f, 0.70f}, {0.15f, 0.60f, 0.62f}};
        static const C3 DARKLEG[] = {{0.10f, 0.11f, 0.14f}, {0.15f, 0.18f, 0.27f}, {0.20f, 0.20f, 0.21f}, {0.22f, 0.19f, 0.16f}, {0.17f, 0.21f, 0.33f}};
        static const C3 HATS[] = {{0.12f, 0.12f, 0.14f}, {0.60f, 0.12f, 0.14f}, {0.16f, 0.24f, 0.44f}, {0.80f, 0.78f, 0.72f}, {0.42f, 0.43f, 0.46f}, {0.16f, 0.36f, 0.24f},
                                  {0.85f, 0.62f, 0.14f}, {0.50f, 0.22f, 0.46f}, {0.30f, 0.20f, 0.14f}, {0.88f, 0.42f, 0.55f}};
        static const C3 FUR[] = {{0.26f, 0.17f, 0.11f}, {0.12f, 0.11f, 0.11f}, {0.44f, 0.42f, 0.40f}, {0.50f, 0.36f, 0.22f}};
        static const C3 UMB[] = {{0.07f, 0.07f, 0.08f}, {0.07f, 0.07f, 0.08f}, {0.10f, 0.14f, 0.32f}, {0.42f, 0.08f, 0.12f}, {0.10f, 0.30f, 0.20f}, {0.78f, 0.12f, 0.12f},
                                 {0.90f, 0.74f, 0.12f}, {0.30f, 0.52f, 0.78f}, {0.52f, 0.30f, 0.56f}, {0.82f, 0.82f, 0.80f}};
        static const C3 RAINCOAT[] = {{0.94f, 0.80f, 0.10f}, {0.20f, 0.50f, 0.85f}, {0.82f, 0.90f, 0.92f}, {0.18f, 0.55f, 0.32f}, {0.88f, 0.30f, 0.42f}};
        C3 hatC = PICK(HATS, w), hat2 = PICK(HATS, w), umb = PICK(UMB, w);
        if (cold == 2 && !plain) { top = PICK(WINTER, w); top2 = {top.r * 0.8f, top.g * 0.8f, top.b * 0.8f}; leg = PICK(DARKLEG, w); keepTop = keepLeg = false; if (shoe.r > 0.6f) shoe = {0.14f, 0.12f, 0.11f}; }
        else if (cold == 1 && !plain) { if (w.f() < 0.7f) { top = PICK(WINTER, w); keepTop = false; } if (w.f() < 0.5f) leg = PICK(DARKLEG, w); }
        else if (!plain && !old && w.f() < 0.5f) { top = PICK(SUMMER, w); if (w.f() < 0.5f) top2 = PICK(SUMMER, w); keepTop = false; }
        if (cust) {                                      // цвета - как выбрал игрок, сезон их не меняет
            skin = SKIN[A.skin % 6]; hair = HAIR[A.hair % 8]; top = topColor(A.top); top2 = topColor(A.top2); leg = LEGS[A.leg % 7]; shoe = SHOES[A.shoe % 6];
            keepTop = keepLeg = false; (void)custRain;
        }
        if (L.hat == AC_USHANKA) { hatC = PICK(FUR, w); hat2 = {hatC.r * 1.25f, hatC.g * 1.25f, hatC.b * 1.25f}; }
        if (L.hat == AC_HOOD) hatC = top;
        if (L.hat == AC_CAP && w.f() < 0.5f) hat2 = hatC;
        if (L.hat == AC_BEANIE && w.f() < 0.6f) hat2 = {hatC.r * 0.75f + 0.06f, hatC.g * 0.75f + 0.06f, hatC.b * 0.75f + 0.06f};
        if (raincoat) { top = top2 = hatC = RAINCOAT[w.n(5)]; keepTop = false; }
        if (old && !raincoat) { auto dl = [](C3 c) { float g = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b; return C3{c.r * 0.5f + g * 0.4f, c.g * 0.5f + g * 0.4f, c.b * 0.5f + g * 0.4f}; }; hatC = dl(hatC); hat2 = dl(hat2); }
        float* o = &L.pal[60 * 3];
        o[0] = hatC.r; o[1] = hatC.g; o[2] = hatC.b; o[3] = hat2.r; o[4] = hat2.g; o[5] = hat2.b; o[6] = umb.r; o[7] = umb.g; o[8] = umb.b; o[9] = 0.16f; o[10] = 0.13f; o[11] = 0.11f;
    }
    if (old) {
        hair = {0.78f + 0.1f * r.f(), 0.78f, 0.78f};
        auto dull = [](C3 c) { float g = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b; return C3{c.r * 0.45f + g * 0.4f, c.g * 0.45f + g * 0.4f, c.b * 0.45f + g * 0.4f}; };
        top = dull(top); top2 = dull(top2); leg = dull(leg); keepTop = keepLeg = false;
    }
    static const C3 SCARF[6] = {{0.72f, 0.16f, 0.2f}, {0.2f, 0.36f, 0.62f}, {0.85f, 0.82f, 0.74f}, {0.26f, 0.5f, 0.33f}, {0.55f, 0.3f, 0.55f}, {0.8f, 0.62f, 0.2f}};
    static const C3 BASK[4] = {{0.8f, 0.14f, 0.12f}, {0.12f, 0.42f, 0.2f}, {0.15f, 0.3f, 0.7f}, {0.85f, 0.45f, 0.1f}};
    const int coldWear = plain ? 0 : (gTemp < 4.0f ? 2 : gTemp < 14.0f ? 1 : 0);
    for (int kind = 0; kind < NKIND; kind++) {
        if (L.part[kind] < 0) continue;
        const Part& p = P.parts[L.part[kind]];
        int nCloth = 0;
        for (size_t s = 0; s < p.slots.size(); s++) {
            const Slot& sl = p.slots[s];
            C3 c = {sl.r / 255.0f, sl.g / 255.0f, sl.b / 255.0f};
            float lum = 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
            if (sl.role == 1) {
                c = skin;
                // шаг 5.16: в холод открытых рук и ног нет - рукава куртки, перчатки, тёплые штаны
                if (coldWear > 0 && kind == 0) c = coldWear == 2 ? C3{top.r * 0.92f, top.g * 0.92f, top.b * 0.92f} : top;
                if (coldWear > 0 && kind == 3) c = leg;
            }
            else if (sl.role == 2) c = {skin.r * 0.86f, skin.g * 0.84f, skin.b * 0.82f};
            else if (sl.role == 3) c = (old && kind == 2 && L.part[7] >= 0) ? SCARF[look % 6] : hair;      // у бабушки причёска становится платком
            else if (sl.role == 4) {
                // шаг 5.59: 7 - полицейская форма (тёмно-синяя целиком)
                static const C3 UTOP[4] = {{0.10f, 0.16f, 0.36f}, {0.07f, 0.07f, 0.08f}, {0.93f, 0.93f, 0.90f}, {0.08f, 0.12f, 0.30f}}, UTOP2[4] = {{0.92f, 0.93f, 0.95f}, {0.20f, 0.20f, 0.22f}, {0.36f, 0.20f, 0.12f}, {0.11f, 0.16f, 0.36f}};
                static const C3 ULEG[4] = {{0.08f, 0.10f, 0.20f}, {0.06f, 0.06f, 0.07f}, {0.12f, 0.12f, 0.14f}, {0.05f, 0.07f, 0.16f}};
                if (uni >= 4 && uni <= 7) {
                    if (kind == 0) c = nCloth == 0 ? UTOP[uni - 4] : UTOP2[uni - 4];
                    else if (kind == 3) c = ULEG[uni - 4];
                    else if (kind == 1) c = {0.07f, 0.07f, 0.08f};
                }
                else if (kind == 0) { if (!keepTop && !worker) c = nCloth == 0 ? top : nCloth == 1 ? top2 : c; }
                else if (kind == 3) { if (!keepLeg && !worker) c = nCloth == 0 ? leg : C3{leg.r * 0.8f, leg.g * 0.8f, leg.b * 0.8f}; }
                else if (kind == 1) { if (nCloth == 0) c = shoe; else if (lum < 0.5f) c = {shoe.r * 0.7f, shoe.g * 0.7f, shoe.b * 0.7f}; }
                else if (kind == 4) c = {0.35f + 0.5f * r.f(), 0.3f + 0.4f * r.f(), 0.2f + 0.3f * r.f()};
                nCloth++;
            } else if (kind == 4) c = bag;
            else if (kind == 7) c = SCARF[look % 6];
            else if (kind == 5 && s == 0) c = BASK[0];
            else if (kind == 6) c = {0.35f + 0.6f * r.f(), 0.3f + 0.6f * r.f(), 0.25f + 0.6f * r.f()};
            float* o = &L.pal[(kind * 8 + s) * 3];
            o[0] = c.r; o[1] = c.g; o[2] = c.b;
        }
    }
    L.scale = P.scale * (0.955f + 0.09f * r.f());
    if (cust) L.scale = P.scale * (0.93f + 0.02f * A.height);
    return L;
}

// --- анимация
static void sample(const Pack& P, int clip, float t, float* out) {
    const Clip& c = P.clips[std::clamp(clip, 0, (int)P.clips.size() - 1)];
    float ft = t * c.fps;
    int n = c.frames, a, b;
    float k;
    if (c.loop) {
        ft = std::fmod(ft, (float)n);
        if (ft < 0) ft += n;
        a = (int)ft; k = ft - a; a %= n; b = (a + 1) % n;
    } else {
        ft = std::clamp(ft, 0.0f, (float)(n - 1));
        a = std::min((int)ft, n - 1); k = ft - a; b = std::min(a + 1, n - 1);
    }
    const float* fa = &c.m[(size_t)a * P.joints * 12];
    const float* fb = &c.m[(size_t)b * P.joints * 12];
    int cnt = P.joints * 12;
    for (int i = 0; i < cnt; i++) out[i] = fa[i] + (fb[i] - fa[i]) * k;
}

static void pose(const Pack& P, const Inst& in, float* bones) {
    float a[MAXJ * 12], b[MAXJ * 12];
    int cnt = P.joints * 12;
    if (in.blend <= 0.001f) sample(P, in.clip, in.t, bones);
    else if (in.blend >= 0.999f) sample(P, in.clip2, in.t2, bones);
    else {
        sample(P, in.clip, in.t, a);
        sample(P, in.clip2, in.t2, b);
        float k = in.blend * in.blend * (3 - 2 * in.blend);
        for (int i = 0; i < cnt; i++) bones[i] = a[i] + (b[i] - a[i]) * k;
    }
}

// ---- шаг 5.43: согнуть руку. Матрицы костей - 3 строки по 4; d1, d2 - куда смотрят плечо и предплечье (в осях
// привязки, относительно ключицы), up2 - куда повёрнута тыльная сторона кисти.
struct M34 { float m[12]; };
static M34 m34mul(const M34& a, const M34& b) {
    M34 r;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 4; j++) r.m[i * 4 + j] = a.m[i * 4] * b.m[j] + a.m[i * 4 + 1] * b.m[4 + j] + a.m[i * 4 + 2] * b.m[8 + j] + (j == 3 ? a.m[i * 4 + 3] : 0.0f);
    }
    return r;
}
// поворот вокруг точки: ось руки (sgn, 0, 0) -> d, «верх» (0, 1, 0) -> как можно ближе к up; точка from переходит в to
static M34 armTurn(float sgn, Vector3 d, Vector3 up, Vector3 from, Vector3 to) {
    Vector3 X = Vector3Normalize(d);
    Vector3 Z = Vector3Normalize(Vector3CrossProduct(X, up));
    Vector3 Y = Vector3CrossProduct(Z, X);
    // исходный базис: X0 = (sgn,0,0), Y0 = (0,1,0), Z0 = X0 x Y0 = (0,0,sgn)
    M34 r;
    const float R[9] = {X.x * sgn, Y.x, Z.x * sgn, X.y * sgn, Y.y, Z.y * sgn, X.z * sgn, Y.z, Z.z * sgn};
    for (int i = 0; i < 3; i++) {
        r.m[i * 4] = R[i * 3]; r.m[i * 4 + 1] = R[i * 3 + 1]; r.m[i * 4 + 2] = R[i * 3 + 2];
        const float t = i == 0 ? to.x : i == 1 ? to.y : to.z;
        r.m[i * 4 + 3] = t - (R[i * 3] * from.x + R[i * 3 + 1] * from.y + R[i * 3 + 2] * from.z);
    }
    return r;
}
static void armPose(const Pack& P, float* bones, int side, Vector3 d1, Vector3 d2, Vector3 up1, Vector3 up2) {
    const Pack::Arm& A = P.arm[side];
    if (!A.ok) return;
    d1 = Vector3Normalize(d1); d2 = Vector3Normalize(d2);
    M34 C; memcpy(C.m, &bones[A.sh * 12], sizeof(C.m));
    const Vector3 pe = Vector3Add(A.ps, Vector3Scale(d1, Vector3Distance(A.pe, A.ps)));
    const Vector3 pw = Vector3Add(pe, Vector3Scale(d2, Vector3Distance(A.pw, A.pe)));
    M34 up = m34mul(C, armTurn(A.sgn, d1, up1, A.ps, A.ps));
    M34 lo = m34mul(C, armTurn(A.sgn, d2, up2, A.pe, pe));
    M34 wr = m34mul(C, armTurn(A.sgn, d2, up2, A.pw, pw));
    memcpy(&bones[A.up * 12], up.m, sizeof(up.m)); memcpy(&bones[A.lo * 12], lo.m, sizeof(lo.m)); memcpy(&bones[A.wr * 12], wr.m, sizeof(wr.m));
}
static void propPose(const Pack& P, const Inst& in, bool umbrella, float* bones) {
    if (in.carry == 1) {                 // коробка перед собой: локти у боков, предплечья вперёд, ладони вверх
        for (int side = 0; side < 2; side++) {
            const float s = P.arm[side].sgn;
            armPose(P, bones, side, {s * 0.10f, -0.93f, 0.35f}, {-s * 0.08f, 0.02f, 1.0f}, {s, 0, 0}, {0, -1, 0});
        }
    } else if (umbrella) {               // зонт в левой руке: локоть вниз, предплечье вверх к плечу
        const float s = P.arm[0].sgn;
        armPose(P, bones, 0, {s * UMB_D1.x, UMB_D1.y, UMB_D1.z}, {s * UMB_D2.x, UMB_D2.y, UMB_D2.z}, {s, 0, 0}, {s, 0.3f, 0});
    }
}

static Matrix modelMatrix(const Inst& in, float scale) {
    return MatrixMultiply(MatrixMultiply(MatrixScale(scale, scale, scale), MatrixRotateY(in.ang)), MatrixTranslate(in.pos.x, in.pos.y, in.pos.z));
}

void draw(const std::vector<Inst>& v, Vector3 cam, const Frustum& fr, bool insideGroup) {
    if (!gReady) return;
    if (!insideGroup) gDrawn = 0;
    rlDisableBackfaceCulling();
    float bones[MAXJ * 12];
    for (const Inst& in : v) {
        if (in.inside != insideGroup) continue;
        float dx = in.pos.x - cam.x, dz = in.pos.z - cam.z;
        if (dx * dx + dz * dz > perf::T.peopleFar * perf::T.peopleFar) continue;
        bool vis = true;
        for (int i = 0; i < 6 && vis; i++) {
            const Vector4& p = fr.p[i];
            float len = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
            if (p.x * in.pos.x + p.y * (in.pos.y + 0.9f) + p.z * in.pos.z + p.w < -1.3f * len) vis = false;
        }
        if (!vis) continue;
        const Pack& P = gPack[in.sex & 1];
        Look L = makeLook(P, in.look, in.old, !in.inside && in.clip != CLIP_SIT && in.clip2 != CLIP_SIT, false, in.prop == 3, in.prop >= 4 ? in.prop : 0, in.av, in.av2);
        if (in.prop >= 3) { L.umbrella = false; }
        else if (in.prop) {                              // музыкант: инструмент на груди своих цветов, без зонта
            static const C3 WOOD[4] = {{0.72f, 0.46f, 0.20f}, {0.55f, 0.30f, 0.14f}, {0.80f, 0.62f, 0.34f}, {0.30f, 0.16f, 0.10f}}, BOX[3] = {{0.55f, 0.08f, 0.10f}, {0.08f, 0.08f, 0.10f}, {0.10f, 0.22f, 0.45f}};
            C3 c0 = in.prop == 1 ? WOOD[in.look % 4] : BOX[in.look % 3];
            float* o = &L.pal[60 * 3];
            L.hat = -1; L.pompom = L.scarf = L.umbrella = false;
            o[0] = c0.r; o[1] = c0.g; o[2] = c0.b; o[3] = in.prop == 1 ? std::min(1.0f, c0.r * 1.25f + 0.1f) : 0.90f; o[4] = in.prop == 1 ? std::min(1.0f, c0.g * 1.3f + 0.12f) : 0.88f; o[5] = in.prop == 1 ? c0.b * 1.3f + 0.1f : 0.80f; o[9] = in.prop == 1 ? 0.14f : 0.20f; o[10] = in.prop == 1 ? 0.10f : 0.19f; o[11] = in.prop == 1 ? 0.08f : 0.18f;
        }
        pose(P, in, bones);
        if (in.carry) L.umbrella = false;
        propPose(P, in, L.umbrella && in.basket < 1, bones);
        SetShaderValueV(gSkin, gLocBones, bones, SHADER_UNIFORM_VEC4, P.joints * 3);
        SetShaderValueV(gSkin, gLocPal, L.pal, SHADER_UNIFORM_VEC3, NPAL);
        Matrix M = modelMatrix(in, L.scale);
        const float un = 1.0f / std::max(1e-4f, P.scale);
        for (int k = 0; k < NKIND; k++) {
            if (L.part[k] < 0 || (k == 4 && !in.bag) || (k == 5 && in.basket < 1) || (k == 6 && in.basket < 2) || (k == 7 && !in.old)) continue;
            if (gLocPuff >= 0 && L.puff > 0 && (k == 0 || k == 3)) {      // куртка и тёплые штаны: тело «раздувается» по нормалям
                float pf[2] = {L.puff * (k == 0 ? 1.0f : 0.3f), 0.17f * un};
                SetShaderValue(gSkin, gLocPuff, pf, SHADER_UNIFORM_VEC2);
                DrawMesh(P.parts[L.part[k]].mesh, gMat, M);
                pf[0] = 0; SetShaderValue(gSkin, gLocPuff, pf, SHADER_UNIFORM_VEC2);
            } else DrawMesh(P.parts[L.part[k]].mesh, gMat, M);
        }
        if (P.accOk) {
            auto acc = [&](int a) { if (P.acc[a].vertexCount) DrawMesh(P.acc[a], gMat, M); };
            if (L.hat >= 0) acc(L.hat);
            if (L.pompom) acc(AC_POMPOM);
            if (L.scarf) acc(AC_SCARF);
            if (L.umbrella) acc(AC_UMBRELLA);
            if (in.prop == 1) acc(AC_GUITAR); else if (in.prop == 2) acc(AC_ACCORDION);
        }
        gDrawn++;
    }
    rlEnableBackfaceCulling();
}

void drawShadow(const std::vector<Inst>& v, Vector3 focus, float extent) {
    if (!gReady) return;
    rlDisableBackfaceCulling();
    float bones[MAXJ * 12];
    for (const Inst& in : v) {
        if (in.inside) continue;
        if (std::fabs(in.pos.x - focus.x) > extent || std::fabs(in.pos.z - focus.z) > extent) continue;
        if (std::fabs(in.pos.x - focus.x) > perf::T.peopleShadow || std::fabs(in.pos.z - focus.z) > perf::T.peopleShadow) continue;     // шаг 5.20
        const Pack& P = gPack[in.sex & 1];
        Look L = makeLook(P, in.look, in.old, in.clip != CLIP_SIT && in.clip2 != CLIP_SIT, in.prop != 0, in.prop == 3, in.prop >= 4 ? in.prop : 0, in.av, in.av2);
        pose(P, in, bones);
        if (in.carry || in.prop >= 3) L.umbrella = false;
        propPose(P, in, L.umbrella && in.basket < 1, bones);
        SetShaderValueV(gDepth, gLocBonesD, bones, SHADER_UNIFORM_VEC4, P.joints * 3);
        Matrix M = modelMatrix(in, L.scale);
        for (int k = 0; k < NKIND; k++) {
            if (L.part[k] < 0 || (k == 4 && !in.bag) || (k == 5 && in.basket < 1) || (k == 6 && in.basket < 2) || (k == 7 && !in.old)) continue;
            DrawMesh(P.parts[L.part[k]].mesh, gMatDepth, M);
        }
        if (P.accOk && L.umbrella && P.acc[AC_UMBRELLA].vertexCount) DrawMesh(P.acc[AC_UMBRELLA], gMatDepth, M);
    }
    rlEnableBackfaceCulling();
}

}  // namespace ppl
