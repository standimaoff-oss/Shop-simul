// ShopSim - шаг 5.16: уличная жизнь. Музыканты стоят на бойких местах с конца весны до конца лета, играют и поют
// (музыка синтезируется в snd.cpp), им можно бросить денег. Собаки гуляют с прохожими на поводках: бегают вокруг
// хозяина, принюхиваются, тянут вперёд, прыгают.
#include "life.h"
#include "hall.h"
#include "snow.h"
#include "city.h"
#include "geo.h"
#include "shop.h"
#include "snd.h"
#include "traffic.h"
#include "berlin.h"
#include "beijing.h"
#include "plat.h"
#include "ui_theme.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace life {
namespace {
const City* gCity = nullptr;
unsigned hashU(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
float frand(unsigned& s) { s = s * 1664525u + 1013904223u; return ((s >> 8) & 0xFFFFFF) / 16777216.0f; }

struct Spot { float x, z, ang; };
struct Busker {
    int spot = 0, kind = 0, sex = 0; unsigned look = 1;
    float x = 0, z = 0, ang = 0;
    int coins = 3; float thanks = 0, t = 0;
    int listeners = 0;
};
std::vector<Spot> gSpots;
std::vector<Busker> gBusk;
int gDay = -999; bool gSeasonOn = false;
int gNear = -1; float gNearD = 1e9f;
Rectangle gBtn = {0, 0, 0, 0};
std::string gSay; float gSayT = 0;
int gGiven = 0;

struct Dog {
    float x = 0, z = 0, vx = 0, vz = 0, yaw = 0, hop = 0, hopV = 0, phase = 0, wag = 0;
    float tx = 0, tz = 0;          // цель в осях хозяина: вперёд, вбок
    float think = 0; int mode = 0; // 0 бежит к цели, 1 принюхивается, 2 прыгает на хозяина, 3 кружит
    float size = 1; int breed = 0; unsigned seed = 1;
    Vector3 owner{0, 0, 0}; float ownerAng = 0;
    int seen = 0; bool init = false; float bark = 4;
    int clip = 0, pclip = 0; float ct = 0, pct = 0, mix = 1;      // шаг 5.17: анимация модели - клип, прежний клип, переход
};
std::map<unsigned, Dog> gDogs;
int gFrame = 0;
std::vector<DynChunk> gMesh;
Busker gDbgBusk; bool gDbgOn = false;
ppl::Inst gDbgOwner; bool gDbgDog = false;

bool isOwner(const ppl::Inst& in) { return !in.inside && !in.old && in.prop == 0 && in.pos.y < 0.2f && hashU(in.look * 2654435761u + 77u) % 9 == 0; }

void pickDay(int day) {
    gBusk.clear();
    if (gSpots.empty()) return;
    unsigned s = hashU((unsigned)day * 7919u + 31u);
    std::vector<int> order(gSpots.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
    for (size_t i = order.size(); i > 1; i--) std::swap(order[i - 1], order[(size_t)(frand(s) * i) % i]);
    int n = std::min((int)order.size(), 3 + (int)(frand(s) * 3));
    for (int i = 0; i < n; i++) {
        Busker b;
        b.spot = order[i]; b.x = gSpots[b.spot].x; b.z = gSpots[b.spot].z; b.ang = gSpots[b.spot].ang;
        b.kind = (int)(frand(s) * 3) % 3;
        b.sex = b.kind == snd::M_ACCORDION ? 0 : (frand(s) < 0.3f ? 1 : 0);
        b.look = hashU(s + i * 13u) | 1u;
        b.coins = 2 + (int)(frand(s) * 6);
        b.listeners = (int)(frand(s) * 3.4f);
        gBusk.push_back(b);
    }
}

// ------------------------------------------------------------------ собака
void dogStep(Dog& d, float dt, float time) {
    unsigned& s = d.seed;
    float fx = std::sin(d.ownerAng), fz = std::cos(d.ownerAng), rx = fz, rz = -fx;      // хозяин смотрит вдоль (fx, fz)
    const float leash = 2.1f;
    if (!d.init) {
        d.init = true;
        d.tx = 1.2f; d.tz = (frand(s) < 0.5f ? -1 : 1) * 0.7f;
        d.x = d.owner.x + fx * d.tx + rx * d.tz; d.z = d.owner.z + fz * d.tx + rz * d.tz;
        d.yaw = d.ownerAng; d.think = 0.5f;
    }
    d.think -= dt;
    if (d.think <= 0) {
        float r = frand(s);
        if (r < 0.40f)      { d.mode = 0; d.tx = 0.9f + frand(s) * 1.1f; d.tz = (frand(s) * 2 - 1) * 1.5f; d.think = 0.7f + frand(s) * 1.6f; }      // вперёд и в сторону
        else if (r < 0.62f) { d.mode = 1; d.think = 1.0f + frand(s) * 1.8f; }                                                                 // принюхаться к земле
        else if (r < 0.74f) { d.mode = 2; d.tx = 0.55f; d.tz = (frand(s) < 0.5f ? -1 : 1) * 0.25f; d.think = 1.2f + frand(s) * 0.8f; }       // прыгать на хозяина
        else if (r < 0.90f) { d.mode = 3; d.think = 1.6f + frand(s) * 1.4f; d.tz = frand(s) < 0.5f ? -1.0f : 1.0f; }                          // обежать кругом
        else                { d.mode = 0; d.tx = -0.6f - frand(s) * 0.8f; d.tz = (frand(s) * 2 - 1) * 1.2f; d.think = 0.8f + frand(s); }       // отстать и догонять
    }
    float gx, gz, vmax = 3.6f;
    if (d.mode == 3) {                              // круг вокруг хозяина
        float a = time * 2.6f * d.tz + (d.seed & 7);
        gx = d.owner.x + std::sin(a) * 1.35f; gz = d.owner.z + std::cos(a) * 1.35f; vmax = 4.4f;
    } else if (d.mode == 1) { gx = d.x; gz = d.z; }
    else { gx = d.owner.x + fx * d.tx + rx * d.tz; gz = d.owner.z + fz * d.tx + rz * d.tz; }
    float dx = gx - d.x, dz = gz - d.z, dist = std::hypot(dx, dz);
    float want = d.mode == 1 ? 0.0f : std::min(vmax, dist * 3.2f);
    float wx = dist > 1e-3f ? dx / dist * want : 0, wz = dist > 1e-3f ? dz / dist * want : 0;
    float k = std::min(1.0f, dt * 7.0f);
    d.vx += (wx - d.vx) * k; d.vz += (wz - d.vz) * k;
    d.x += d.vx * dt; d.z += d.vz * dt;
    // поводок: дальше его длины не уйти - собаку тянет за хозяином
    float ox = d.x - d.owner.x, oz = d.z - d.owner.z, od = std::hypot(ox, oz);
    if (od > leash) { d.x = d.owner.x + ox / od * leash; d.z = d.owner.z + oz / od * leash; if (d.mode == 1) d.think = std::min(d.think, 0.15f); }
    if (od < 0.38f && od > 1e-3f) { d.x = d.owner.x + ox / od * 0.38f; d.z = d.owner.z + oz / od * 0.38f; }
    if (gCity && gCity->insideBuilding(d.x, d.z)) { d.x = d.owner.x + rx * 0.5f; d.z = d.owner.z + rz * 0.5f; }
    float sp = std::hypot(d.vx, d.vz);
    float ty = sp > 0.25f ? std::atan2(d.vx, d.vz) : (d.mode == 2 ? std::atan2(d.owner.x - d.x, d.owner.z - d.z) : d.yaw);
    float da = std::remainder(ty - d.yaw, 2 * PI);
    d.yaw += da * std::min(1.0f, dt * 9.0f);
    d.phase += dt * (4.0f + sp * 5.5f) / std::max(0.6f, d.size);
    d.wag += dt * (d.mode == 2 ? 22.0f : d.mode == 1 ? 6.0f : 13.0f);
    // прыжки: в игре с хозяином и просто на бегу
    if (d.hop <= 0 && d.hopV <= 0) {
        if (d.mode == 2 && sp < 0.8f) d.hopV = 2.3f + frand(s) * 0.8f;
        else if (sp > 2.8f && frand(s) < dt * 1.2f) d.hopV = 1.7f;
    }
    if (d.hop > 0 || d.hopV > 0) { d.hop += d.hopV * dt; d.hopV -= 9.8f * dt; if (d.hop <= 0) { d.hop = 0; d.hopV = 0; } }
}

// ---- шаг 5.17: модели собак (Quaternius, CC0; tools/make_dogs.py): скелет, клипы «стоит, идёт, бежит, прыгает, нюхает»
struct DogModel {
    struct V { float p[3]; unsigned char j[4], w[4], role, pad[3]; };
    int nV = 0, nT = 0, nJ = 0, neck = 0, head = 0;
    float neckB[3] = {0, 0, 0}, headB[3] = {0, 0, 0}, neckR = 0.1f;
    std::vector<V> v; std::vector<unsigned short> idx;
    struct Clip { int n = 0; float fps = 10; std::vector<float> m; };
    std::vector<Clip> clips;
    bool ok = false;
};
DogModel gDogM[2];
int gDbgBreed = 0;
enum { DC_IDLE = 0, DC_WALK, DC_RUN, DC_JUMP, DC_SNIFF };

bool loadDog(DogModel& M, const std::string& path) {
    std::vector<unsigned char> b;
    if (!plat::readBytes(path, b) || b.size() < 64 || memcmp(b.data(), "SDG1", 4) != 0) return false;
    size_t o = 4;
    auto rd = [&](void* dst, size_t n) { if (o + n > b.size()) return false; memcpy(dst, b.data() + o, n); o += n; return true; };
    unsigned h[6]; float f[7]; unsigned char cols[20];
    if (!rd(h, sizeof h) || !rd(f, sizeof f) || !rd(cols, 20)) return false;
    if (h[0] > 20000 || h[1] > 20000 || h[2] > 64 || h[3] < 5 || h[3] > 16) return false;
    M.nV = (int)h[0]; M.nT = (int)h[1]; M.nJ = (int)h[2]; M.neck = (int)h[4]; M.head = (int)h[5];
    for (int i = 0; i < 3; i++) { M.neckB[i] = f[i]; M.headB[i] = f[3 + i]; }
    M.neckR = f[6];
    M.v.resize(M.nV); M.idx.resize((size_t)M.nT * 3);
    if (!rd(M.v.data(), sizeof(DogModel::V) * M.nV) || !rd(M.idx.data(), 2 * M.idx.size())) return false;
    M.clips.resize(h[3]);
    for (DogModel::Clip& c : M.clips) {
        unsigned n; float fps;
        if (!rd(&n, 4) || !rd(&fps, 4) || n < 1 || n > 400) return false;
        c.n = (int)n; c.fps = fps; c.m.resize((size_t)n * M.nJ * 12);
        if (!rd(c.m.data(), c.m.size() * 4)) return false;
    }
    for (unsigned short i : M.idx) if (i >= M.nV) return false;
    for (const DogModel::V& q : M.v) for (int k = 0; k < 4; k++) if (q.j[k] >= M.nJ) return false;
    M.ok = true;
    return true;
}

// поза: матрицы костей клипа в момент t (между кадрами - линейно), петля
void dogPose(const DogModel& M, int clip, float t, std::vector<float>& out) {
    const DogModel::Clip& c = M.clips[std::clamp(clip, 0, (int)M.clips.size() - 1)];
    float f = t * c.fps;
    f -= std::floor(f / c.n) * c.n;
    int i0 = std::min((int)f, c.n - 1), i1 = (i0 + 1) % c.n;
    float k = f - i0;
    size_t n = (size_t)M.nJ * 12;
    out.resize(n);
    const float* a = c.m.data() + i0 * n; const float* b = c.m.data() + i1 * n;
    for (size_t i = 0; i < n; i++) out[i] = a[i] + (b[i] - a[i]) * k;
}

void dogAnim(Dog& d, float dt) {
    float sp = std::hypot(d.vx, d.vz);
    int want = d.hop > 0.02f ? DC_JUMP : (d.mode == 1 && sp < 0.5f) ? DC_SNIFF : sp > 2.4f ? DC_RUN : sp > 0.25f ? DC_WALK : DC_IDLE;
    if (want == DC_WALK && d.clip == DC_RUN && sp > 1.9f) want = DC_RUN;       // без дёрганья на границе шага и бега
    if (want != d.clip) { d.pclip = d.clip; d.pct = d.ct; d.clip = want; d.ct = want == DC_JUMP ? 0.2f : frand(d.seed) * (want == DC_SNIFF ? 2.0f : 0.0f); d.mix = 0; }
    float rate = want == DC_WALK ? std::clamp(sp / (1.25f * d.size), 0.7f, 2.2f) : want == DC_RUN ? std::clamp(sp / (4.4f * d.size), 0.75f, 1.5f) : 1.0f;
    d.ct += dt * rate;
    d.mix = std::min(1.0f, d.mix + dt * 7.0f);
}

void leashMesh(MeshBuilder& mb, const Dog& d, Vector3 col) {
    float ofx = std::sin(d.ownerAng), ofz = std::cos(d.ownerAng);
    Vector3 hand = {d.owner.x + ofz * 0.24f + ofx * 0.05f, 0.86f, d.owner.z - ofx * 0.24f + ofz * 0.05f};
    float slack = std::max(0.0f, 2.3f - Vector3Distance(hand, col)) * 0.28f;
    mb.set(L_3D, M_WHITE, {40, 40, 44, 255});
    Vector3 prev = hand;
    for (int k = 1; k <= 5; k++) {
        float t = k / 5.0f;
        Vector3 q = Vector3Lerp(hand, col, t);
        q.y -= std::sin(t * PI) * slack;
        q.y = std::max(q.y, 0.03f);
        mb.beam(prev, q, 0.014f, 0.014f);
        prev = q;
    }
}

bool dogModelMesh(MeshBuilder& mb, const Dog& d) {
    const bool husky = d.breed % 8 < 4;
    const DogModel& M = gDogM[husky ? 0 : 1];
    if (!M.ok) return false;
    // окрасы: основная шерсть и светлая (грудь, морда, лапы)
    static const Color COAT[8][2] = {{{92, 96, 104, 255}, {236, 234, 228, 255}}, {{36, 34, 36, 255}, {232, 230, 226, 255}}, {{152, 94, 54, 255}, {238, 228, 212, 255}}, {{232, 228, 220, 255}, {246, 244, 240, 255}},
                                     {{198, 124, 60, 255}, {240, 226, 200, 255}}, {{42, 36, 34, 255}, {200, 150, 96, 255}}, {{226, 200, 160, 255}, {244, 236, 220, 255}}, {{122, 80, 50, 255}, {214, 180, 140, 255}}};
    const Color role[6] = {COAT[d.breed % 8][0], {24, 22, 22, 255}, COAT[d.breed % 8][1], {12, 12, 12, 255}, {224, 224, 224, 255}, {34, 22, 14, 255}};
    static std::vector<float> A, B;
    static std::vector<Vector3> P;
    dogPose(M, d.clip, d.ct, A);
    if (d.mix < 1.0f) { dogPose(M, d.pclip, d.pct, B); for (size_t i = 0; i < A.size(); i++) A[i] = B[i] + (A[i] - B[i]) * d.mix; }
    const float S = (husky ? 0.92f : 0.70f) * d.size;
    const bool beg = d.mode == 2 && d.hop > 0.02f;                // прыгает на хозяина: перед выше
    const float pitch = beg ? std::min(0.5f, d.hop * 1.6f) : 0.0f, cp = std::cos(pitch), sn = std::sin(pitch);
    const float cy = std::cos(d.yaw), sy = std::sin(d.yaw);
    auto world = [&](float x, float y, float z) {
        float zz = z + 0.32f, y2 = y * cp + zz * sn, z2 = zz * cp - y * sn - 0.32f;      // наклон вокруг задних лап
        x *= S; y2 *= S; z2 *= S;
        return Vector3{d.x + x * cy + z2 * sy, d.hop + y2, d.z + z2 * cy - x * sy};
    };
    auto bone = [&](int j, const float* q) {
        const float* m = A.data() + (size_t)j * 12;
        return world(m[0] * q[0] + m[1] * q[1] + m[2] * q[2] + m[3], m[4] * q[0] + m[5] * q[1] + m[6] * q[2] + m[7], m[8] * q[0] + m[9] * q[1] + m[10] * q[2] + m[11]);
    };
    P.resize(M.nV);
    for (int i = 0; i < M.nV; i++) {
        const DogModel::V& v = M.v[i];
        float x = 0, y = 0, z = 0;
        for (int k = 0; k < 4; k++) {
            if (!v.w[k]) continue;
            const float* m = A.data() + (size_t)v.j[k] * 12; float w = v.w[k] * (1.0f / 255.0f);
            x += w * (m[0] * v.p[0] + m[1] * v.p[1] + m[2] * v.p[2] + m[3]);
            y += w * (m[4] * v.p[0] + m[5] * v.p[1] + m[6] * v.p[2] + m[7]);
            z += w * (m[8] * v.p[0] + m[9] * v.p[1] + m[10] * v.p[2] + m[11]);
        }
        P[i] = world(x, y, z);
    }
    mb.set(L_3D, M_WHITE, WHITE);
    for (int t = 0; t < M.nT; t++) {
        int ia = M.idx[t * 3], ib = M.idx[t * 3 + 1], ic = M.idx[t * 3 + 2];
        Vector3 n = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(P[ib], P[ia]), Vector3Subtract(P[ic], P[ia])));
        Color c = role[std::min<int>(M.v[ia].role, 5)];
        mb.triN(P[ia], P[ib], P[ic], n, n, n, {0, 0}, {0, 0}, {0, 0}, c, c, c);
    }
    // ошейник на шее и поводок от него
    Vector3 nk = bone(M.neck, M.neckB), hd = bone(M.head, M.headB);
    Vector3 dir = Vector3Normalize(Vector3Subtract(hd, nk));
    Vector3 mid = Vector3Add(nk, Vector3Scale(dir, 0.045f * S));
    float cw = M.neckR * S * 2.25f;
    mb.set(L_3D, M_WHITE, {190, 40, 40, 255});
    mb.beam(Vector3Subtract(mid, Vector3Scale(dir, 0.022f * S)), Vector3Add(mid, Vector3Scale(dir, 0.022f * S)), cw, cw);
    leashMesh(mb, d, {mid.x, mid.y + cw * 0.5f, mid.z});
    return true;
}

void dogMesh(MeshBuilder& mb, const Dog& d, float time) {
    if (dogModelMesh(mb, d)) return;                               // нет файлов моделей - прежняя собака из брусков
    static const Color COAT[8][2] = {{{232, 226, 214, 255}, {232, 226, 214, 255}}, {{38, 34, 32, 255}, {38, 34, 32, 255}}, {{150, 96, 52, 255}, {110, 68, 36, 255}}, {{214, 168, 96, 255}, {226, 190, 130, 255}},
                                     {{120, 120, 124, 255}, {220, 220, 218, 255}}, {{40, 34, 30, 255}, {168, 110, 60, 255}}, {{236, 232, 224, 255}, {60, 50, 44, 255}}, {{176, 132, 84, 255}, {236, 228, 214, 255}}};
    const Color c0 = COAT[d.breed % 8][0], c1 = COAT[d.breed % 8][1];
    const float S = d.size, len = 0.56f * S, hgt = (d.breed % 3 == 1 ? 0.24f : 0.36f) * S, wid = 0.19f * S;     // каждая третья - коротколапая
    const float fx = std::sin(d.yaw), fz = std::cos(d.yaw), rx = fz, rz = -fx;
    const float sp = std::hypot(d.vx, d.vz);
    const bool sniff = d.mode == 1 && sp < 0.5f, beg = d.mode == 2 && d.hop > 0.02f;
    float bob = std::fabs(std::sin(d.phase)) * 0.025f * S * std::min(1.0f, sp);
    float yb = hgt + bob + d.hop;                                  // спина сзади
    float yf = yb + (beg ? 0.22f * S : 0.0f) - (sniff ? 0.07f * S : 0.0f);          // и спереди: в прыжке на хозяина перед выше, при обнюхивании ниже
    auto P = [&](float f, float y, float r) { return Vector3{d.x + fx * f + rx * r, y, d.z + fz * f + rz * r}; };
    mb.set(L_3D, M_WHITE, c0);
    mb.beam(P(-len * 0.5f, yb, 0), P(len * 0.5f, yf, 0), wid, 0.20f * S);                                // туловище
    mb.set(L_3D, M_WHITE, c1);
    mb.beam(P(len * 0.30f, yf - 0.01f * S, 0), P(len * 0.52f, yf - 0.01f * S, 0), wid * 1.06f, 0.21f * S);     // грудь
    // шея и голова
    float hy = yf + (sniff ? -0.20f * S : 0.13f * S), hf = len * 0.5f + (sniff ? 0.17f * S : 0.10f * S);
    float turn = sniff ? std::sin(time * 3.1f + d.seed % 5) * 0.06f * S : 0.0f;
    mb.set(L_3D, M_WHITE, c0);
    mb.beam(P(len * 0.42f, yf + 0.02f * S, 0), P(hf, hy, turn), 0.11f * S, 0.12f * S);
    Vector3 h0 = P(hf - 0.03f * S, hy + 0.02f * S, turn), h1 = P(hf + 0.15f * S, hy + (sniff ? -0.05f * S : 0.02f * S), turn);
    mb.beam(h0, h1, 0.16f * S, 0.15f * S);
    mb.set(L_3D, M_WHITE, c1);
    Vector3 m0 = P(hf + 0.13f * S, hy + (sniff ? -0.07f * S : -0.015f * S), turn), m1 = P(hf + 0.27f * S, hy + (sniff ? -0.12f * S : -0.02f * S), turn);
    mb.beam(m0, m1, 0.085f * S, 0.075f * S);                                                              // морда
    mb.set(L_3D, M_WHITE, {24, 22, 22, 255});
    mb.beam(P(hf + 0.265f * S, m1.y + 0.012f * S, turn), P(hf + 0.29f * S, m1.y + 0.012f * S, turn), 0.04f * S, 0.035f * S);      // нос
    mb.set(L_3D, M_WHITE, c1);
    const bool floppy = d.breed % 2 == 0;
    for (int sg = -1; sg <= 1; sg += 2) {                                                                  // уши
        Vector3 e0 = P(hf + 0.0f, h0.y + 0.06f * S, turn + sg * 0.065f * S);
        Vector3 e1 = floppy ? P(hf - 0.01f * S, h0.y - 0.05f * S, turn + sg * 0.10f * S) : P(hf - 0.01f * S, h0.y + 0.16f * S, turn + sg * 0.07f * S);
        mb.beam(e0, e1, 0.05f * S, 0.02f * S);
    }
    // хвост виляет
    float wg = std::sin(d.wag) * 0.10f * S;
    mb.beam(P(-len * 0.5f, yb + 0.05f * S, 0), P(-len * 0.5f - 0.10f * S, yb + 0.17f * S, wg), 0.04f * S, 0.04f * S);
    mb.beam(P(-len * 0.5f - 0.10f * S, yb + 0.17f * S, wg), P(-len * 0.5f - 0.13f * S, yb + 0.28f * S, wg * 1.9f), 0.035f * S, 0.035f * S);
    // лапы: по диагонали, в прыжке поджаты
    mb.set(L_3D, M_WHITE, c0);
    for (int i = 0; i < 4; i++) {
        bool front = i < 2; int sg = (i & 1) ? 1 : -1;
        float ph = d.phase + ((i == 0 || i == 3) ? 0.0f : PI);
        float sw = std::sin(ph) * 0.13f * S * std::min(1.0f, sp * 0.8f);
        float lift = std::max(0.0f, std::cos(ph)) * 0.05f * S * std::min(1.0f, sp);
        float top = front ? yf - 0.06f * S : yb - 0.06f * S;
        float f0 = front ? len * 0.36f : -len * 0.40f;
        float foot = d.hop > 0.02f ? std::max(0.0f, d.hop - 0.04f) + (front && beg ? 0.22f * S : 0.0f) : lift;
        float tuck = d.hop > 0.02f ? (front ? 0.10f : -0.08f) * S : sw;
        mb.beam(P(f0, top, sg * wid * 0.36f), P(f0 + tuck, foot, sg * wid * 0.36f), 0.055f * S, 0.055f * S);
    }
    // ошейник и поводок с провисом
    mb.set(L_3D, M_WHITE, {190, 40, 40, 255});
    Vector3 col = P(len * 0.44f, yf + 0.045f * S, 0);
    mb.beam(P(len * 0.40f, yf + 0.03f * S, 0), P(len * 0.47f, yf + 0.07f * S, 0), 0.125f * S, 0.125f * S);
    leashMesh(mb, d, col);
}

void buskMesh(MeshBuilder& mb, const Busker& b) {
    float fx = std::sin(b.ang), fz = std::cos(b.ang);
    Frame F(b.x + fx * 0.95f, b.z + fz * 0.95f, std::atan2(fz, fx));       // перед музыкантом
    if (b.kind == snd::M_ACCORDION) {                                       // кепка на асфальте
        mb.set(L_3D, M_WHITE, {70, 66, 60, 255});
        mb.cyl(F, 0, 0, 0.0f, 0.07f, 0.15f, 0.13f, 10, 1.0f, false);
        mb.set(L_3D, M_WHITE, {40, 38, 36, 255});
        mb.cyl(F, 0, 0, 0.012f, 0.02f, 0.12f, 0.12f, 10, 1.0f, true);
    } else {                                                                // раскрытый чехол от гитары
        mb.set(L_3D, M_WHITE, {28, 28, 32, 255});
        mb.box(F, -0.2f, 0.0f, -0.52f, 0.2f, 0.05f, 0.52f);
        mb.set(L_3D, M_WHITE, {120, 36, 44, 255});
        mb.box(F, -0.17f, 0.05f, -0.49f, 0.17f, 0.056f, 0.49f);
        mb.set(L_3D, M_WHITE, {28, 28, 32, 255});
        mb.beam(F.at(-0.22f, 0.0f, -0.52f), F.at(-0.22f, 0.0f, 0.52f), 0.03f, 0.42f);          // крышка стоит сзади
    }
    unsigned s = b.look;
    for (int i = 0; i < std::min(b.coins, 18); i++) {
        float cx = (frand(s) - 0.5f) * (b.kind == snd::M_ACCORDION ? 0.14f : 0.26f), cz = (frand(s) - 0.5f) * (b.kind == snd::M_ACCORDION ? 0.14f : 0.8f);
        bool bill = i % 4 == 3;
        mb.set(L_3D, M_WHITE, bill ? Color{150, 190, 150, 255} : (i % 3 ? Color{206, 196, 160, 255} : Color{214, 170, 70, 255}));
        if (bill) mb.box(F, cx - 0.035f, 0.058f, cz - 0.07f, cx + 0.035f, 0.062f, cz + 0.07f);
        else mb.cyl(F, cx, cz, 0.057f, 0.063f, 0.013f, 0.013f, 6, 1.0f, true);
    }
}

// ------------------------------------------------------------------ шаг 5.19: дворники
// У части подъездов работает дворник в жилете: осенью сметает листья в кучи и набивает мешки, зимой чистит лопатой
// дорожку вдоль дома (снег на карте снега действительно убирается), в остальное время по утрам метёт.
struct Janitor {
    float hx = 0, hz = 0, ox = 0, oz = 1;       // место у подъезда и направление от дома
    std::vector<Vector3> pts;                   // точки работы вдоль дома
    float x = 0, z = 0, ang = 0, t = 0, ph = 0;
    int k = 0, dir = 1, mode = 0;               // куда идёт; 0 идёт, 1 работает, 2 отдыхает
    unsigned look = 1, seed = 1; int sex = 0;
    float swept = 0; int day = -1;
};
std::vector<Janitor> gJan;
bool gJanInit = false;
float gJanNearX = 0, gJanNearZ = 0, gJanNearD = 1e9f;
int gJanDug = 0, gJanActive = 0, gJanKind = 0, gDbgJan = -1;     // gJanKind: 0 никто не работает, 1 метут, 2 листья, 3 снег
float gJanSwept = 0;

void janInit() {
    gJanInit = true;
    gJan.clear();
    if (!gCity) return;
    for (int i = 0; i < hall::entranceCount(); i++) {
        float x, z, ox, oz;
        if (!hall::entranceSpot(i, x, z, ox, oz)) continue;
        float dx = ox - x, dz = oz - z, l = std::hypot(dx, dz);
        if (l < 0.2f) continue;
        dx /= l; dz /= l;
        bool far = true;
        for (const Janitor& j : gJan) if (std::hypot(j.hx - ox, j.hz - oz) < 105.0f) { far = false; break; }
        if (!far || !gCity->inPlay(ox, oz, 30.0f)) continue;
        Janitor j;
        j.hx = ox + dx * 0.9f; j.hz = oz + dz * 0.9f; j.ox = dx; j.oz = dz;
        for (int k = -4; k <= 4; k++) {
            float px = j.hx - dz * k * 1.7f, pz = j.hz + dx * k * 1.7f;
            if (gCity->insideBuilding(px, pz) || gCity->blocked(px, pz, 0.45f)) { if (k < 0) j.pts.clear(); else break; continue; }
            j.pts.push_back({px, 0, pz});
        }
        if (j.pts.size() < 3) continue;
        j.seed = hashU((unsigned)i * 7919u + 5u); j.look = hashU(j.seed + 3u); j.sex = (j.seed >> 5) & 1;
        j.k = (int)(j.seed % j.pts.size()); j.x = j.pts[j.k].x; j.z = j.pts[j.k].z; j.ang = std::atan2(dx, dz);
        gJan.push_back(j);
    }
    // шаг 5.34: уборщики есть и у входов в магазины и прочие помещения, у аэровокзала и на тротуарах Берлина и Пекина
    auto addJan = [&](float hx, float hz, float nx, float nz, float tx, float tz, int n, float step, unsigned seed, float gap, bool cityCheck) {
        for (const Janitor& q : gJan) if (std::hypot(q.hx - hx, q.hz - hz) < gap) return;
        Janitor j;
        j.hx = hx; j.hz = hz; j.ox = nx; j.oz = nz;
        for (int k = -n; k <= n; k++) {
            float px = hx + tx * k * step, pz = hz + tz * k * step;
            bool bad = cityCheck ? (gCity->insideBuilding(px, pz) || gCity->blocked(px, pz, 0.45f))
                                 : (ber::zone(px, pz) ? ber::blocked(px, pz, 0.45f) : bj::blocked(px, pz, 0.45f));
            if (bad) { if (k < 0) j.pts.clear(); else break; continue; }
            j.pts.push_back({px, 0, pz});
        }
        if (j.pts.size() < 3) return;
        j.seed = hashU(seed * 7919u + 11u); j.look = hashU(j.seed + 3u); j.sex = (j.seed >> 5) & 1;
        j.k = (int)(j.seed % j.pts.size()); j.x = j.pts[j.k].x; j.z = j.pts[j.k].z; j.ang = std::atan2(nx, nz);
        gJan.push_back(j);
    };
    int pi = 0;
    for (const Premise& p : gCity->premises) {
        pi++;
        if (!gCity->inPlay(p.door.x, p.door.z, 20.0f)) continue;
        addJan(p.door.x + p.n.x * 2.0f, p.door.z + p.n.z * 2.0f, p.n.x, p.n.z, -p.n.z, p.n.x, 3, 1.6f, 500u + pi, 55.0f, true);
    }
    if (gCity->hasAir) {
        const V2 o = gCity->airO, n = gCity->airN, t = gCity->airT;
        for (int k = -1; k <= 1; k++)
            addJan(o.x + n.x * 7.5f + t.x * k * 24.0f, o.z + n.z * 7.5f + t.z * k * 24.0f, -n.x, -n.z, t.x, t.z, 4, 1.8f, 700u + k, 20.0f, true);
    }
    for (int zc = 0; zc < 2; zc++) {
        const bool isBer = zc == 0;
        const float OX = isBer ? ber::BX : bj::JX, OZ = isBer ? ber::BZ : bj::JZ;
        int ri = 0;
        auto road = [&](int kind, int lanes, const std::vector<V2>& pts, float len) {
            ri++;
            if (kind != 7 || lanes >= 0 || len < 24.0f || pts.size() < 2) return;
            size_t m = pts.size() / 2; if (m == 0) m = 1;
            V2 a = pts[m - 1], b = pts[m];
            float dx = b.x - a.x, dz = b.z - a.z, l = std::hypot(dx, dz);
            if (l < 6.0f) return;
            dx /= l; dz /= l;
            float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f, nx = -dz, nz = dx;
            bool nearA = isBer ? ber::nearStreet(mx + nx * 2.4f, mz + nz * 2.4f, 1.0f) : bj::nearStreet(mx + nx * 2.4f, mz + nz * 2.4f, 1.0f);
            if (!nearA) { nx = -nx; nz = -nz; }          // снег кидают к проезжей части, на вал
            addJan(mx + OX, mz + OZ, nx, nz, dx, dz, 3, 1.6f, 900u + zc * 5000u + ri, 190.0f, false);
        };
        if (isBer) { if (ber::layout().ok) for (const ber::Road& r : ber::layout().roads) road(r.kind, r.lanes, r.pts, r.len); }
        else if (bj::layout().ok) for (const bj::Road& r : bj::layout().roads) road(r.kind, r.lanes, r.pts, r.len);
    }
    printf("JANITORS %d\n", (int)gJan.size());
}

int janKind(const In& in) {
    if (in.hour < 7.0f || in.hour > 18.5f || in.rain > 0.55f) return 0;
    if (in.ground > 0.12f) return 3;
    if (in.leaf > 0.12f) return 2;
    return in.hour < 11.0f ? 1 : 0;
}

void janStep(Janitor& j, const In& in, int kind, float dt) {
    if (j.day != in.day) { if (j.day != -2) j.swept = 0; j.day = in.day; }
    j.ph += dt;
    if (j.mode == 0) {
        const Vector3& t = j.pts[j.k];
        float dx = t.x - j.x, dz = t.z - j.z, d = std::hypot(dx, dz);
        if (d < 0.08f) { j.mode = 1; j.t = (kind == 3 ? 5.0f : 6.5f) + frand(j.seed) * 3.0f; j.ph = 0; }
        else {
            float st = std::min(d, 1.05f * dt);
            j.x += dx / d * st; j.z += dz / d * st;
            float want = std::atan2(dx, dz), df = want - j.ang;
            while (df > PI) df -= 2 * PI;
            while (df < -PI) df += 2 * PI;
            j.ang += std::clamp(df, -5.0f * dt, 5.0f * dt);
        }
    } else if (j.mode == 1) {
        float want = std::atan2(j.ox, j.oz) + (kind == 3 ? 0.0f : 0.5f * std::sin(j.ph * 0.6f)), df = want - j.ang;       // лицом от дома: снег кидает на газон
        while (df > PI) df -= 2 * PI;
        while (df < -PI) df += 2 * PI;
        j.ang += std::clamp(df, -3.0f * dt, 3.0f * dt);
        float before = j.t;
        j.t -= dt;
        if (kind == 3 && (int)(before / 1.6f) != (int)(j.t / 1.6f)) {       // бросок лопаты: снег с дорожки - на газон
            float side = ((int)(j.t / 1.6f) % 3 - 1) * 0.55f;
            float cx = j.x - j.oz * side, cz = j.z + j.ox * side;
            if (snow::dig(cx, cz, 0.95f, cx + j.ox * 2.3f, cz + j.oz * 2.3f, in.ground, false) > 0.002f) gJanDug++;
        }
        if (kind == 2) { j.swept += dt * in.leaf; gJanSwept += dt * in.leaf; }
        if (j.t <= 0) {
            if (j.k + j.dir < 0 || j.k + j.dir >= (int)j.pts.size()) { j.dir = -j.dir; j.mode = 2; j.t = 6.0f + frand(j.seed) * 8.0f; }
            else j.mode = 0;
            j.k = std::clamp(j.k + j.dir, 0, (int)j.pts.size() - 1);
        }
    } else {
        j.t -= dt;
        if (j.t <= 0) j.mode = 0;
    }
}

ppl::Inst janInst(const Janitor& j, int kind) {
    ppl::Inst in;
    in.pos = {j.x, 0, j.z}; in.ang = j.ang; in.sex = j.sex; in.look = j.look; in.prop = 3;
    if (j.mode == 0) { in.clip = in.clip2 = ppl::CLIP_WALK; in.t = in.t2 = j.ph; }
    else if (j.mode == 1) {                       // руки перед собой, двигаются в такт метле или лопате
        in.clip = in.clip2 = ppl::CLIP_TAKE;
        float L = ppl::clipLen(j.sex, ppl::CLIP_TAKE);
        in.t = in.t2 = L * (0.11f + 0.05f * std::sin(j.ph * (kind == 3 ? 3.9f : 5.2f)));
        in.ang += (kind == 3 ? 0.30f : 0.22f) * std::sin(j.ph * (kind == 3 ? 1.95f : 2.6f));
    } else { in.clip = in.clip2 = ppl::CLIP_IDLE; in.t = in.t2 = j.ph; }
    return in;
}

void janMesh(MeshBuilder& mb, const Janitor& j, int kind, float leaf) {
    float fx = std::sin(j.ang), fz = std::cos(j.ang);
    Frame F(j.x, j.z, std::atan2(fz, fx));
    bool work = j.mode == 1;
    if (kind == 3) {                              // лопата для снега: черенок и широкий совок
        float c = work ? std::sin(j.ph * 3.9f) : 0.0f, lift = work ? std::max(0.0f, std::sin(j.ph * 3.9f + 1.2f)) : 0.0f;
        Vector3 hand = F.at(0.26f, work ? 1.0f : 1.05f, 0.12f), tip = work ? F.at(0.86f + 0.22f * c, 0.10f + 0.42f * lift, 0.10f + 0.50f * lift) : F.at(0.38f, 0.10f, 0.26f);
        Vector3 top = Vector3Add(hand, Vector3Scale(Vector3Subtract(hand, tip), 0.45f));
        mb.set(L_3D, M_WHITE, {150, 112, 70, 255});
        mb.beam(top, tip, 0.035f, 0.035f);
        Frame B(tip.x, tip.z, std::atan2(fz, fx)); B.o.y = tip.y;
        mb.set(L_3D, M_WHITE, {214, 96, 40, 255});
        mb.box(B, -0.05f, -0.03f, -0.25f, 0.34f, 0.0f, 0.25f);
        mb.box(B, -0.07f, -0.03f, -0.25f, -0.05f, 0.10f, 0.25f);
        if (work && lift > 0.15f) { mb.set(L_3D, M_WHITE, {236, 240, 246, 255}); mb.box(B, 0.0f, 0.0f, -0.2f, 0.28f, 0.09f, 0.2f); }
    } else {                                      // метла из прутьев
        float sw = work ? std::sin(j.ph * 5.2f) : 0.0f;
        Vector3 hand = F.at(0.26f, 1.02f, 0.10f), tip = work ? F.at(0.88f, 0.05f, 0.42f * sw) : F.at(0.34f, 0.05f, 0.28f);
        Vector3 top = Vector3Add(hand, Vector3Scale(Vector3Subtract(hand, tip), 0.5f));
        mb.set(L_3D, M_WHITE, {136, 98, 58, 255});
        mb.beam(top, tip, 0.03f, 0.03f);
        Vector3 mid = Vector3Add(tip, Vector3Scale(Vector3Subtract(hand, tip), 0.20f));
        mb.set(L_3D, M_WHITE, {104, 78, 46, 255});
        for (int q = 0; q < 5; q++) {             // пучок прутьев веером
            float a = (q - 2) * 0.07f;
            mb.beam(mid, {tip.x - fz * a * 1.5f + fx * 0.05f, 0.01f, tip.z + fx * a * 1.5f + fz * 0.05f}, 0.03f, 0.03f);
        }
    }
    if (j.swept > 0.5f && leaf > 0.05f) {         // куча листьев и мешки у края дорожки
        float side = j.pts.size() * 0.85f + 0.8f;
        Frame P(j.hx - j.oz * side + j.ox * 1.2f, j.hz + j.ox * side + j.oz * 1.2f, 0.0f);
        float R = std::min(1.0f, 0.35f + j.swept * 0.012f);
        mb.set(L_3D, M_WHITE, {172, 118, 40, 255});
        mb.cyl(P, 0, 0, 0.0f, R * 0.30f, R, R * 0.55f, 10, 1.0f, false);
        mb.set(L_3D, M_WHITE, {198, 146, 44, 255});
        mb.cyl(P, 0.05f, -0.03f, R * 0.30f, R * 0.52f, R * 0.55f, R * 0.12f, 9, 1.0f, true);
        int bags = std::min(4, (int)(j.swept / 28.0f));
        for (int b = 0; b < bags; b++) {
            float bx = 1.3f + b * 0.55f, bz = ((b * 37) % 5 - 2) * 0.07f;
            mb.set(L_3D, M_WHITE, b % 2 ? Color{62, 66, 72, 255} : Color{48, 52, 58, 255});
            mb.cyl(P, bx, bz, 0.0f, 0.50f, 0.24f, 0.21f, 8, 1.0f, false);
            mb.cyl(P, bx, bz, 0.50f, 0.66f, 0.21f, 0.05f, 8, 1.0f, true);
        }
    }
}

bool seasonOn(const In& in) {
    bool warm = in.yearDay >= 125.0f && in.yearDay < 246.0f;        // с мая по август
    return warm && in.hour > 9.5f && in.hour < 21.5f && in.rain < 0.2f && in.snow < 0.05f;
}

ppl::Inst buskInst(const Busker& b, float time) {
    ppl::Inst in;
    in.pos = {b.x, 0, b.z}; in.ang = b.ang; in.sex = b.sex; in.look = b.look; in.prop = b.kind == snd::M_ACCORDION ? 2 : 1;
    if (b.thanks > 0.2f) { in.clip = ppl::CLIP_WAVE; in.t = in.t2 = 1.6f - b.thanks; }
    else {                                           // руки перед собой и ходят туда-сюда: бой по струнам, мех гармони
        in.clip = in.clip2 = ppl::CLIP_TAKE;
        float L = ppl::clipLen(b.sex, ppl::CLIP_TAKE);
        const float K = 0.10f;          // доля клипа, где рука лежит на инструменте
        in.t = in.t2 = L * (K + 0.05f * std::sin(time * (b.kind == snd::M_ACCORDION ? 4.6f : 9.6f)));
    }
    return in;
}
}  // namespace

void init(const City* city, const std::string& assets) {
    if (!gDogM[0].ok) loadDog(gDogM[0], assets + "models/dog_husky.sdg");
    if (!gDogM[1].ok) loadDog(gDogM[1], assets + "models/dog_shiba.sdg");
    gCity = city;
    gSpots.clear();
    if (!city) return;
    auto freeAt = [&](float x, float z) { return city->inPlay(x, z, 40.0f) && !city->insideBuilding(x, z) && !city->blocked(x, z, 0.9f); };
    auto farEnough = [&](float x, float z) { for (const Spot& s : gSpots) if (std::hypot(s.x - x, s.z - z) < 170.0f) return false; return true; };
    // у остановок: в стороне от павильона, лицом к тротуару
    for (int k = 0; k < traffic::busStops() && gSpots.size() < 6; k++) {
        Vector3 p, f, q;
        if (!traffic::busStopSpot(k, 5.2f, p, f) || !traffic::busStopSpot(k, 2.0f, q, f)) continue;
        float x = p.x + f.x * 7.0f, z = p.z + f.z * 7.0f;
        if (!freeAt(x, z) || !farEnough(x, z)) continue;
        gSpots.push_back({x, z, std::atan2(q.x - p.x, q.z - p.z)});
    }
    // у памятника в парке и у скамеек
    if (city->hasMonument) {
        for (float a = 0; a < 6.2f; a += 0.7f) {
            float x = city->monument.x + std::sin(a) * 7.5f, z = city->monument.z + std::cos(a) * 7.5f;
            if (freeAt(x, z) && farEnough(x, z)) { gSpots.push_back({x, z, a}); break; }
        }
    }
    for (size_t i = 0; i < city->objs.size() && gSpots.size() < 12; i += 3) {
        const Obj& o = city->objs[i];
        if (o.type != "bench") continue;
        float x = o.x + std::cos(o.ang) * 3.2f, z = o.z + std::sin(o.ang) * 3.2f;
        if (freeAt(x, z) && farEnough(x, z)) gSpots.push_back({x, z, std::atan2(std::cos(o.ang), std::sin(o.ang)) + PI * 0.5f});
    }
}

void update(Shop& shop, const In& in, std::vector<ppl::Inst>& people) {
    gFrame++;
    gSayT = std::max(0.0f, gSayT - in.dt);
    // ---- музыканты
    bool on = seasonOn(in);
    if (in.day != gDay || on != gSeasonOn) { gDay = in.day; gSeasonOn = on; if (on) pickDay(in.day); else gBusk.clear(); }
    gNear = -1; gNearD = 1e9f;
    std::vector<Busker*> all;
    for (Busker& b : gBusk) all.push_back(&b);
    if (gDbgOn) all.push_back(&gDbgBusk);
    float bestD = 1e9f; Busker* hear = nullptr;
    for (size_t i = 0; i < all.size(); i++) {
        Busker& b = *all[i];
        b.thanks = std::max(0.0f, b.thanks - in.dt);
        float d = std::hypot(b.x - in.player.x, b.z - in.player.z);
        if (d < bestD) { bestD = d; hear = &b; }
        if (d > 140.0f) continue;
        people.push_back(buskInst(b, in.time));
        for (int k = 0; k < b.listeners; k++) {                     // слушатели стоят полукругом
            ppl::Inst l;
            float a = b.ang + (k - (b.listeners - 1) * 0.5f) * 0.55f, r = 3.4f + 0.5f * (k & 1);
            l.pos = {b.x + std::sin(a) * r, 0, b.z + std::cos(a) * r};
            if (gCity && (gCity->insideBuilding(l.pos.x, l.pos.z) || gCity->blocked(l.pos.x, l.pos.z, 0.4f))) continue;
            l.ang = a + PI; l.sex = (b.look >> (k + 3)) & 1; l.look = hashU(b.look + 101u * (k + 1)); l.clip = l.clip2 = ppl::CLIP_IDLE; l.t = l.t2 = in.time + k * 1.7f;
            people.push_back(l);
        }
        if (d < 3.2f && d < gNearD && in.walk) { gNearD = d; gNear = (int)i; }
    }
    if (hear && bestD < 55.0f) {
        float vol = bestD < 4.0f ? 1.0f : std::max(0.0f, 1.0f - (bestD - 4.0f) / 51.0f);
        vol = vol * vol * 0.9f;
        float rx = std::cos(in.yaw), rz = std::sin(in.yaw);        // вправо от взгляда
        float side = bestD > 0.5f ? ((hear->x - in.player.x) * rx + (hear->z - in.player.z) * rz) / bestD : 0.0f;
        snd::music(hear->kind, vol, 0.5f - side * 0.35f, hear->look);
    } else snd::music(-1, 0, 0.5f);
    // кнопка и клавиша «дать денег»
    gBtn = {0, 0, 0, 0};
    if (gNear >= 0) {
        float k = std::clamp(in.SH / 720.0f, 0.8f, 1.7f);
        gBtn = {in.SW * 0.5f - 150 * k, in.SH * 0.70f, 300 * k, (in.touch ? 52.0f : 38.0f) * k};
        if (in.act || plat::pressedIn(gBtn)) {
            Busker& b = *all[gNear];
            if (shop.money >= 50) {
                shop.money -= 50; b.coins += 2; b.thanks = 1.6f; gGiven++;
                static const char* TH[] = {"— Спасибо! Хорошего дня!", "— Благодарю, от души!", "— Спасибо, это для вас!", "— Вот спасибо! Заходите ещё."};
                gSay = TH[(b.look + b.coins) % 4]; gSayT = 3.0f;
                snd::play(snd::COIN, 0.8f);
            } else { gSay = "Не хватает денег"; gSayT = 2.0f; }
        }
    }
    // ---- собаки: у каждого девятого прохожего
    for (const ppl::Inst& p : people) {
        if (!isOwner(p)) continue;
        float d = std::hypot(p.pos.x - in.player.x, p.pos.z - in.player.z);
        if (d > 75.0f) continue;
        Dog& g = gDogs[p.look];
        if (!g.init) { unsigned h = hashU(p.look + 5u); g.seed = h | 1u; g.breed = (int)(h % 8); g.size = 0.72f + ((h >> 8) % 100) / 100.0f * 0.55f; }
        g.owner = p.pos; g.ownerAng = p.ang; g.seen = gFrame;
    }
    if (gDbgDog) { Dog& g = gDogs[gDbgOwner.look]; if (!g.init) { g.seed = 77; g.breed = gDbgBreed; g.size = 1.0f; } g.owner = gDbgOwner.pos; g.ownerAng = gDbgOwner.ang; g.seen = gFrame; people.push_back(gDbgOwner); }
    MeshBuilder mb;
    for (auto it = gDogs.begin(); it != gDogs.end();) {
        Dog& g = it->second;
        if (g.seen != gFrame) { it = gDogs.erase(it); continue; }
        dogStep(g, std::min(in.dt, 0.05f), in.time);
        dogAnim(g, std::min(in.dt, 0.05f));
        dogMesh(mb, g, in.time);
        float d = std::hypot(g.x - in.player.x, g.z - in.player.z);
        g.bark -= in.dt;
        if (g.bark <= 0) { g.bark = 6.0f + frand(g.seed) * 16.0f; if (d < 22.0f && (g.mode == 2 || frand(g.seed) < 0.4f)) snd::play(snd::BARK, std::max(0.1f, 0.8f - d / 28.0f)); }
        ++it;
    }
    for (Busker* b : all) if (std::hypot(b->x - in.player.x, b->z - in.player.z) < 90.0f) buskMesh(mb, *b);
    // ---- шаг 5.19: дворники
    if (!gJanInit && hall::entranceCount() > 0) janInit();
    gJanKind = gDbgJan >= 0 ? gDbgJan : janKind(in);
    gJanActive = 0; gJanNearD = 1e9f;
    for (Janitor& j : gJan) {
        float d = std::hypot(j.x - in.player.x, j.z - in.player.z);
        if (d < gJanNearD) { gJanNearD = d; gJanNearX = j.x; gJanNearZ = j.z; }
        if (d > 230.0f) continue;
        if (gJanKind) { janStep(j, in, gJanKind, std::min(in.dt, 0.1f)); gJanActive++; }
        else if (j.day != in.day) { j.day = in.day; j.swept = 0; }
        if (d < 150.0f && gJanKind) people.push_back(janInst(j, gJanKind));
        if (d < 110.0f && (gJanKind || j.swept > 0.5f)) {
            if (gJanKind) janMesh(mb, j, gJanKind, in.leaf);
            else { Janitor q = j; q.mode = 2; janMesh(mb, q, 2, in.leaf); }
        }
    }
    rFree(gMesh);
    rUpload(mb, gMesh);
}

void collect(std::vector<const std::vector<DynChunk>*>& dyn) { if (!gMesh.empty()) dyn.push_back(&gMesh); }

Rectangle actBtn() { return gBtn; }

void drawUI(const In& in) {
    float k = std::clamp(in.SH / 720.0f, 0.8f, 1.7f);
    if (gNear >= 0 && gBtn.width > 0) {
        ui::pill(gBtn, {16, 22, 32, 225});
        DrawRectangleRoundedLines(gBtn, 0.25f, 6, {120, 130, 150, 160});
        const char* s = in.touch ? "Дать музыканту 50 ₽" : "E — дать музыканту 50 ₽";
        Vector2 m = uiMeasure(s, 15 * k, true);
        uiText(s, gBtn.x + (gBtn.width - m.x) / 2, gBtn.y + (gBtn.height - m.y) / 2, 15 * k, WHITE, true);
    }
    if (gSayT > 0) {
        Vector2 m = uiMeasure(gSay.c_str(), 15 * k, true);
        Rectangle r = {in.SW * 0.5f - m.x / 2 - 14 * k, in.SH * 0.62f, m.x + 28 * k, 30 * k};
        DrawRectangleRounded(r, 0.4f, 6, Fade({16, 22, 32, 255}, 0.85f * std::min(1.0f, gSayT / 0.4f)));
        uiText(gSay.c_str(), r.x + 14 * k, r.y + (r.height - m.y) / 2, 15 * k, Fade({255, 236, 190, 255}, std::min(1.0f, gSayT / 0.4f)), true);
    }
}

void debug(int kind, Vector3 player, float yaw) {
    if (kind >= 20 && kind < 28) { gDbgBreed = kind - 20; kind = 2; }      // --life 20..27: собака нужного окраса
    float fx = std::sin(yaw), fz = -std::cos(yaw);
    if (kind == 1 || kind == 3 || kind == 4) {
        gDbgOn = true;
        gDbgBusk.x = player.x + fx * 3.6f; gDbgBusk.z = player.z + fz * 3.6f; gDbgBusk.ang = std::atan2(-fx, -fz);
        gDbgBusk.kind = kind == 3 ? snd::M_ACCORDION : kind == 4 ? snd::M_GUITAR : snd::M_GUITAR_VOICE; gDbgBusk.sex = kind == 4; gDbgBusk.look = 4242 + kind; gDbgBusk.coins = 9; gDbgBusk.listeners = 2;
    }
    if (kind == 5 || kind == 6) {             // шаг 5.19: дворник перед игроком (5 - листья, 6 - снег)
        if (!gJanInit) janInit();
        Janitor j;
        j.hx = player.x + fx * 4.2f; j.hz = player.z + fz * 4.2f; j.ox = -fx; j.oz = -fz;
        for (int k = -1; k <= 1; k++) j.pts.push_back({j.hx - (-fz) * k * 1.7f, 0, j.hz + (-fx) * k * 1.7f});
        j.k = 1; j.x = j.pts[1].x; j.z = j.pts[1].z; j.ang = std::atan2(-fx, -fz) + 0.7f; j.mode = 1; j.t = 1e6f; j.ph = 1.1f;
        j.look = 4321; j.seed = 99; j.swept = kind == 5 ? 90.0f : 0.0f; j.day = -2;
        gJan.push_back(j);
        gDbgJan = kind == 5 ? 2 : 3;
    }
    if (kind == 2) {
        gDbgDog = true;
        gDbgOwner.pos = {player.x + fx * 3.6f - fz * 0.6f, 0, player.z + fz * 3.6f + fx * 0.6f}; gDbgOwner.ang = std::atan2(-fz, fx) + PI;
        gDbgOwner.look = 90210; gDbgOwner.clip = gDbgOwner.clip2 = ppl::CLIP_WALK; gDbgOwner.t = 0.3f;
    }
}

std::string info() { return TextFormat("janitors=%d active=%d kind=%d dug=%d swept=%.0f near=%.1f,%.1f spots=%d buskers=%d dogs=%d given=%d dogmodels=%d tracks=%d sounds=%d", (int)gJan.size(), gJanActive, gJanKind, gJanDug, gJanSwept, gJanNearX, gJanNearZ, (int)gSpots.size(), (int)gBusk.size(), (int)gDogs.size(), gGiven, (int)gDogM[0].ok + (int)gDogM[1].ok, snd::tracks(), snd::files()); }
}  // namespace life
