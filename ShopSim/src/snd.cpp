// ShopSim - шаг 5.16: звук, целиком синтезированный в программе
#include "snd.h"
#include <cstdio>
#include "plat.h"
#include <string>
#include "raylib.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace snd {
namespace {
const int SR = 22050;
const float TAU = 6.2831853f;
bool gOn = false;
const int NSYN = 5;               // сколько звуков умеет синтез
Sound gSfx[NSFX] = {};
// шаг 5.18: настоящие записи (assets/sound/*.ogg, BigSoundBank, CC0); у звука может быть несколько вариантов
struct FileFx { std::vector<Sound> v; int last = -1; };
FileFx gFile[NSFX];
const char* FX_NAME[NSFX] = {"beep", "cash", "coin", "", "bark", "step_a", "step_s", "step_w", "thunder", "horn", "cardoor", "door_open", "door_close", "engine_start"};
const int FX_VARIANTS[NSFX] = {1, 1, 1, 0, 3, 6, 4, 4, 2, 1, 1, 1, 1, 1};
const char* LOOP_NAME[NLOOP] = {"rain", "wind", "city", "birds", "room", "engine", "siren", "lift", "jet", "sea"};
Sound gLoop[NLOOP] = {};
bool gHasL[NLOOP] = {};
float gLoopVol[NLOOP] = {};
int gFiles = 0;
unsigned gPick = 2463534242u;
Sound gMus[NMUSIC] = {};
bool gHas[NSFX] = {}, gHasM[NMUSIC] = {};
int gCur = -1;                    // что сейчас звучит: 0..NMUSIC-1 - синтез, 100 + n - запись
// шаг 5.17: настоящие записи (OGG из assets/music): 0..2 гитара, 3..4 аккордеон
const int NTRACK = 5;
const char* TRACK_NAME[NTRACK] = {"guitar1", "guitar2", "guitar3", "accordion1", "accordion2"};
struct Track { std::vector<unsigned char> data; Music m{}; bool ok = false; };
Track gTr[NTRACK];
float gVol = 0, gMaster = 1;
std::vector<float> gBuf[NSFX + NMUSIC];

unsigned gSeed = 12345;
float rnd() { gSeed = gSeed * 1664525u + 1013904223u; return ((gSeed >> 8) & 0xFFFF) / 32768.0f - 1.0f; }

float hz(int midi) { return 440.0f * std::pow(2.0f, (midi - 69) / 12.0f); }

// щипок струны (Карплус - Стронг); хвост заворачивается в начало петли
void pluck(std::vector<float>& b, float t0, float f, float amp, float dur, float bright = 0.5f) {
    int N = std::max(2, (int)(SR / f)), n = (int)(dur * SR), start = (int)(t0 * SR), L = (int)b.size();
    std::vector<float> d(N);
    float lp = 0;
    for (int i = 0; i < N; i++) { float x = rnd(); lp += (x - lp) * (0.25f + 0.7f * bright); d[i] = lp; }
    float mean = 0;
    for (float v : d) mean += v;
    mean /= N;
    for (float& v : d) v -= mean;                 // без постоянной составляющей: она затухает медленно и даёт щелчки на стыке петли
    float decay = 0.9965f - 0.0012f * std::min(1.0f, f / 400.0f);
    int k = 0;
    for (int i = 0; i < n; i++) {
        float y = d[k], y2 = d[(k + 1) % N];
        d[k] = (y + y2) * 0.5f * decay;
        k = (k + 1) % N;
        float env = std::min(1.0f, (n - i) / (0.04f * SR));
        b[(start + i) % L] += y * amp * env;
    }
}

// голос без слов: пила через два резонатора (гласная «а»), с вибрато
void voice(std::vector<float>& b, float t0, float f, float dur, float amp) {
    int n = (int)(dur * SR), start = (int)(t0 * SR), L = (int)b.size();
    float ph = 0, y1a = 0, y2a = 0, y1b = 0, y2b = 0;
    auto coef = [](float fc, float bw, float& a1, float& a2, float& g) {
        float r = std::exp(-3.14159f * bw / SR);
        a1 = 2 * r * std::cos(TAU * fc / SR); a2 = -r * r; g = 1 - r;
    };
    float a1, a2, g1, c1, c2, g2;
    coef(680, 110, a1, a2, g1); coef(1150, 140, c1, c2, g2);
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR;
        float vib = 1.0f + 0.011f * std::sin(TAU * 5.3f * t) * std::min(1.0f, t / 0.25f);
        ph += f * vib / SR; if (ph > 1) ph -= 1;
        float src = (2 * ph - 1) * 0.6f + (ph < 0.12f ? 0.5f : 0.0f) + rnd() * 0.02f;
        float ya = src * g1 + a1 * y1a + a2 * y2a; y2a = y1a; y1a = ya;
        float yb = src * g2 + c1 * y1b + c2 * y2b; y2b = y1b; y1b = yb;
        float env = std::min(1.0f, t / 0.07f) * std::min(1.0f, (dur - t) / 0.12f);
        b[(start + i) % L] += (ya * 1.0f + yb * 0.55f) * amp * env * 3.0f;
    }
}

// язычок гармони: несколько гармоник, два чуть расстроенных голоса, дрожание меха
void reed(std::vector<float>& b, float t0, float f, float dur, float amp) {
    int n = (int)(dur * SR), start = (int)(t0 * SR), L = (int)b.size();
    for (int i = 0; i < n; i++) {
        float t = (float)i / SR, s = 0;
        for (int h = 1; h <= 7; h++) {
            if (f * h > SR * 0.45f) break;
            float a = 1.0f / h * ((h & 1) ? 1.0f : 0.55f);
            s += a * (std::sin(TAU * f * h * t) + 0.8f * std::sin(TAU * f * 1.006f * h * t + 0.7f));
        }
        float env = std::min(1.0f, t / 0.03f) * std::min(1.0f, (dur - t) / 0.05f) * (0.88f + 0.12f * std::sin(TAU * 4.1f * (t0 + t)));
        b[(start + i) % L] += s * amp * env * 0.4f;
    }
}

void finish(std::vector<float>& b, float peak) {
    float m = 1e-6f;
    for (float v : b) m = std::max(m, std::fabs(v));
    for (float& v : b) v = v / m * peak;
}

void makeGuitar(std::vector<float>& b, bool sing) {
    const float beat = 60.0f / 92.0f;
    b.assign((size_t)(16 * beat * SR), 0.0f);
    // Am F C G: бас и перебор
    static const int CH[4][5] = {{45, 52, 57, 60, 64}, {41, 53, 57, 60, 65}, {48, 52, 55, 60, 64}, {43, 50, 55, 59, 62}};
    static const int PAT[8] = {0, 2, 3, 4, 3, 2, 3, 4};
    for (int bar = 0; bar < 4; bar++)
        for (int e = 0; e < 8; e++) {
            float t = (bar * 4 + e * 0.5f) * beat + (e & 1 ? 0.012f : 0.0f);
            int note = CH[bar][PAT[e]];
            pluck(b, t, hz(note), e == 0 ? 0.95f : (e == 4 ? 0.7f : 0.5f), e == 0 ? 2.6f : 1.5f, e == 0 ? 0.35f : 0.6f);
            if (e == 4) pluck(b, t, hz(CH[bar][1]), 0.4f, 1.6f, 0.4f);
        }
    if (sing) {
        static const float MEL[][3] = {   // начало (доли), длина, нота
            {0, 1, 64}, {1, 0.5f, 62}, {1.5f, 0.5f, 60}, {2, 1.8f, 57},
            {4, 1, 60}, {5, 1, 62}, {6, 0.5f, 60}, {6.5f, 1.3f, 57},
            {8, 1, 64}, {9, 1, 67}, {10, 1.8f, 64},
            {12, 1.5f, 62}, {13.5f, 0.5f, 59}, {14, 1.7f, 62}};
        for (const auto& m : MEL) voice(b, m[0] * beat, hz((int)m[2] - 12), m[1] * beat, 0.5f);
    }
    finish(b, 0.85f);
}

void makeAccordion(std::vector<float>& b) {
    const float beat = 60.0f / 138.0f;
    b.assign((size_t)(24 * beat * SR), 0.0f);
    static const int BASS[8] = {45, 45, 50, 45, 40, 40, 45, 45};
    static const int CHD[8][3] = {{57, 60, 64}, {57, 60, 64}, {57, 62, 65}, {57, 60, 64}, {56, 59, 64}, {56, 59, 62}, {57, 60, 64}, {57, 60, 64}};
    static const float MEL[][3] = {
        {0, 1, 76}, {1, 1, 72}, {2, 1, 69}, {3, 2, 76}, {5, 1, 77},
        {6, 1, 74}, {7, 1, 77}, {8, 1, 81}, {9, 2, 76}, {11, 1, 72},
        {12, 1, 71}, {13, 1, 74}, {14, 1, 76}, {15, 1, 68}, {16, 1, 71}, {17, 1, 74},
        {18, 2, 72}, {20, 1, 69}, {21, 2.8f, 69}};
    for (int bar = 0; bar < 8; bar++) {
        reed(b, bar * 3 * beat, hz(BASS[bar]), beat * 0.8f, 0.9f);
        for (int k = 1; k < 3; k++)
            for (int c = 0; c < 3; c++) reed(b, (bar * 3 + k) * beat, hz(CHD[bar][c]), beat * 0.45f, 0.32f);
    }
    for (const auto& m : MEL) reed(b, m[0] * beat, hz((int)m[2]), m[1] * beat * 0.95f, 0.75f);
    finish(b, 0.8f);
}

void makeSfx(int id, std::vector<float>& b) {
    auto tone = [&](float t0, float f, float dur, float amp, float decay, bool square) {
        int n = (int)(dur * SR), st = (int)(t0 * SR);
        if (st + n > (int)b.size()) b.resize(st + n, 0.0f);
        for (int i = 0; i < n; i++) {
            float t = (float)i / SR, s = std::sin(TAU * f * t);
            if (square) s = s > 0 ? 0.6f : -0.6f;
            b[st + i] += s * amp * std::exp(-t * decay) * std::min(1.0f, t / 0.003f) * std::min(1.0f, (dur - t) / 0.01f);
        }
    };
    b.clear();
    if (id == BEEP) { tone(0, 1960, 0.085f, 0.8f, 2, true); }
    else if (id == CASH) { tone(0, 2093, 0.5f, 0.6f, 7, false); tone(0, 3136, 0.5f, 0.4f, 9, false); tone(0.09f, 2637, 0.45f, 0.5f, 7, false); for (int i = 0; i < 900; i++) b[i] += rnd() * 0.25f * (1 - i / 900.0f); }
    else if (id == COIN) { tone(0, 4186, 0.16f, 0.5f, 22, false); tone(0, 6272, 0.16f, 0.35f, 26, false); tone(0.05f, 4699, 0.14f, 0.4f, 24, false); }
    else if (id == WRONG) { tone(0, 196, 0.22f, 0.7f, 3, true); tone(0, 185, 0.22f, 0.5f, 3, true); }
    else if (id == BARK) {
        for (int r = 0; r < 2; r++) {
            int st = (int)(r * 0.19f * SR), n = (int)(0.11f * SR);
            if (st + n > (int)b.size()) b.resize(st + n, 0.0f);
            float ph = 0, lp = 0;
            for (int i = 0; i < n; i++) {
                float t = (float)i / n, f = 520 - 260 * t;
                ph += f / SR; if (ph > 1) ph -= 1;
                float s = (2 * ph - 1) * 0.7f + rnd() * 0.5f;
                lp += (s - lp) * 0.35f;
                b[st + i] += lp * std::sin(3.14159f * t) * 0.9f;
            }
        }
    }
    finish(b, id == BEEP ? 0.5f : 0.7f);
}

Sound toSound(const std::vector<float>& b) {
    Wave w{};
    w.frameCount = (unsigned)b.size(); w.sampleRate = SR; w.sampleSize = 16; w.channels = 1;
    short* d = (short*)std::malloc(b.size() * 2);
    for (size_t i = 0; i < b.size(); i++) d[i] = (short)(std::fmax(-1.0f, std::fmin(1.0f, b[i])) * 32000);
    w.data = d;
    Sound s = LoadSoundFromWave(w);
    std::free(d);
    return s;
}

void synth() {
    if (!gBuf[0].empty()) return;
    for (int i = 0; i < NSYN; i++) makeSfx(i, gBuf[i]);
    makeGuitar(gBuf[NSFX + M_GUITAR_VOICE], true);
    makeAccordion(gBuf[NSFX + M_ACCORDION]);
    makeGuitar(gBuf[NSFX + M_GUITAR], false);
}
}  // namespace

void init(const char* assets) {
    InitAudioDevice();
    gOn = IsAudioDeviceReady();
    if (!gOn) return;
    for (int i = 0; i < NTRACK; i++) {
        Track& t = gTr[i];
        if (!plat::readBytes(std::string(assets) + "music/" + TRACK_NAME[i] + ".ogg", t.data) || t.data.size() < 1000) continue;
        t.m = LoadMusicStreamFromMemory(".ogg", t.data.data(), (int)t.data.size());      // данные должны жить, пока играет поток
        t.ok = t.m.frameCount > 0 && t.m.ctxData != nullptr;
        if (t.ok) t.m.looping = true;
    }
    auto loadOgg = [&](const std::string& name, Sound& out) {
        std::vector<unsigned char> d;
        if (!plat::readBytes(std::string(assets) + "sound/" + name + ".ogg", d) || d.size() < 200) return false;
        Wave w = LoadWaveFromMemory(".ogg", d.data(), (int)d.size());
        if (w.frameCount < 100) { UnloadWave(w); return false; }
        out = LoadSoundFromWave(w);
        UnloadWave(w);
        return out.frameCount > 0;
    };
    gFiles = 0;
    for (int i = 0; i < NSFX; i++)
        for (int k = 1; k <= FX_VARIANTS[i]; k++) {
            Sound sd{};
            std::string nm = FX_VARIANTS[i] > 1 ? std::string(FX_NAME[i]) + std::to_string(k) : std::string(FX_NAME[i]);
            if (loadOgg(nm, sd)) { gFile[i].v.push_back(sd); gFiles++; }
        }
    for (int i = 0; i < NLOOP; i++) { gHasL[i] = loadOgg(LOOP_NAME[i], gLoop[i]); gFiles += gHasL[i]; gLoopVol[i] = 0; }
    synth();
    for (int i = 0; i < NSYN; i++) { gSfx[i] = toSound(gBuf[i]); gHas[i] = gSfx[i].frameCount > 0; }
    for (int i = 0; i < NMUSIC; i++) { gMus[i] = toSound(gBuf[NSFX + i]); gHasM[i] = gMus[i].frameCount > 0; }
}

void close() {
    if (!gOn) return;
    for (int i = 0; i < NSYN; i++) if (gHas[i]) UnloadSound(gSfx[i]);
    for (int i = 0; i < NMUSIC; i++) if (gHasM[i]) UnloadSound(gMus[i]);
    for (FileFx& f : gFile) { for (Sound& sd : f.v) UnloadSound(sd); f.v.clear(); }
    for (int i = 0; i < NLOOP; i++) if (gHasL[i]) { UnloadSound(gLoop[i]); gHasL[i] = false; }
    for (Track& t : gTr) if (t.ok) { UnloadMusicStream(t.m); t.ok = false; t.data.clear(); }      // шаг 5.18: потоки музыки тоже выгружаем
    gCur = -1;
    CloseAudioDevice();
    gOn = false;
}

void setVolume(float v) { gMaster = v < 0 ? 0 : v > 1 ? 1 : v; }

void play(int id, float vol) {
    if (!gOn || id < 0 || id >= NSFX) return;
    FileFx& f = gFile[id];
    if (!f.v.empty()) {                              // запись; из нескольких вариантов - случайный, но не тот же подряд
        gPick ^= gPick << 13; gPick ^= gPick >> 17; gPick ^= gPick << 5;
        int k = (int)(gPick % f.v.size());
        if (k == f.last && f.v.size() > 1) k = (k + 1) % (int)f.v.size();
        f.last = k;
        SetSoundVolume(f.v[k], vol * gMaster);
        bool vary = id == BARK || id == STEP_A || id == STEP_S || id == STEP_W || id == THUNDER;
        SetSoundPitch(f.v[k], vary ? 0.93f + (gPick >> 8 & 255) / 255.0f * 0.14f : 1.0f);
        PlaySound(f.v[k]);
        return;
    }
    if (id >= NSYN || !gHas[id]) return;
    SetSoundVolume(gSfx[id], vol * gMaster);
    PlaySound(gSfx[id]);
}

void loop(int id, float vol, float pitch, float pan) {
    if (!gOn || id < 0 || id >= NLOOP || !gHasL[id]) return;
    float dt = GetFrameTime();
    float& v = gLoopVol[id];
    v += (vol - v) * std::fmin(1.0f, dt * (vol > v ? 2.5f : 1.6f));
    if (v < 0.004f && vol <= 0.0f) { if (IsSoundPlaying(gLoop[id])) StopSound(gLoop[id]); v = 0; return; }
    SetSoundVolume(gLoop[id], v * gMaster);
    SetSoundPitch(gLoop[id], pitch < 0.4f ? 0.4f : pitch > 2.5f ? 2.5f : pitch);
    SetSoundPan(gLoop[id], pan < 0.1f ? 0.1f : pan > 0.9f ? 0.9f : pan);
    if (!IsSoundPlaying(gLoop[id])) PlaySound(gLoop[id]);
}

int files() { return gFiles; }

int tracks() { int n = 0; for (const Track& t : gTr) n += t.ok; return n; }

static float gRadioVol = 0; static int gRadioTrack = 0;
void radio(float vol, int track) { gRadioVol = vol; gRadioTrack = track; }

void music(int kind, float vol, float pan, int variant) {
    if (!gOn) return;
    int want = -1;
    if (kind < 0 && gRadioVol > 0.01f) {                 // радио: одна из записей по номеру
        int ti = ((gRadioTrack % 5) + 5) % 5;
        for (int k = 0; k < 5 && !gTr[ti].ok; k++) ti = (ti + 1) % 5;
        if (gTr[ti].ok) { want = 100 + ti; vol = gRadioVol; pan = 0.5f; }
    }
    gRadioVol = 0;
    if (kind >= 0) {
        if (kind >= NMUSIC) kind = NMUSIC - 1;
        int ti = kind == M_ACCORDION ? 3 + (variant & 0x7fff) % 2 : (variant & 0x7fff) % 3;
        if (gTr[ti].ok) want = 100 + ti;                 // настоящая запись
        else if (gHasM[kind]) want = kind;               // файла нет - синтезированная мелодия
    }
    float dt = GetFrameTime();
    auto setVol = [&](int c, float v) { if (c >= 100) SetMusicVolume(gTr[c - 100].m, v); else SetSoundVolume(gMus[c], v); };
    if (gCur >= 100) UpdateMusicStream(gTr[gCur - 100].m);
    if (want != gCur && gCur >= 0) {                     // прежняя мелодия сначала затихает
        gVol = std::fmax(0.0f, gVol - dt * 1.5f);
        if (gVol <= 0.001f) { if (gCur >= 100) PauseMusicStream(gTr[gCur - 100].m); else StopSound(gMus[gCur]); gCur = -1; }
        else setVol(gCur, gVol * gMaster);
        return;
    }
    if (want < 0) return;
    if (gCur != want) { gCur = want; gVol = 0; }
    gVol += (vol - gVol) * std::fmin(1.0f, dt * 3.0f);
    setVol(want, gVol * gMaster);
    float p = pan < 0.1f ? 0.1f : pan > 0.9f ? 0.9f : pan;
    if (want >= 100) {
        Music& m = gTr[want - 100].m;
        SetMusicPan(m, p);
        if (!IsMusicStreamPlaying(m)) PlayMusicStream(m);        // после паузы продолжает с того же места
    } else {
        SetSoundPan(gMus[want], p);
        if (!IsSoundPlaying(gMus[want])) PlaySound(gMus[want]);  // петля
    }
}

// автотест: записи читаются и раскодируются (звуковое устройство для этого не нужно)
// автотест: сколько записей звуков раскодировалось (нужно 35)
int checkFiles(const char* assets) {
    int ok = 0;
    auto one = [&](const std::string& nm) {
        std::vector<unsigned char> d;
        if (!plat::readBytes(std::string(assets) + "sound/" + nm + ".ogg", d)) { printf("SNDFILE %s: нет файла\n", nm.c_str()); return; }
        Wave w = LoadWaveFromMemory(".ogg", d.data(), (int)d.size());
        if (w.frameCount > 100) ok++; else printf("SNDFILE %s: не читается\n", nm.c_str());
        UnloadWave(w);
    };
    for (int i = 0; i < NSFX; i++) for (int k = 1; k <= FX_VARIANTS[i]; k++) one(FX_VARIANTS[i] > 1 ? std::string(FX_NAME[i]) + std::to_string(k) : std::string(FX_NAME[i]));
    for (int i = 0; i < NLOOP; i++) one(LOOP_NAME[i]);
    return ok;
}

int checkTracks(const char* assets) {
    int ok = 0;
    for (int i = 0; i < NTRACK; i++) {
        std::vector<unsigned char> d;
        if (!plat::readBytes(std::string(assets) + "music/" + TRACK_NAME[i] + ".ogg", d)) { printf("SNDTRACK %s: нет файла\n", TRACK_NAME[i]); continue; }
        Wave w = LoadWaveFromMemory(".ogg", d.data(), (int)d.size());
        printf("SNDTRACK %s: %d КБ, %.1f с, %u Гц, каналов %u\n", TRACK_NAME[i], (int)(d.size() / 1024), w.sampleRate ? (float)w.frameCount / w.sampleRate : 0.0f, w.sampleRate, w.channels);
        if (w.frameCount > 1000) ok++;
        UnloadWave(w);
    }
    return ok;
}

bool dump(const char* dir) {
    synth();
    static const char* NAMES[NSYN + NMUSIC] = {"beep", "cash", "coin", "wrong", "bark", "guitar_voice", "accordion", "guitar"};
    bool ok = true;
    for (int n = 0; n < NSYN + NMUSIC; n++) {
        int i = n < NSYN ? n : NSFX + (n - NSYN);
        const std::vector<float>& b = gBuf[i];
        Wave w{};
        w.frameCount = (unsigned)b.size(); w.sampleRate = SR; w.sampleSize = 16; w.channels = 1;
        std::vector<short> d(b.size());
        for (size_t k = 0; k < b.size(); k++) d[k] = (short)(b[k] * 32000);
        w.data = d.data();
        ok = ExportWave(w, (std::string(dir) + "/" + NAMES[n] + ".wav").c_str()) && ok;
    }
    return ok;
}
}  // namespace snd
