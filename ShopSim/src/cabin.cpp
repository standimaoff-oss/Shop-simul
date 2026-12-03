// ShopSim - шаг 5.36: салон транспорта от первого лица (см. cabin.h)
#include "cabin.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include "raymath.h"
#include "rlgl.h"

namespace cabin {
namespace {

struct B {
    std::vector<float> v, n; std::vector<unsigned char> c;
    void tri(Vector3 a, Vector3 b, Vector3 d, Color col, float glow = 0) {
        Vector3 nn = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a)));
        float sh = glow > 0 ? 1.0f : std::clamp(0.72f + (nn.y > 0 ? 0.28f : -0.10f) * nn.y - 0.07f * nn.z, 0.35f, 1.0f);
        for (Vector3 p : {a, b, d}) {
            v.insert(v.end(), {p.x, p.y, p.z}); n.insert(n.end(), {nn.x, nn.y, nn.z});
            c.insert(c.end(), {(unsigned char)(col.r * sh), (unsigned char)(col.g * sh), (unsigned char)(col.b * sh), 255});
        }
    }
    void quad(Vector3 a, Vector3 b, Vector3 d, Vector3 e, Vector3 want, Color col, float glow = 0) {
        Vector3 nn = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a));
        if (Vector3DotProduct(nn, want) < 0) std::swap(b, e);
        tri(a, b, d, col, glow); tri(a, d, e, col, glow);
    }
    // восемь углов: бит 0 - вдоль первой оси, бит 1 - второй, бит 2 - третьей
    void hull(const Vector3 p[8], Color col) {
        Vector3 ce{0, 0, 0};
        for (int i = 0; i < 8; i++) ce = Vector3Add(ce, Vector3Scale(p[i], 0.125f));
        static const int F[6][4] = {{0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6}};
        for (auto& f : F) {
            Vector3 fc = Vector3Scale(Vector3Add(Vector3Add(p[f[0]], p[f[1]]), Vector3Add(p[f[2]], p[f[3]])), 0.25f);
            quad(p[f[0]], p[f[1]], p[f[2]], p[f[3]], Vector3Subtract(fc, ce), col);
        }
    }
    void box(float x0, float y0, float z0, float x1, float y1, float z1, Color col) {
        Vector3 p[8];
        for (int i = 0; i < 8; i++) p[i] = {(i & 1) ? x1 : x0, (i & 2) ? y1 : y0, (i & 4) ? z1 : z0};
        hull(p, col);
    }
    void beam(Vector3 a, Vector3 b, float w, float h, Color col) {
        Vector3 d = Vector3Normalize(Vector3Subtract(b, a));
        Vector3 up = std::fabs(d.y) > 0.95f ? Vector3{0, 0, 1} : Vector3{0, 1, 0};
        Vector3 s = Vector3Normalize(Vector3CrossProduct(d, up)), u = Vector3CrossProduct(s, d);
        Vector3 p[8];
        for (int i = 0; i < 8; i++) {
            Vector3 q = (i & 4) ? b : a;
            q = Vector3Add(q, Vector3Scale(s, ((i & 1) ? 0.5f : -0.5f) * w));
            p[i] = Vector3Add(q, Vector3Scale(u, ((i & 2) ? 0.5f : -0.5f) * h));
        }
        hull(p, col);
    }
    // кольцо в плоскости XY вокруг начала координат
    void torus(float R, float r, int segs, int sides, Color col) {
        auto pt = [&](int i, int j) {
            float a = 2 * PI * i / segs, b = 2 * PI * j / sides;
            float rr = R + r * std::cos(b);
            return Vector3{rr * std::cos(a), rr * std::sin(a), r * std::sin(b)};
        };
        for (int i = 0; i < segs; i++) for (int j = 0; j < sides; j++) {
            Vector3 a = pt(i, j), b = pt(i + 1, j), d = pt(i + 1, j + 1), e = pt(i, j + 1);
            float am = 2 * PI * (i + 0.5f) / segs, bm = 2 * PI * (j + 0.5f) / sides;
            quad(a, b, d, e, {std::cos(am) * std::cos(bm), std::sin(am) * std::cos(bm), std::sin(bm)}, col);
        }
    }
    void disc(Vector3 c0, Vector3 ax, Vector3 ay, float r, int segs, Color col, float glow = 0) {
        Vector3 want = Vector3CrossProduct(ax, ay);
        for (int i = 0; i < segs; i++) {
            float a = 2 * PI * i / segs, b = 2 * PI * (i + 1) / segs;
            Vector3 p = Vector3Add(c0, Vector3Add(Vector3Scale(ax, r * std::cos(a)), Vector3Scale(ay, r * std::sin(a))));
            Vector3 q = Vector3Add(c0, Vector3Add(Vector3Scale(ax, r * std::cos(b)), Vector3Scale(ay, r * std::sin(b))));
            Vector3 nn = Vector3CrossProduct(Vector3Subtract(p, c0), Vector3Subtract(q, c0));
            if (Vector3DotProduct(nn, want) < 0) std::swap(p, q);
            tri(c0, p, q, col, glow);
        }
    }
    Mesh make() {
        Mesh m = {};
        m.vertexCount = (int)(v.size() / 3); m.triangleCount = m.vertexCount / 3;
        if (!m.vertexCount) return m;
        m.vertices = (float*)MemAlloc((unsigned)(v.size() * sizeof(float))); std::copy(v.begin(), v.end(), m.vertices);
        m.normals = (float*)MemAlloc((unsigned)(n.size() * sizeof(float))); std::copy(n.begin(), n.end(), m.normals);
        m.colors = (unsigned char*)MemAlloc((unsigned)c.size()); std::copy(c.begin(), c.end(), m.colors);
        UploadMesh(&m, false);
        return m;
    }
};

struct Built {
    bool ok = false; int kind = -1; float hw = 0, hl = 0, h = 0, z0k = 0, rear = 0, wy = 0, wz = 0; unsigned col = 0;
    Mesh body{}, glow{}, wheel{}, needle{}, wiper{};
    Vector3 hub{}, gauge{}, wipA{}, wipB{}, glassUp{};
    float tilt = 0.42f;
} gB;
Material gMat{}; bool gMatOk = false;

const Color DASH{54, 56, 60, 255}, DASH_TOP{38, 39, 42, 255}, TRIM{78, 80, 84, 255}, LINER{184, 182, 174, 255}, FLOOR{30, 30, 33, 255},
            FABRIC{84, 86, 94, 255}, FABRIC2{108, 110, 118, 255}, BLACK_{24, 24, 26, 255}, CHROME{196, 198, 202, 255};

void freeMesh(Mesh& m) { if (m.vaoId || m.vertexCount) UnloadMesh(m); m = Mesh{}; }

void buildWheel(float R) {
    B b;
    b.torus(R, R * 0.095f, 28, 8, BLACK_);
    b.box(-R * 0.36f, -R * 0.26f, -0.035f, R * 0.36f, R * 0.22f, 0.012f, {34, 34, 37, 255});
    b.box(-R * 0.98f, -0.018f, -0.022f, -R * 0.3f, 0.018f, 0.004f, {30, 30, 33, 255});
    b.box(R * 0.3f, -0.018f, -0.022f, R * 0.98f, 0.018f, 0.004f, {30, 30, 33, 255});
    b.box(-0.02f, -R * 0.98f, -0.022f, 0.02f, -R * 0.2f, 0.004f, {30, 30, 33, 255});
    b.disc({0, -0.01f, 0.014f}, {1, 0, 0}, {0, 1, 0}, R * 0.12f, 12, CHROME);
    gB.wheel = b.make();
}

void buildCar(const State& s) {
    State sd = s; sd.side = 1.0f;                 // шаг 5.56: руль и приборы всегда у водителя, даже когда смотрит пассажир
    const Vector3 e = eyeLocal(sd);
    const float W = s.hw - 0.04f, ex = e.x, ey = e.y, z0 = e.z;
    const float yr = ey + 0.21f, belt = ey - 0.21f, zd = z0 + 0.98f, zh = z0 + 0.40f;
    const float zr = std::max(-s.hl + 0.25f, z0 - s.rear);
    const bool wall = s.rear < 0.9f;            // фургон и пикап: за спиной сразу стенка
    B b, g;
    b.box(-W, 0.20f, zr, W, 0.26f, zd + 0.1f, FLOOR);
    // панель
    b.box(-W, ey - 0.600f, z0 + 0.52f, W, ey - 0.240f, zd, DASH);
    b.box(-W, ey - 0.240f, z0 + 0.50f, W, ey - 0.215f, zd + 0.04f, DASH_TOP);
    b.box(ex - 0.21f, ey - 0.360f, z0 + 0.47f, ex + 0.21f, ey - 0.165f, z0 + 0.70f, DASH_TOP);            // козырёк приборов
    b.box(ex - 0.19f, ey - 0.340f, z0 + 0.462f, ex + 0.19f, ey - 0.185f, z0 + 0.47f, {16, 16, 18, 255});
    for (int k = -1; k <= 1; k += 2) {
        Vector3 c0{ex + 0.088f * k, ey - 0.262f, z0 + 0.460f};
        g.disc(c0, {-1, 0, 0}, {0, 1, 0}, 0.062f, 20, {226, 228, 220, 255}, 1);
        g.disc(Vector3Add(c0, {0, 0, -0.001f}), {-1, 0, 0}, {0, 1, 0}, 0.052f, 20, {22, 24, 30, 255}, 1);
        for (int t = 0; t < 9; t++) {
            float a = 2.3f - 4.6f * t / 8.0f;
            Vector3 p0{c0.x - std::sin(a) * 0.038f, c0.y + std::cos(a) * 0.038f, c0.z - 0.002f}, p1{c0.x - std::sin(a) * 0.049f, c0.y + std::cos(a) * 0.049f, c0.z - 0.002f};
            g.beam(p0, p1, 0.004f, 0.001f, t >= 7 && k > 0 ? Color{240, 70, 50, 255} : Color{236, 238, 240, 255});
        }
    }
    // центральная консоль: экран, кнопки, дефлекторы
    b.box(-0.15f, ey - 0.760f, z0 + 0.40f, 0.15f, ey - 0.250f, z0 + 0.54f, {44, 45, 49, 255});
    g.quad({-0.11f, ey - 0.440f, z0 + 0.398f}, {0.11f, ey - 0.440f, z0 + 0.398f}, {0.11f, ey - 0.300f, z0 + 0.398f}, {-0.11f, ey - 0.300f, z0 + 0.398f}, {0, 0, -1}, {30, 62, 96, 255}, 1);
    g.quad({-0.095f, ey - 0.395f, z0 + 0.396f}, {0.02f, ey - 0.395f, z0 + 0.396f}, {0.02f, ey - 0.380f, z0 + 0.396f}, {-0.095f, ey - 0.380f, z0 + 0.396f}, {0, 0, -1}, {150, 200, 236, 255}, 1);
    g.quad({-0.095f, ey - 0.340f, z0 + 0.396f}, {0.07f, ey - 0.340f, z0 + 0.396f}, {0.07f, ey - 0.325f, z0 + 0.396f}, {-0.095f, ey - 0.325f, z0 + 0.396f}, {0, 0, -1}, {226, 232, 240, 255}, 1);
    for (int k = 0; k < 3; k++) b.disc({-0.08f + 0.08f * k, ey - 0.520f, z0 + 0.398f}, {-1, 0, 0}, {0, 1, 0}, 0.024f, 12, {20, 20, 22, 255});
    for (float vx : {-W + 0.16f, W - 0.16f, -0.24f, 0.24f}) {
        if (std::fabs(vx - ex) < 0.2f && std::fabs(vx) < W - 0.3f) continue;
        b.box(vx - 0.075f, ey - 0.340f, z0 + 0.512f, vx + 0.075f, ey - 0.275f, z0 + 0.52f, {18, 18, 20, 255});
        for (int k = 0; k < 3; k++) b.box(vx - 0.07f, ey - 0.330f + 0.02f * k, z0 + 0.508f, vx + 0.07f, ey - 0.323f + 0.02f * k, z0 + 0.513f, TRIM);
    }
    b.box(-ex - 0.22f, ey - 0.540f, z0 + 0.512f, -ex + 0.22f, ey - 0.380f, z0 + 0.52f, {62, 64, 68, 255});      // крышка бардачка
    b.box(-ex - 0.03f, ey - 0.410f, z0 + 0.505f, -ex + 0.03f, ey - 0.395f, z0 + 0.513f, CHROME);
    // тоннель, рычаг, ручник
    b.box(-0.12f, 0.26f, z0 - 0.75f, 0.12f, ey - 0.740f, z0 + 0.54f, {46, 47, 51, 255});
    b.beam({0, ey - 0.740f, z0 + 0.16f}, {0, ey - 0.580f, z0 + 0.13f}, 0.02f, 0.02f, CHROME);
    b.box(-0.03f, ey - 0.590f, z0 + 0.10f, 0.03f, ey - 0.530f, z0 + 0.16f, BLACK_);
    b.beam({0.05f, ey - 0.720f, z0 - 0.32f}, {0.05f, ey - 0.650f, z0 - 0.08f}, 0.035f, 0.035f, BLACK_);
    b.box(-0.10f, ey - 0.740f, z0 - 0.70f, 0.10f, ey - 0.640f, z0 - 0.38f, FABRIC);                              // подлокотник
    // рулевая колонка
    gB.tilt = 0.40f;
    gB.hub = {ex, ey - 0.285f, z0 + 0.335f};
    b.beam({ex, ey - 0.360f, z0 + 0.56f}, Vector3Add(gB.hub, {0, -0.016f, 0.036f}), 0.075f, 0.075f, {40, 41, 45, 255});
    b.beam({ex + 0.05f, ey - 0.325f, z0 + 0.43f}, {ex + 0.21f, ey - 0.310f, z0 + 0.40f}, 0.016f, 0.016f, BLACK_);         // подрулевые рычаги
    b.beam({ex - 0.05f, ey - 0.325f, z0 + 0.43f}, {ex - 0.21f, ey - 0.300f, z0 + 0.40f}, 0.016f, 0.016f, BLACK_);
    gB.gauge = {ex + 0.088f, ey - 0.262f, z0 + 0.456f};
    // капот
    {
        const float zf = s.hl - 0.12f, hy0 = ey - 0.27f, hy1 = ey - (wall && s.z0k > 0.25f ? 0.33f : 0.42f);
        Vector3 p[8];
        for (int i = 0; i < 8; i++) p[i] = {((i & 1) ? 1.0f : -1.0f) * (s.hw - ((i & 4) ? 0.10f : 0.02f)), ((i & 4) ? hy1 : hy0) - ((i & 2) ? 0.0f : 0.25f), (i & 4) ? zf : zd + 0.02f};
        if (zf > zd + 0.12f) b.hull(p, s.body);
    }
    // стойки, крыша, зеркало, козырьки
    for (int k = -1; k <= 1; k += 2) {
        b.beam({k * (W + 0.01f), belt, zd + 0.03f}, {k * (W - 0.09f), yr + 0.01f, zh}, 0.075f, 0.10f, LINER);
        b.beam({k * (W + 0.01f), belt, z0 - 0.30f}, {k * (W - 0.07f), yr, z0 - 0.30f}, 0.10f, 0.09f, LINER);
        if (!wall) b.beam({k * (W + 0.01f), belt, zr + 0.02f}, {k * (W - 0.10f), yr, std::min(zr + 0.42f, z0 - 0.6f)}, 0.20f, 0.10f, LINER);
        // дверь: обшивка, подлокотник, ручка, карман
        b.box(k > 0 ? W : -W - 0.06f, 0.26f, zr, k > 0 ? W + 0.06f : -W, belt, zd + 0.06f, {66, 68, 73, 255});
        b.box(k > 0 ? W - 0.05f : -W, ey - 0.56f, z0 - 0.22f, k > 0 ? W : -W + 0.05f, ey - 0.50f, z0 + 0.36f, {48, 49, 53, 255});
        b.box(k > 0 ? W - 0.012f : -W, ey - 0.40f, z0 + 0.20f, k > 0 ? W : -W + 0.012f, ey - 0.375f, z0 + 0.34f, CHROME);
        b.box(k > 0 ? W - 0.012f : -W, ey - 0.46f, z0 - 0.26f, k > 0 ? W : -W + 0.012f, ey - 0.29f, z0 + 0.94f, FABRIC);
        b.box(k > 0 ? W - 0.04f : -W, ey - 0.86f, z0 - 0.1f, k > 0 ? W : -W + 0.04f, ey - 0.72f, z0 + 0.5f, {40, 41, 45, 255});
        b.box(k * W - 0.03f, belt - 0.02f, zr, k * W + 0.03f, belt + 0.012f, zd + 0.05f, BLACK_);                       // уплотнитель по низу стёкол
        b.beam({k * (W - 0.08f), yr + 0.005f, zh}, {k * (W - 0.085f), yr + 0.005f, zr + 0.3f}, 0.07f, 0.05f, LINER);    // брус над дверями
        // наружное зеркало
        b.box(k * (W + 0.07f) - 0.012f, ey - 0.25f, zd - 0.2f, k * (W + 0.07f) + 0.012f, ey - 0.20f, zd - 0.14f, BLACK_);
        b.box(k > 0 ? W + 0.06f : -W - 0.26f, ey - 0.25f, zd - 0.20f, k > 0 ? W + 0.26f : -W - 0.06f, ey - 0.12f, zd - 0.13f, s.body);
        g.quad({k * (W + 0.075f), ey - 0.235f, zd - 0.202f}, {k * (W + 0.245f), ey - 0.235f, zd - 0.202f}, {k * (W + 0.245f), ey - 0.135f, zd - 0.202f}, {k * (W + 0.075f), ey - 0.135f, zd - 0.202f}, {0, 0, -1}, {128, 146, 166, 255}, 1);
    }
    b.box(-W, yr, zr, W, yr + 0.05f, zh + 0.02f, LINER);
    b.box(-W + 0.06f, yr - 0.035f, zh - 0.07f, W - 0.06f, yr + 0.01f, zh + 0.05f, LINER);
    b.box(-0.115f, yr - 0.115f, zh - 0.09f, 0.115f, yr - 0.05f, zh - 0.065f, BLACK_);
    b.beam({0, yr - 0.02f, zh - 0.02f}, {0, yr - 0.08f, zh - 0.075f}, 0.02f, 0.02f, BLACK_);
    g.quad({-0.105f, yr - 0.108f, zh - 0.092f}, {0.105f, yr - 0.108f, zh - 0.092f}, {0.105f, yr - 0.057f, zh - 0.092f}, {-0.105f, yr - 0.057f, zh - 0.092f}, {0, 0, -1}, {120, 138, 158, 255}, 1);
    for (int k = -1; k <= 1; k += 2) b.box(k * ex - 0.19f, yr - 0.022f, zh - 0.29f, k * ex + 0.19f, yr - 0.004f, zh - 0.10f, {168, 166, 158, 255});
    b.box(-0.07f, yr - 0.012f, z0 - 0.2f, 0.07f, yr, z0 - 0.02f, {236, 232, 214, 255});                               // плафон
    // сиденья: своё (спинка за спиной) и пассажирское
    auto seat = [&](float sx, float sz, bool head) {
        b.box(sx - 0.25f, 0.26f, sz - 0.28f, sx + 0.25f, ey - 0.80f, sz + 0.26f, FABRIC);
        b.box(sx - 0.17f, ey - 0.80f, sz - 0.24f, sx + 0.17f, ey - 0.785f, sz + 0.24f, FABRIC2);
        Vector3 p[8];
        for (int i = 0; i < 8; i++) p[i] = {sx + ((i & 1) ? 0.24f : -0.24f), (i & 2) ? ey - 0.12f : ey - 0.80f, sz - 0.26f - ((i & 2) ? 0.16f : 0.0f) - ((i & 4) ? 0.0f : 0.11f)};
        b.hull(p, FABRIC);
        for (int i = 0; i < 8; i++) p[i] = {sx + ((i & 1) ? 0.15f : -0.15f), (i & 2) ? ey - 0.16f : ey - 0.76f, sz - 0.26f - ((i & 2) ? 0.16f : 0.0f) + ((i & 4) ? 0.006f : 0.0f)};
        b.hull(p, FABRIC2);
        if (head) { b.box(sx - 0.12f, ey - 0.09f, sz - 0.52f, sx + 0.12f, ey + 0.10f, sz - 0.41f, FABRIC); for (int k = -1; k <= 1; k += 2) b.box(sx + k * 0.06f - 0.008f, ey - 0.13f, sz - 0.475f, sx + k * 0.06f + 0.008f, ey - 0.08f, sz - 0.46f, CHROME); }
    };
    seat(ex, z0 + 0.02f, false);
    seat(-ex, z0 + 0.02f, true);
    if (wall) {
        b.box(-W, 0.26f, zr - 0.04f, W, yr, zr + 0.02f, {72, 74, 79, 255});
    } else {
        const float zb = std::max(zr + 0.30f, z0 - 1.25f);
        b.box(-W + 0.05f, 0.26f, zb - 0.12f, W - 0.05f, ey - 0.78f, zb + 0.42f, FABRIC);
        Vector3 p[8];
        for (int i = 0; i < 8; i++) p[i] = {((i & 1) ? 1.0f : -1.0f) * (W - 0.05f), (i & 2) ? ey - 0.16f : ey - 0.78f, zb - 0.12f - ((i & 2) ? 0.15f : 0.0f) - ((i & 4) ? 0.0f : 0.12f)};
        b.hull(p, FABRIC);
        for (int k = -1; k <= 1; k += 2) b.box(k * W * 0.5f - 0.11f, ey - 0.14f, zb - 0.37f, k * W * 0.5f + 0.11f, ey + 0.02f, zb - 0.28f, FABRIC);
        b.box(-W, 0.26f, zr - 0.04f, W, belt + 0.02f, zr + 0.02f, {66, 68, 73, 255});
        b.box(-W, belt - 0.04f, zr, W, belt, zb - 0.26f, {50, 51, 55, 255});                                           // полка за задним сиденьем
        b.box(-W + 0.08f, yr - 0.03f, zr + 0.25f, W - 0.08f, yr + 0.01f, zr + 0.40f, LINER);
    }
    gB.body = b.make(); gB.glow = g.make();
    buildWheel(0.185f);
    {   // стрелка спидометра и щётка дворника
        B nb; nb.box(-0.003f, -0.008f, -0.004f, 0.003f, 0.046f, -0.002f, {250, 96, 40, 255}); gB.needle = nb.make();
        B wb; wb.box(0, -0.008f, -0.03f, 0.52f, 0.008f, -0.014f, BLACK_); wb.box(0.10f, -0.014f, -0.014f, 0.52f, 0.014f, -0.004f, {14, 14, 15, 255}); gB.wiper = wb.make();
    }
    Vector3 up = Vector3Normalize({0, (yr - belt), (zh - zd)});
    gB.glassUp = up;
    gB.wipA = {ex + 0.12f, belt + 0.035f, zd - 0.02f}; gB.wipB = {ex - 0.52f, belt + 0.035f, zd - 0.02f};
}

// верхняя палуба двухэтажного автобуса: пол, борта со стойками окон, лобовое окно, ряды сидений, поручни
void buildDeck(const State& s) {
    const float W = s.hw - 0.06f, L = s.hl - 0.20f, fy = 2.30f, sill = 3.02f, top = 4.02f, yr = 4.24f;
    const Color wallC{214, 208, 190, 255}, roofC{232, 228, 214, 255}, rail{238, 190, 30, 255}, floorC{70, 72, 78, 255}, dark{40, 42, 46, 255};
    B b, g;
    b.box(-W, fy - 0.06f, -L, W, fy, L, floorC);
    b.box(-0.36f, fy, -L + 1.0f, 0.36f, fy + 0.004f, L - 0.9f, {96, 98, 104, 255});                // дорожка в проходе
    b.box(-W, yr, -L, W, yr + 0.06f, L, roofC);
    for (int k = -1; k <= 1; k += 2) {
        b.box(k > 0 ? W : -W - 0.08f, fy, -L, k > 0 ? W + 0.08f : -W, sill, L, wallC);
        b.box(k > 0 ? W : -W - 0.08f, top, -L, k > 0 ? W + 0.08f : -W, yr, L, wallC);
        b.box(k * W - 0.05f, sill - 0.012f, -L, k * W + 0.05f, sill + 0.02f, L, dark);
        for (float z = -L; z <= L + 0.01f; z += 2 * L / 6.0f) b.box(k * W - 0.04f, sill, z - 0.045f, k * W + 0.04f, top, z + 0.045f, dark);
        b.beam({k * (W - 0.10f), yr - 0.10f, -L + 0.5f}, {k * (W - 0.10f), yr - 0.10f, L - 0.6f}, 0.03f, 0.03f, rail);     // поручень под потолком
        g.box(k * 0.42f - 0.05f, yr - 0.012f, -L + 0.8f, k * 0.42f + 0.05f, yr - 0.002f, L - 0.8f, {255, 250, 232, 255});   // световые линии
    }
    // перед: панель, поручень, стойки лобового окна
    b.box(-W, fy, L, W, sill - 0.10f, L + 0.08f, wallC);
    b.box(-W, top + 0.04f, L, W, yr, L + 0.08f, wallC);
    b.box(-W, sill - 0.14f, L - 0.30f, W, sill - 0.10f, L + 0.02f, dark);
    b.beam({-W + 0.05f, sill + 0.06f, L - 0.30f}, {W - 0.05f, sill + 0.06f, L - 0.30f}, 0.035f, 0.035f, rail);
    for (float x : {-W + 0.05f, 0.0f, W - 0.05f}) b.beam({x, sill - 0.12f, L - 0.30f}, {x, sill + 0.06f, L - 0.30f}, 0.03f, 0.03f, rail);
    for (int k = -1; k <= 1; k += 2) b.box(k * W - 0.06f, sill - 0.1f, L - 0.04f, k * W + 0.06f, top + 0.04f, L + 0.06f, dark);
    b.box(-0.03f, sill - 0.1f, L, 0.03f, top + 0.04f, L + 0.05f, dark);
    // зад: стенка с окном
    b.box(-W, fy, -L - 0.08f, W, sill, -L, wallC); b.box(-W, top, -L - 0.08f, W, yr, -L, wallC);
    // лестница вниз - ограждение справа сзади
    b.box(-W, fy, -L + 0.2f, -W + 0.85f, fy + 0.9f, -L + 0.26f, wallC);
    b.box(-W + 0.82f, fy, -L + 0.2f, -W + 0.88f, fy + 0.9f, -L + 1.7f, wallC);
    b.beam({-W + 0.85f, fy + 0.94f, -L + 0.2f}, {-W + 0.85f, fy + 0.94f, -L + 1.7f}, 0.035f, 0.035f, rail);
    b.box(-W, fy - 0.05f, -L + 0.26f, -W + 0.82f, fy + 0.005f, -L + 1.7f, {18, 18, 20, 255});
    // сиденья: по два с каждой стороны от прохода
    const Color sc = s.seat, sc2{(unsigned char)std::min(255, sc.r + 46), (unsigned char)std::min(255, sc.g + 46), (unsigned char)std::min(255, sc.b + 40), 255};
    int row = 0;
    for (float z = L - 1.32f; z > -L + 0.5f; z -= 0.86f, row++) {
        for (int k = -1; k <= 1; k += 2) {
            if (k < 0 && z < -L + 2.4f) continue;                // место лестницы
            const float x0 = k > 0 ? 0.40f : -W + 0.04f, x1 = k > 0 ? W - 0.04f : -0.40f;
            b.box(x0, fy + 0.40f, z - 0.02f, x1, fy + 0.50f, z + 0.42f, sc);
            b.box(x0 + 0.03f, fy + 0.10f, z + 0.05f, x1 - 0.03f, fy + 0.40f, z + 0.35f, dark);
            Vector3 p[8];
            for (int i = 0; i < 8; i++) p[i] = {(i & 1) ? x1 : x0, (i & 2) ? fy + 1.14f : fy + 0.46f, z - 0.02f - ((i & 2) ? 0.10f : 0.0f) - ((i & 4) ? 0.0f : 0.07f)};
            b.hull(p, sc);
            const float xm = (x0 + x1) * 0.5f;
            for (int q = 0; q < 2; q++) {
                const float a0 = q ? xm + 0.03f : x0 + 0.04f, a1 = q ? x1 - 0.04f : xm - 0.03f;
                for (int i = 0; i < 8; i++) p[i] = {(i & 1) ? a1 : a0, (i & 2) ? fy + 1.08f : fy + 0.56f, z - 0.02f - ((i & 2) ? 0.10f : 0.012f) + ((i & 4) ? 0.006f : 0.0f)};
                b.hull(p, sc2);
            }
            b.beam({x0 + 0.05f, fy + 1.17f, z - 0.155f}, {x1 - 0.05f, fy + 1.17f, z - 0.155f}, 0.03f, 0.03f, rail);        // ручка на спинке
            if (row % 3 == 1) b.beam({k * 0.40f, fy, z - 0.14f}, {k * 0.40f, yr, z - 0.14f}, 0.035f, 0.035f, rail);
        }
    }
    gB.body = b.make(); gB.glow = g.make();
}

// шаг 5.37: салон авиалайнера. Оси: x - влево, y - вверх от пола, z - к носу. Игрок сидит у окна слева, в ряду перед крылом.
// Крыло с двигателем входит в ту же сетку: оно видно в окно позади.
void buildJet(const State&) {
    const float W = 1.78f, P = 0.82f, Y0 = 0.86f, Y1 = 1.34f, WW = 0.34f, CEIL = 2.12f;
    const int R0 = -7, R1 = 6;                                   // ряды: 0 - ряд игрока
    const float Z0 = R0 * P - 0.6f, Z1 = R1 * P + 1.3f;
    const Color wall{226, 228, 230, 255}, wall2{206, 210, 214, 255}, bin{236, 237, 238, 255}, carpet{52, 62, 92, 255}, aisle{70, 80, 112, 255},
                seat{38, 58, 110, 255}, seat2{58, 82, 142, 255}, head{222, 226, 232, 255}, grey{120, 124, 130, 255}, dark{44, 46, 52, 255},
                wingC{196, 200, 206, 255}, eng{232, 234, 238, 255}, lip{150, 154, 160, 255};
    B b, g;
    b.box(-W, -0.05f, Z0, W, 0, Z1, carpet);
    b.box(-0.27f, 0, Z0, 0.27f, 0.004f, Z1, aisle);
    g.box(-0.29f, 0.004f, Z0, -0.27f, 0.012f, Z1, {250, 236, 170, 255}); g.box(0.27f, 0.004f, Z0, 0.29f, 0.012f, Z1, {250, 236, 170, 255});      // световая дорожка
    for (int k = -1; k <= 1; k += 2) {
        auto X = [&](float a, float c) { return std::pair<float, float>{std::min(k * a, k * c), std::max(k * a, k * c)}; };
        auto bx = [&](float xa, float xb, float y0, float y1, float z0, float z1, Color c) { auto q = X(xa, xb); b.box(q.first, y0, z0, q.second, y1, z1, c); };
        bx(W, W + 0.10f, 0, Y0, Z0, Z1, wall2);                                       // борт под окнами
        bx(W - 0.05f, W, 0, 0.18f, Z0, Z1, grey);                                     // короб вдоль пола
        bx(W, W + 0.10f, Y1, 1.62f, Z0, Z1, wall);                                    // борт над окнами
        for (int r = R0; r <= R1 + 1; r++) {                                          // простенки между окнами; окно чуть впереди плеча
            const float zc = r * P + 0.30f, za = zc - P + WW * 0.5f, zb = zc - WW * 0.5f;
            bx(W, W + 0.10f, Y0, Y1, std::max(Z0, za), std::min(Z1, zb), wall);
            if (r <= R1) {                                                            // рамка окна и шторка, поднятая наполовину через одно
                bx(W - 0.02f, W, Y0 - 0.03f, Y0, zc - WW * 0.5f - 0.03f, zc + WW * 0.5f + 0.03f, wall2); bx(W - 0.02f, W, Y1, Y1 + 0.03f, zc - WW * 0.5f - 0.03f, zc + WW * 0.5f + 0.03f, wall2);
                bx(W - 0.02f, W, Y0, Y1, zc - WW * 0.5f - 0.03f, zc - WW * 0.5f, wall2); bx(W - 0.02f, W, Y0, Y1, zc + WW * 0.5f, zc + WW * 0.5f + 0.03f, wall2);
                if (r != 0 && (r * 7 + (k > 0 ? 0 : 3)) % 5 == 0) bx(W + 0.02f, W + 0.04f, Y1 - 0.20f, Y1, zc - WW * 0.5f, zc + WW * 0.5f, {214, 216, 220, 255});
            }
        }
        {   // скругление борта к потолку и багажная полка
            Vector3 p[8];
            for (int i = 0; i < 8; i++) { const bool up = i & 2, out = i & 1; p[i] = {k * (up ? (out ? W - 0.30f : W - 0.36f) : (out ? W + 0.10f : W + 0.0f)), up ? 1.98f : 1.62f, (i & 4) ? Z1 : Z0}; }
            b.hull(p, wall);
            for (int i = 0; i < 8; i++) { const bool up = i & 2, in = i & 1; p[i] = {k * (in ? (up ? 0.52f : 0.62f) : W - 0.20f), up ? 2.02f : 1.64f, (i & 4) ? Z1 : Z0}; }
            b.hull(p, bin);
            for (int r = R0; r <= R1 + 1; r += 2) bx(0.60f, 0.64f, 1.66f, 2.0f, r * P - 0.015f, r * P + 0.015f, grey);       // стыки крышек
            bx(0.62f, W - 0.22f, 1.60f, 1.64f, Z0, Z1, wall2);                         // панель над креслами: лампы и обдув
            for (int r = R0; r <= R1; r++) { auto q = X(0.95f, 1.25f); g.box(q.first, 1.594f, r * P + 0.10f, q.second, 1.60f, r * P + 0.16f, {255, 244, 214, 255}); }
        }
        g.box(k * 0.40f - 0.05f, CEIL - 0.012f, Z0, k * 0.40f + 0.05f, CEIL - 0.002f, Z1, {255, 250, 236, 255});      // свет вдоль потолка
        // кресла: три в ряд
        for (int r = R0; r <= R1; r++) {
            const float z = r * P;
            for (int j = 0; j < 3; j++) {
                const float xc = 0.52f + 0.47f * j, x0 = xc - 0.215f, x1 = xc + 0.215f;
                bx(x0, x1, 0.36f, 0.47f, z - 0.02f, z + 0.44f, seat);                                   // подушка
                bx(x0 + 0.04f, x1 - 0.04f, 0.10f, 0.36f, z + 0.04f, z + 0.36f, dark);
                Vector3 p[8];                                                                             // спинка с наклоном
                for (int i = 0; i < 8; i++) { const bool up = i & 2; p[i] = {k * ((i & 1) ? x1 : x0), up ? 1.16f : 0.42f, z - 0.02f - (up ? 0.14f : 0.0f) - ((i & 4) ? 0.0f : 0.085f)}; }
                b.hull(p, seat);
                for (int i = 0; i < 8; i++) { const bool up = i & 2; p[i] = {k * ((i & 1) ? x1 - 0.03f : x0 + 0.03f), up ? 1.22f : 0.96f, z - 0.115f - (up ? 0.05f : 0.0f) - ((i & 4) ? -0.012f : 0.10f)}; }
                b.hull(p, head);                                                                          // подголовник с салфеткой
                for (int i = 0; i < 8; i++) { const bool up = i & 2; p[i] = {k * ((i & 1) ? x1 - 0.05f : x0 + 0.05f), up ? 0.90f : 0.52f, z - 0.02f - (up ? 0.105f : 0.02f) + ((i & 4) ? 0.012f : 0.0f)}; }
                b.hull(p, seat2);
                // тыл спинки: столик и карман (видны сидящему сзади)
                for (int i = 0; i < 8; i++) { const bool up = i & 2; p[i] = {k * ((i & 1) ? x1 - 0.04f : x0 + 0.04f), up ? 0.98f : 0.72f, z - 0.105f - (up ? 0.115f : 0.065f) - ((i & 4) ? 0.0f : 0.022f)}; }
                b.hull(p, grey);
                bx(xc - 0.03f, xc + 0.03f, 0.985f, 1.01f, z - 0.262f, z - 0.235f, dark);
                bx(x0 + 0.05f, x1 - 0.05f, 0.44f, 0.66f, z - 0.20f, z - 0.165f, dark);
            }
            for (int j = 0; j <= 3; j++) bx(0.52f - 0.235f + 0.47f * j - 0.022f, 0.52f - 0.235f + 0.47f * j + 0.022f, 0.56f, 0.61f, z + 0.0f, z + 0.40f, grey);      // подлокотники
        }
        // крыло и двигатель (снаружи)
        {
            Vector3 p[8];
            const float zr = -1.2f, cr = 5.6f, zt = -8.4f, ct = 1.7f, xr = W + 0.15f, xt = 16.0f, yr = 0.02f, yt = 0.92f;
            for (int i = 0; i < 8; i++) { const bool tip = i & 1, up = i & 2, lead = i & 4; p[i] = {k * (tip ? xt : xr), (tip ? yt : yr) + (up ? (tip ? 0.10f : 0.42f) : 0.0f) * (lead ? 0.55f : 0.25f), (tip ? zt : zr) - (lead ? 0.0f : (tip ? ct : cr))}; }
            b.hull(p, wingC);
            for (int i = 0; i < 8; i++) { const bool up = i & 2, lead = i & 4; p[i] = {k * (xt + ((i & 1) ? 0.10f : -0.02f)), yt + (up ? 1.25f : 0.0f), zt - (lead ? (up ? 0.9f : 0.0f) : (up ? 1.5f : ct))}; }
            b.hull(p, {40, 86, 170, 255});                                                               // законцовка в цвет авиакомпании
            const float ex = W + 3.9f, ey = -1.05f, ez0 = -2.2f;
            for (int sgm = 0; sgm < 10; sgm++) {
                const float a0 = 2 * PI * sgm / 10, a1 = 2 * PI * (sgm + 1) / 10, R = 0.98f, Rb = 0.72f, len = 3.6f;
                Vector3 f0{k * (ex + R * std::cos(a0)), ey + R * std::sin(a0), ez0 + 1.6f}, f1{k * (ex + R * std::cos(a1)), ey + R * std::sin(a1), ez0 + 1.6f};
                Vector3 r0{k * (ex + Rb * std::cos(a0)), ey + Rb * std::sin(a0), ez0 + 1.6f - len}, r1{k * (ex + Rb * std::cos(a1)), ey + Rb * std::sin(a1), ez0 + 1.6f - len};
                const float am = (a0 + a1) * 0.5f;
                b.quad(f0, f1, r1, r0, {k * std::cos(am), std::sin(am), 0}, eng);
                b.tri(f0, f1, {k * ex, ey, ez0 + 1.45f}, lip); b.tri(f1, f0, {k * ex, ey, ez0 + 1.45f}, lip);
            }
            bx(ex - 0.12f, ex + 0.12f, ey + 0.9f, 0.25f, ez0 - 1.4f, ez0 + 0.9f, wingC);                 // пилон
        }
    }
    b.box(-0.5f, CEIL, Z0, 0.5f, CEIL + 0.05f, Z1, wall);                                               // потолок над проходом
    b.box(-0.62f, 2.0f, Z0, -0.5f, CEIL + 0.05f, Z1, wall); b.box(0.5f, 2.0f, Z0, 0.62f, CEIL + 0.05f, Z1, wall);
    // перегородки спереди и сзади, проём прохода со шторкой
    for (float z : {Z0, Z1}) {
        const float za = z == Z0 ? z - 0.08f : z, zb = z == Z0 ? z : z + 0.08f;
        b.box(-W - 0.1f, 0, za, -0.36f, CEIL + 0.05f, zb, wall2); b.box(0.36f, 0, za, W + 0.1f, CEIL + 0.05f, zb, wall2);
        b.box(-0.36f, 1.96f, za, 0.36f, CEIL + 0.05f, zb, wall2);
        b.box(-0.36f, 0, za + (z == Z0 ? -0.3f : 0.3f), 0.36f, 1.96f, zb + (z == Z0 ? -0.3f : 0.3f), {44, 62, 120, 255});
    }
    g.box(-0.22f, 1.99f, Z1 - 0.01f, 0.22f, 2.07f, Z1, {120, 255, 150, 255});                             // табло «выход»
    gB.body = b.make(); gB.glow = g.make();
}

// открытый транспорт (гольф-кар, скутер, катер): модель остаётся на месте, добавляется только руль
void buildOpen(const State& s) {
    gB.tilt = 0.55f;
    gB.hub = {s.ex, s.wheelY, s.wheelZ};
    B b;
    if (s.wheelR > 0.01f) b.beam({s.ex, s.wheelY - 0.30f, s.wheelZ + 0.20f}, Vector3Add(gB.hub, {0, -0.015f, 0.02f}), 0.05f, 0.05f, {40, 41, 45, 255});
    gB.body = b.make();
    if (s.wheelR > 0.01f) buildWheel(s.wheelR);
}

void ensure(const State& s) {
    unsigned col = (unsigned)s.body.r | ((unsigned)s.body.g << 8) | ((unsigned)s.body.b << 16) | ((unsigned)s.seat.r << 24);
    if (gB.ok && gB.kind == s.kind && gB.hw == s.hw && gB.hl == s.hl && gB.h == s.h && gB.z0k == s.z0k && gB.rear == s.rear && gB.col == col && gB.wy == s.wheelY && gB.wz == s.wheelZ) return;
    freeMesh(gB.body); freeMesh(gB.glow); freeMesh(gB.wheel); freeMesh(gB.needle); freeMesh(gB.wiper);
    gB.ok = true; gB.kind = s.kind; gB.hw = s.hw; gB.hl = s.hl; gB.h = s.h; gB.z0k = s.z0k; gB.rear = s.rear; gB.col = col; gB.wy = s.wheelY; gB.wz = s.wheelZ;
    if (s.kind == CAR) buildCar(s); else if (s.kind == DECK) buildDeck(s); else if (s.kind == JET) buildJet(s); else buildOpen(s);
}

Matrix basis(Vector3 X, Vector3 Y, Vector3 Z, Vector3 T) {
    Matrix m = MatrixIdentity();
    m.m0 = X.x; m.m1 = X.y; m.m2 = X.z; m.m4 = Y.x; m.m5 = Y.y; m.m6 = Y.z; m.m8 = Z.x; m.m9 = Z.y; m.m10 = Z.z; m.m12 = T.x; m.m13 = T.y; m.m14 = T.z;
    return m;
}

}

Vector3 eyeLocal(const State& s) {
    if (s.kind == DECK) return {0.66f, 3.47f, s.hl - 1.42f};
    if (s.kind == OPEN) return {s.ex, s.ey, s.ez};
    if (s.kind == JET) return {1.40f, 1.13f, 0.10f};
    return {std::min(0.38f, (s.hw - 0.04f) * 0.45f) * s.side, std::clamp(s.h - 0.27f, 1.0f, 1.72f), s.hl * s.z0k};
}

Vector3 eye(const State& s) {
    Vector3 e = eyeLocal(s);
    return Vector3Transform(e, MatrixMultiply(MatrixMultiply(MatrixRotateX(-s.pitch), MatrixRotateY(s.ang)), MatrixTranslate(s.x, s.y, s.z)));
}

void draw(const State& s, Matrix view, Matrix sceneProj, float light, float timeSec) {
    ensure(s);
    if (!gMatOk) { gMat = LoadMaterialDefault(); gMatOk = true; }
    // своя проекция: близкая плоскость 4 см, глубина сжата к самому началу буфера - салон всегда поверх улицы
    const double fovy = 2.0 * std::atan(1.0 / sceneProj.m5), aspect = sceneProj.m5 / sceneProj.m0;
    Matrix P = MatrixPerspective(fovy, aspect, 0.04, 60.0);
    P.m2 = 0.02f * P.m2 - 0.98f * P.m3; P.m6 = 0.02f * P.m6 - 0.98f * P.m7; P.m10 = 0.02f * P.m10 - 0.98f * P.m11; P.m14 = 0.02f * P.m14 - 0.98f * P.m15;
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION); rlPushMatrix(); rlLoadIdentity(); rlMultMatrixf(MatrixToFloatV(P).v);
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity(); rlMultMatrixf(MatrixToFloatV(view).v);
    rlEnableDepthTest(); rlEnableBackfaceCulling();
    const Matrix M = MatrixMultiply(MatrixMultiply(MatrixRotateX(-s.pitch), MatrixRotateY(s.ang)), MatrixTranslate(s.x, s.y, s.z));
    const float k = 0.20f + 0.80f * std::clamp(light, 0.0f, 1.0f);
    const Color tint{(unsigned char)(255 * k), (unsigned char)(255 * std::min(1.0f, k * 1.02f)), (unsigned char)(255 * std::min(1.0f, k * 1.10f)), 255};
    const float gk = 0.62f + 0.38f * std::clamp(light, 0.0f, 1.0f);
    const Color gtint{(unsigned char)(255 * gk), (unsigned char)(255 * gk), (unsigned char)(255 * gk), 255};
    auto put = [&](const Mesh& m, const Matrix& t, Color c) { if (m.vertexCount > 0) { gMat.maps[MATERIAL_MAP_DIFFUSE].color = c; DrawMesh(m, gMat, t); } };
    put(gB.body, M, tint);
    put(gB.glow, M, gtint);
    if (gB.wheel.vertexCount > 0) {
        const float t = gB.tilt;
        Matrix W = basis({-1, 0, 0}, {0, std::cos(t), std::sin(t)}, {0, std::sin(t), -std::cos(t)}, gB.hub);
        put(gB.wheel, MatrixMultiply(MatrixMultiply(MatrixRotateZ(-s.steer * 1.5f), W), M), tint);
    }
    if (s.kind == CAR) {
        Matrix G = basis({-1, 0, 0}, {0, 1, 0}, {0, 0, -1}, gB.gauge);
        float a = 2.3f - 4.6f * std::clamp(std::fabs(s.speed) / std::max(1.0f, s.vmax * 1.15f), 0.0f, 1.0f);
        put(gB.needle, MatrixMultiply(MatrixMultiply(MatrixRotateZ(a), G), M), gtint);
        Vector3 up = gB.glassUp, X{-1, 0, 0}, Z = Vector3CrossProduct(X, up);
        float ph = 0.5f - 0.5f * std::cos(timeSec * 5.2f);
        float ang = (4.0f + 92.0f * ph * std::clamp(s.wiper, 0.0f, 1.0f)) * DEG2RAD;
        for (Vector3 piv : {gB.wipA, gB.wipB}) put(gB.wiper, MatrixMultiply(MatrixMultiply(MatrixRotateZ(ang), basis(X, up, Z, piv)), M), tint);
    }
    rlDrawRenderBatchActive();
    rlMatrixMode(RL_PROJECTION); rlPopMatrix();
    rlMatrixMode(RL_MODELVIEW); rlLoadIdentity();
    rlDisableDepthTest();
}

}
