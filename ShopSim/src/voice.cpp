// ShopSim, шаг 5.58: голосовой чат. См. voice.h.
#include "voice.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <vector>

// те же ключи, с какими miniaudio собрана внутри raylib (raudio.c): иначе размеры структур могут не совпасть
#define MA_NO_JACK
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_MP3
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#include "external/miniaudio.h"

#if defined(__ANDROID__)
#include <jni.h>
#include <android_native_app_glue.h>
extern "C" struct android_app* GetAndroidApp(void);
#endif

namespace voice {

static const int RATE = 16000, CHUNK = 640;       // пакет - 40 мс
static const size_t JITTER = RATE * 100 / 1000, QMAX = RATE * 3 / 2;       // начинаем играть, накопив 100 мс; в очереди не больше 1,5 с

// ---- мю-закон (G.711): 16 бит -> 8 бит
static unsigned char enc(int16_t s) {
    int v = s, sign = 0;
    if (v < 0) { v = -v; sign = 0x80; }
    v = std::min(v, 32635) + 132;
    int e = 7;
    for (int m = 0x4000; e > 0 && !(v & m); m >>= 1) e--;
    return (unsigned char)~(sign | (e << 4) | ((v >> (e + 3)) & 0x0F));
}
static int16_t dec(unsigned char u) {
    u = (unsigned char)~u;
    int e = (u >> 4) & 7, v = ((((int)u & 0x0F) << 3) + 132) << e;
    v -= 132;
    return (int16_t)((u & 0x80) ? -v : v);
}

struct Src { std::deque<int16_t> q; bool run = false; };
static std::mutex gMx;
static std::map<uint32_t, Src> gSrc;
static std::vector<int16_t> gCap;
static std::atomic<bool> gTalk{false};
static std::atomic<float> gVol{1.0f};
static ma_device gIn, gOut;
static bool gInOn = false, gOutOn = false, gOutTried = false;
static int gMic = 0;

// свести очереди всех говорящих в out (n отсчётов)
static void mix(int16_t* out, int n) {
    std::lock_guard<std::mutex> lk(gMx);
    const float vol = gVol.load();
    for (int i = 0; i < n; i++) out[i] = 0;
    for (auto& kv : gSrc) {
        Src& s = kv.second;
        if (!s.run) { if (s.q.size() < JITTER) continue; s.run = true; }
        const int m = std::min(n, (int)s.q.size());
        for (int i = 0; i < m; i++) { const int v = out[i] + (int)std::lround(s.q[(size_t)i] * vol); out[i] = (int16_t)std::clamp(v, -32768, 32767); }
        s.q.erase(s.q.begin(), s.q.begin() + m);
        if (s.q.empty()) s.run = false;
    }
}
static void outCb(ma_device*, void* out, const void*, ma_uint32 frames) { mix((int16_t*)out, (int)frames); }
static void inCb(ma_device*, void*, const void* in, ma_uint32 frames) {
    if (!gTalk.load() || !in) return;
    std::lock_guard<std::mutex> lk(gMx);
    const int16_t* s = (const int16_t*)in;
    if (gCap.size() < (size_t)RATE * 2) gCap.insert(gCap.end(), s, s + frames);
}
#if defined(__ANDROID__)
// разрешение на микрофон: Android спрашивает игрока при первом нажатии кнопки разговора
static bool micAllowed(bool ask) {
    android_app* app = GetAndroidApp();
    if (!app || !app->activity) return false;
    JavaVM* vm = app->activity->vm; JNIEnv* env = nullptr;
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return false;
    jobject act = app->activity->clazz; jclass cls = env->GetObjectClass(act);
    jstring perm = env->NewStringUTF("android.permission.RECORD_AUDIO");
    bool ok = true;
    jmethodID chk = env->GetMethodID(cls, "checkSelfPermission", "(Ljava/lang/String;)I");
    if (env->ExceptionCheck()) { env->ExceptionClear(); chk = nullptr; }      // Android 5: разрешения выдаются при установке
    if (chk) ok = env->CallIntMethod(act, chk, perm) == 0;
    if (!ok && ask) {
        jmethodID req = env->GetMethodID(cls, "requestPermissions", "([Ljava/lang/String;I)V");
        if (env->ExceptionCheck()) { env->ExceptionClear(); req = nullptr; }
        if (req) { jobjectArray arr = env->NewObjectArray(1, env->FindClass("java/lang/String"), perm); env->CallVoidMethod(act, req, arr, 58); env->DeleteLocalRef(arr); }
    }
    env->DeleteLocalRef(perm); env->DeleteLocalRef(cls);
    vm->DetachCurrentThread();
    return ok;
}
#else
static bool micAllowed(bool) { return true; }
#endif
static void startIn() {
    if (gInOn) return;
    static int tries = 0;
    if (!micAllowed(tries == 0)) { tries++; gMic = 2; return; }
    if (tries > 40) return;
    tries++;
    ma_device_config c = ma_device_config_init(ma_device_type_capture);
    c.capture.format = ma_format_s16; c.capture.channels = 1; c.sampleRate = RATE; c.dataCallback = inCb;
    if (ma_device_init(nullptr, &c, &gIn) != MA_SUCCESS) { gMic = 2; return; }
    if (ma_device_start(&gIn) != MA_SUCCESS) { ma_device_uninit(&gIn); gMic = 2; return; }
    gInOn = true; gMic = 1;
}
static void startOut() {
    if (gOutOn || gOutTried) return;
    gOutTried = true;
    ma_device_config c = ma_device_config_init(ma_device_type_playback);
    c.playback.format = ma_format_s16; c.playback.channels = 1; c.sampleRate = RATE; c.dataCallback = outCb;
    if (ma_device_init(nullptr, &c, &gOut) != MA_SUCCESS) return;
    if (ma_device_start(&gOut) != MA_SUCCESS) { ma_device_uninit(&gOut); return; }
    gOutOn = true;
}

void setTalk(bool on) {
    static int frames = 0;
    if (on && !gInOn && (frames++ % 30) == 0) startIn();      // нет микрофона - пробуем снова раз в полсекунды, пока держат клавишу
    if (!on) frames = 0;
    gTalk.store(on && gInOn);
}
bool talking() { return gTalk.load(); }
int micState() { return gMic; }
void setVolume(float v) { gVol.store(std::clamp(v, 0.0f, 2.0f)); }
int capture(std::string* out, int max) {
    std::lock_guard<std::mutex> lk(gMx);
    int n = 0;
    const bool flush = !gTalk.load();                                // клавишу отпустили: отправляем и неполный хвост
    while (n < max && (gCap.size() >= (size_t)CHUNK || (flush && !gCap.empty()))) {
        const size_t m = std::min(gCap.size(), (size_t)CHUNK);
        out[n].resize(m);
        for (size_t i = 0; i < m; i++) out[n][i] = (char)enc(gCap[i]);
        gCap.erase(gCap.begin(), gCap.begin() + (long)m);
        n++;
    }
    return n;
}
void feed(uint32_t from, const std::string& data) {
    if (data.empty() || data.size() > 4000 || gVol.load() <= 0.001f) return;
    startOut();
    std::lock_guard<std::mutex> lk(gMx);
    Src& s = gSrc[from];
    for (unsigned char ch : data) s.q.push_back(dec(ch));
    while (s.q.size() > QMAX) s.q.pop_front();                       // сеть отстала: старое выбрасываем, чтобы голос не запаздывал
}
void debugTone(int samples) {
    static int ph = 0;
    std::lock_guard<std::mutex> lk(gMx);
    for (int i = 0; i < samples && gCap.size() < (size_t)RATE * 2; i++) gCap.push_back((int16_t)(9000.0 * std::sin((ph++) * 2.0 * 3.14159265 * 440.0 / RATE)));
}
void stop() {
    gTalk.store(false);
    if (gInOn) { ma_device_uninit(&gIn); gInOn = false; }
    if (gOutOn) { ma_device_uninit(&gOut); gOutOn = false; }
    std::lock_guard<std::mutex> lk(gMx);
    gSrc.clear(); gCap.clear();
}
bool selfTest() {
    // 1) сжатие: синус 440 Гц после сжатия и разжатия почти тот же (шум меньше 4 % размаха), тишина остаётся тишиной
    double err = 0, pw = 0;
    for (int i = 0; i < RATE; i++) { const int16_t s = (int16_t)(12000.0 * std::sin(i * 2.0 * 3.14159265 * 440.0 / RATE)), d = dec(enc(s)); err += (double)(d - s) * (d - s); pw += (double)s * s; }
    const double snr = 10.0 * std::log10(pw / std::max(err, 1.0));
    const bool codec = snr > 30.0 && std::abs(dec(enc(0))) < 8 && dec(enc(32767)) > 30000 && dec(enc(-32768)) < -30000;
    // 2) запись -> пакеты: 1 600 отсчётов дают два полных пакета, после отпускания клавиши уходит хвост
    { std::lock_guard<std::mutex> lk(gMx); gCap.clear(); gSrc.clear(); for (int i = 0; i < 1600; i++) gCap.push_back((int16_t)(8000.0 * std::sin(i * 0.2))); }
    std::string pk[8];
    gTalk.store(true); const int n1 = capture(pk, 8);
    gTalk.store(false); std::string tail[4]; const int n2 = capture(tail, 4);
    const bool packs = n1 == 2 && pk[0].size() == (size_t)CHUNK && n2 == 1 && tail[0].size() == 320;
    // 3) приём: первый пакет ещё не играет (ждём 100 мс запаса), с третьим - играет; два голоса складываются
    const float v0 = gVol.load(); gVol.store(1.0f); gOutTried = true;      // звуковую карту в проверке не открываем
    std::vector<int16_t> o(320);
    feed(7, pk[0]); mix(o.data(), 320);
    bool silent = true; for (int16_t s : o) if (s) silent = false;
    feed(7, pk[1]); feed(7, tail[0]); feed(9, pk[0]); feed(9, pk[1]); feed(9, tail[0]);
    mix(o.data(), 320);
    int peak = 0; for (int16_t s : o) peak = std::max(peak, std::abs((int)s));
    const bool mixed = silent && peak > 9000 && peak < 17000;
    size_t left = 0; { std::lock_guard<std::mutex> lk(gMx); for (auto& kv : gSrc) left += kv.second.q.size(); gSrc.clear(); }
    gVol.store(v0); gOutTried = false;
    printf("VOICETEST codec=%d (snr %.1f dB) packets=%d (%d+%d) mix=%d (peak %d) left=%d %s\n", (int)codec, snr, (int)packs, n1, n2, (int)mixed, peak, (int)left, codec && packs && mixed ? "PASS" : "FAIL");
    return codec && packs && mixed;
}

}  // namespace voice
