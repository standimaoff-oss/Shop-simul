// ShopSim, шаг 5.68 (см. hw.h)
#include "hw.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <thread>
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif !defined(PLATFORM_ANDROID)
#include <unistd.h>
#endif

namespace hw {

static std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
static bool has(const std::string& s, const char* k) { return s.find(k) != std::string::npos; }

int gpuClass(const std::string& name) {
    const std::string s = lower(name);
    if (s.empty()) return 1;
    if (has(s, "nvidia") || has(s, "geforce") || has(s, "quadro") || has(s, " rtx") || has(s, " gtx")) return 2;
    if (has(s, "radeon rx") || has(s, "radeon pro") || has(s, "firepro")) return 2;
    if (has(s, "intel")) {
        if (has(s, "arc")) return 2;
        if (has(s, "iris")) return 1;                              // Iris Plus / Iris Xe заметно быстрее HD Graphics
        if (has(s, "hd graphics") || has(s, "uhd graphics") || has(s, "gma") || has(s, "g41") || has(s, "g45") || has(s, "q45") || has(s, "bay trail") || has(s, "ivybridge") || has(s, "haswell") || has(s, "sandybridge")) return 0;
        return 1;
    }
    if (has(s, "radeon")) {
        if (has(s, " r2 ") || has(s, " r3 ") || has(s, " r4 ") || has(s, " r5 ") || has(s, " r6 ") || has(s, " r7 graphics") || has(s, "radeon hd") || has(s, "radeon(tm) hd")) return 0;
        return 1;                                                  // Vega и «Radeon Graphics» в новых Ryzen - средние
    }
    return 1;                                                      // программная отрисовка (llvmpipe) и всё незнакомое: настройки не трогаем
}

bool weakList(const std::string& names) {
    bool weak = false, strong = false;
    size_t a = 0;
    while (a <= names.size()) {
        size_t b = names.find(';', a); if (b == std::string::npos) b = names.size();
        const int c = gpuClass(names.substr(a, b - a));
        if (c == 0) weak = true; else if (c == 2) strong = true;
        a = b + 1;
    }
    return weak && !strong;
}

Info probe() {
    Info r;
    r.cores = (int)std::thread::hardware_concurrency();
#if defined(_WIN32)
    MEMORYSTATUSEX ms; ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) r.ramMB = (int)(ms.ullTotalPhys / (1024ull * 1024ull));
    DISPLAY_DEVICEA dd;
    for (DWORD i = 0; i < 16; i++) {
        ZeroMemory(&dd, sizeof(dd)); dd.cb = sizeof(dd);
        if (!EnumDisplayDevicesA(nullptr, i, &dd, 0)) break;
        const std::string n = dd.DeviceString;
        if (n.empty() || r.gpu.find(n) != std::string::npos) continue;
        if (!r.gpu.empty()) r.gpu += "; ";
        r.gpu += n;
    }
#elif !defined(PLATFORM_ANDROID)
    const long pages = sysconf(_SC_PHYS_PAGES), psz = sysconf(_SC_PAGE_SIZE);
    if (pages > 0 && psz > 0) r.ramMB = (int)((double)pages * (double)psz / (1024.0 * 1024.0));
#endif
    return r;
}

std::string lastGpu(const std::string& appDir) {
    std::ifstream f(appDir + "save/gpu.txt");
    std::string s; if (f) std::getline(f, s);
    while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}

bool selfTest() {
    struct T { const char* n; int c; };
    static const T t[] = {
        {"Intel(R) HD Graphics 620", 0}, {"Mesa Intel(R) HD Graphics 620 (KBL GT2)", 0}, {"Intel(R) UHD Graphics 630", 0}, {"Intel(R) HD Graphics", 0},
        {"ANGLE (Intel, Intel(R) HD Graphics 520 Direct3D11 vs_5_0 ps_5_0)", 0}, {"AMD Radeon(TM) R5 Graphics", 0}, {"AMD Radeon HD 8400", 0},
        {"Intel(R) Iris(R) Xe Graphics", 1}, {"AMD Radeon(TM) Graphics", 1}, {"AMD Radeon(TM) Vega 8 Graphics", 1}, {"llvmpipe (LLVM 15.0.7, 256 bits)", 1}, {"", 1},
        {"NVIDIA GeForce GTX 1050/PCIe/SSE2", 2}, {"GeForce RTX 3060", 2}, {"AMD Radeon RX 580 Series", 2}, {"Intel(R) Arc(TM) A380 Graphics", 2},
    };
    int bad = 0;
    for (const T& q : t) if (gpuClass(q.n) != q.c) { std::printf("LOWTEST: %s -> %d, ожидалось %d\n", q.n, gpuClass(q.n), q.c); bad++; }
    const bool l1 = weakList("Intel(R) HD Graphics 620"), l2 = !weakList("Intel(R) UHD Graphics 630; NVIDIA GeForce GTX 1650"), l3 = !weakList("NVIDIA GeForce RTX 3060"), l4 = !weakList("");
    const Info i = probe();
    const bool pass = bad == 0 && l1 && l2 && l3 && l4 && i.cores > 0;
    std::printf("LOWTEST names=%d bad=%d lists=%d%d%d%d cores=%d ram_mb=%d gpu=\"%s\" %s\n", (int)(sizeof(t) / sizeof(t[0])), bad, (int)l1, (int)l2, (int)l3, (int)l4, i.cores, i.ramMB, i.gpu.c_str(), pass ? "PASS" : "FAIL");
    return pass;
}

}
