// ShopSim — отличия платформ (см. plat.h)
#include "plat.h"
#include "raymath.h"
#include <cmath>
#include <cstring>
#include <fstream>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#if defined(PLATFORM_ANDROID)
#include <android/log.h>
#include <android/asset_manager.h>
#include <android_native_app_glue.h>
extern "C" {
struct android_app* GetAndroidApp(void);
extern int rlAndroidTapCount;               // эти четыре - из изменённого rcore_android.c
extern Vector2 rlAndroidTaps[16];
extern int rlAndroidBackCount;
extern void (*rlAndroidPauseHook)(void);
}
#endif

namespace plat {

bool touch = false;
bool panMode = false;

bool isAndroid() {
#if defined(PLATFORM_ANDROID)
    return true;
#else
    return false;
#endif
}

// ------------------------------------------------------------------ файлы
bool readBytes(const std::string& path, std::vector<unsigned char>& out) {
    out.clear();
    int size = 0;
    unsigned char* d = LoadFileData(path.c_str(), &size);
    if (!d) return false;
    if (size > 0) out.assign(d, d + size);
    UnloadFileData(d);
    return true;
}

bool readText(const std::string& path, std::string& out) {
    std::vector<unsigned char> b;
    if (!readBytes(path, b)) { out.clear(); return false; }
    out.assign(b.begin(), b.end());
    return true;
}

bool exists(const std::string& path) {
#if defined(PLATFORM_ANDROID)
    struct android_app* app = GetAndroidApp();
    if (app && app->activity && app->activity->assetManager) {
        AAsset* a = AAssetManager_open(app->activity->assetManager, path.c_str(), AASSET_MODE_UNKNOWN);
        if (a) { AAsset_close(a); return true; }
    }
    if (app && app->activity && app->activity->internalDataPath) {
        std::string full = std::string(app->activity->internalDataPath) + "/" + path;
        std::ifstream f(full, std::ios::binary);
        return (bool)f;
    }
    return false;
#else
    return FileExists(path.c_str());
#endif
}

bool writeText(const std::string& path, const std::string& text) {
#if defined(PLATFORM_ANDROID)
    // raylib сам подставляет личную папку приложения; вложенных папок там нет - имя должно быть простым
    return SaveFileData(path.c_str(), (void*)text.data(), (int)text.size());
#else
    std::string dir = GetDirectoryPath(path.c_str());
    if (!dir.empty() && !DirectoryExists(dir.c_str())) MakeDirectory(dir.c_str());
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write(text.data(), (std::streamsize)text.size());
    return (bool)f;
#endif
}

// ------------------------------------------------------------------ журнал
static std::vector<std::string> gWarn;
static std::string gInfo[4];
static bool gProblem = false, gVerbose = false;

static void logCallback(int level, const char* fmt, va_list args) {
    char buf[1024];
    vsnprintf(buf, sizeof(buf), fmt, args);
#if defined(PLATFORM_ANDROID)
    int prio = level >= LOG_ERROR ? ANDROID_LOG_ERROR : level == LOG_WARNING ? ANDROID_LOG_WARN : level == LOG_INFO ? ANDROID_LOG_INFO : ANDROID_LOG_DEBUG;
    __android_log_print(prio, "ShopSim", "%s", buf);
#else
    if (level >= LOG_WARNING || gVerbose) {
        const char* tag = level >= LOG_ERROR ? "ERROR: " : level == LOG_WARNING ? "WARNING: " : level == LOG_INFO ? "INFO: " : "DEBUG: ";
        printf("%s%s\n", tag, buf);
        fflush(stdout);
    }
#endif
    std::string t = buf;
    auto grab = [&](const char* key, int slot) {
        size_t k = t.find(key);
        if (k != std::string::npos && gInfo[slot].empty()) gInfo[slot] = t.substr(k + strlen(key));
    };
    grab("> Renderer: ", 0); grab("> Version:  ", 1); grab("> GLSL:     ", 2); grab("ShopSim: display ", 3);
    if (level >= LOG_WARNING && t.rfind("ShopSim:", 0) != 0) {
        if (gWarn.size() < 40) gWarn.push_back(t);
        if (t.find("SHADER") != std::string::npos || t.find("FBO") != std::string::npos || t.find("TEXTURE") != std::string::npos ||
            t.find("IMAGE") != std::string::npos || t.find("нет текстуры") != std::string::npos) gProblem = true;
    }
    if (level == LOG_FATAL) exit(1);
}

void installLog(bool verbose) { gVerbose = verbose; SetTraceLogCallback(logCallback); }
const std::vector<std::string>& logWarnings() { return gWarn; }
bool logProblem() { return gProblem; }
const std::string& logInfo(int i) { return gInfo[i < 0 || i > 3 ? 0 : i]; }

static std::function<void()> gTick;
void setTick(std::function<void()> fn) { gTick = std::move(fn); }
void tick() { if (gTick) gTick(); }

// ------------------------------------------------------------------ ввод
static std::vector<Touch> gT;
static std::vector<Vector2> gP;
static Vector2 gPos = {0, 0}, gDelta = {0, 0};
static bool gLP = false, gLD = false, gLR = false, gRP = false, gRD = false, gRR = false, gMD = false, gBack = false;
static float gWheel = 0, gPinch = 1;
static bool gMulti = false;             // идёт жест двумя пальцами (или ждём, пока поднимут все пальцы)
static Vector2 gC = {0, 0};
static float gD = 0;

const std::vector<Touch>& touches() { return gT; }
const std::vector<Vector2>& presses() { return gP; }
Vector2 pos() { return gPos; }
Vector2 delta() { return gDelta; }
bool pressed() { return gLP; }
bool down() { return gLD; }
bool released() { return gLR; }
bool rpressed() { return gRP; }
bool rdown() { return gRD; }
bool rreleased() { return gRR; }
bool mdown() { return gMD; }
float wheel() { return gWheel; }
float pinch() { return gPinch; }
bool back() { return gBack; }

bool pressedIn(Rectangle r) {
    for (Vector2 p : gP)
        if (CheckCollisionPointRec(p, r)) return true;
    return false;
}

void setPauseHook(void (*fn)()) {
#if defined(PLATFORM_ANDROID)
    rlAndroidPauseHook = fn;
#else
    (void)fn;
#endif
}

void beginFrame() {
    gT.clear(); gP.clear();
    gBack = IsKeyPressed(KEY_ESCAPE);
    gWheel = GetMouseWheelMove();
    gPinch = 1;
#if defined(PLATFORM_ANDROID)
    {
        int n = GetTouchPointCount();
        for (int i = 0; i < n && i < 8; i++) gT.push_back({GetTouchPointId(i), GetTouchPosition(i)});
        int taps = rlAndroidTapCount;
        if (taps > 16) taps = 16;
        for (int i = 0; i < taps; i++) gP.push_back(rlAndroidTaps[i]);
        rlAndroidTapCount = 0;
        if (rlAndroidBackCount > 0) { gBack = true; rlAndroidBackCount = 0; }
    }
#else
    if (touch) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) gT.push_back({0, GetMousePosition()});
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) gP.push_back(GetMousePosition());
#endif

    if (!touch) {
        gPos = GetMousePosition(); gDelta = GetMouseDelta();
        gLP = IsMouseButtonPressed(MOUSE_BUTTON_LEFT); gLD = IsMouseButtonDown(MOUSE_BUTTON_LEFT); gLR = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        gRP = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT); gRD = IsMouseButtonDown(MOUSE_BUTTON_RIGHT); gRR = IsMouseButtonReleased(MOUSE_BUTTON_RIGHT);
        gMD = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        return;
    }

    // --- сенсорный экран
    gLP = gLR = gRP = gRR = false;
    gMD = false;
    gDelta = {0, 0};
    int n = (int)gT.size();
    if (n >= 2) {
        Vector2 c = Vector2Scale(Vector2Add(gT[0].p, gT[1].p), 0.5f);
        float d = Vector2Distance(gT[0].p, gT[1].p);
        if (!gMulti) {
            gMulti = true; gRP = true;
        } else {
            gDelta = Vector2Subtract(c, gC);
            if (gD > 24 && d > 24) gPinch = std::fmin(std::fmax(d / gD, 0.8f), 1.25f);
        }
        gC = c; gD = d;
        gPos = c;
        gRD = true;
        gLD = false;                // начатое одним пальцем действие отменяется без срабатывания
    } else if (gMulti) {
        // один палец ещё лежит после жеста - ждём, пока поднимут все
        gLD = false;
        if (n == 0) { gMulti = false; gRD = false; gRR = true; }
    } else if (n == 1) {
        Vector2 p = gT[0].p;
        if (!gLD) { gLP = true; gLD = true; }
        else gDelta = Vector2Subtract(p, gPos);
        gPos = p;
    } else {
        if (gLD) { gLR = true; gLD = false; }
        else if (!gP.empty()) {
            // палец успел опуститься и подняться между кадрами: нажатие в этом кадре, отпускание в следующем
            gPos = gP.back();
            gLP = true; gLD = true;
        }
    }
#if !defined(PLATFORM_ANDROID)
    // проверка сенсорного режима на ПК: правая и средняя кнопки мыши заменяют жест двумя пальцами
    if (!gMulti) {
        gRP = gRP || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        gRR = gRR || IsMouseButtonReleased(MOUSE_BUTTON_RIGHT);
        bool r = IsMouseButtonDown(MOUSE_BUTTON_RIGHT), m = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        gRD = r; gMD = m;
        if ((r || m) && !gLD) { gPos = GetMousePosition(); gDelta = GetMouseDelta(); }
        if (!gLD && !r && !m) gPos = GetMousePosition();
    }
#endif
}

}  // namespace plat
