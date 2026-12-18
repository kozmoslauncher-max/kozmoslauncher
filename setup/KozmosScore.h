// KozmosScore.h - sistem puani ve onerilen ayarlar (Kozmos launcher + KozmosSetup ortak)
//
// Oyun Xbox kodunu Kozmos Cekirdek ile calistirir: yuk hem islemcide hem kare olusturma boru hattindadir.
// Olcum (play.log, 12 is parcacigi + RTX 3090): oyun icinde temel kare 22-31 FPS ve islemciye bagli; GPU ~5 ms.
// Bu yuzden temel FPS siniri ulasilabilir tutulur: ulasilamayan 60 sinirindan 4X kare olusturma duzensiz
// aralikla calisir ve kirilma/hayalet goruntu artar. 30 sabit temel + 4X, 40-60 dalgalanan temelden daha akicidir.
// İki profil sunulur:
//   * 0 = Dengeli: kararlilik ve en dusuk gecikme odakli (30/40/60 FPS, 2X/3X FG)
//   * 1 = Yuksek Akicilik (Onerilen): 4X odakli, kirilmalari azaltan ince ayarlarla (DLSS K / Prewarm / DOF kapali)
// Gerekli: <windows.h>, <dxgi.h> (dxgi.lib).
#pragma once
#include <windows.h>
#include <dxgi.h>
#include <string>

namespace kzsc {

struct Hw {
    std::wstring gpuName, cpuName;
    UINT vendor = 0;
    unsigned long long vramMB = 0, ramMB = 0;
    int threads = 0;
    int rtxGen = 0;  // 20/30/40/50, 0 = RTX degil
    int amdGen = 0;  // 50/60/70/90, 0 = RX degil
};

struct Rec {
    int cpu = 0, gpu = 0, ram = 0, total = 0;
    int tier = 1;                // 0 dusuk, 1 orta, 2 yuksek, 3 ultra
    int fps = 30;                // 30 / 40 / 60
    const char* fg = "off";      // off / 2x / 3x / 4x
    const char* upscaler = "fsr";
};

inline int FgMult(const char* fg) {
    if (!fg) return 1;
    if (fg[0] == '4') return 4;
    if (fg[0] == '3') return 3;
    if (fg[0] == '2') return 2;
    return 1;
}

inline int DefaultFluidMode(const Hw& h) {
    return (h.vendor == 0x10DE && h.rtxGen >= 30 && h.threads >= 8) ? 1 : 0;
}

inline int ParseRtxGen(const std::wstring& gpuName, UINT vendor) {
    if (vendor != 0x10DE && gpuName.find(L"NVIDIA") == std::wstring::npos && gpuName.find(L"RTX") == std::wstring::npos) return 0;
    std::wstring u = gpuName;
    for (auto& c : u) c = static_cast<wchar_t>(towupper(c));
    size_t p = u.find(L"RTX");
    if (p == std::wstring::npos) return 0;
    size_t i = p + 3;
    while (i < u.size() && (u[i] == L' ' || u[i] == L'-' || u[i] == L'_')) ++i;
    if (i < u.size() && u[i] >= L'2' && u[i] <= L'9') return (u[i] - L'0') * 10;
    // Workstation NVIDIA RTX A2000/A4000/A5000/A6000 (Ampere = 30), Ada / PRO / Titan RTX
    if (i + 1 < u.size() && u[i] == L'A' && u[i + 1] >= L'1' && u[i + 1] <= L'9') return 30;
    if (u.find(L"ADA") != std::wstring::npos) return 40;
    if (u.find(L"PRO") != std::wstring::npos || u.find(L"BLACKWELL") != std::wstring::npos) return 50;
    return 20;
}

inline void Detect(Hw& h) {
    IDXGIFactory1* f = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f)))) {
        IDXGIAdapter1* a = nullptr;
        for (UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 d{};
            a->GetDesc1(&d);
            a->Release();
            if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            unsigned long long mb = d.DedicatedVideoMemory / (1024ull * 1024ull);
            if (mb > h.vramMB) { h.vramMB = mb; h.vendor = d.VendorId; h.gpuName = d.Description; }
        }
        f->Release();
    }
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    h.ramMB = ms.ullTotalPhys / (1024ull * 1024ull);
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    h.threads = static_cast<int>(si.dwNumberOfProcessors);
    wchar_t cpu[256] = {};
    DWORD sz = sizeof(cpu);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, nullptr,
                     cpu, &sz) == ERROR_SUCCESS) {
        h.cpuName = cpu;
        while (!h.cpuName.empty() && h.cpuName.back() == L' ') h.cpuName.pop_back();
        while (!h.cpuName.empty() && h.cpuName.front() == L' ') h.cpuName.erase(0, 1);
    }
    h.rtxGen = ParseRtxGen(h.gpuName, h.vendor);
    size_t pa = h.gpuName.find(L"RX ");
    if (pa != std::wstring::npos && pa + 3 < h.gpuName.size()) {
        wchar_t c = h.gpuName[pa + 3];
        if (c == L'9') h.amdGen = 90;
        else if (c == L'7') h.amdGen = 70;
        else if (c == L'6') h.amdGen = 60;
        else if (c >= L'4' && c <= L'5') h.amdGen = 50;
    }
}

inline Rec Recommend(const Hw& h, int mode = 0) {
    Rec r;
    int t = h.threads;
    r.cpu = t >= 24 ? 45 : t >= 20 ? 41 : t >= 16 ? 37 : t >= 12 ? 30 : t >= 8 ? 22 : t >= 6 ? 15 : 8;
    unsigned long long v = h.vramMB;
    int vb = v >= 16000 ? 4 : v >= 11500 ? 3 : v >= 9500 ? 2 : v >= 7500 ? 1 : 0;
    if (h.vendor == 0x10DE) {
        r.gpu = (h.rtxGen >= 50 ? 36 : h.rtxGen >= 40 ? 31 : h.rtxGen >= 30 ? 25 : h.rtxGen >= 20 ? 18 : 8) + vb;
        if (h.rtxGen == 0 && v >= 5500) r.gpu += 4;
    } else if (h.vendor == 0x1002) {
        int genBonus = h.amdGen >= 70 ? 2 : (h.amdGen >= 60 ? 0 : -3);
        r.gpu = (v >= 16000 ? 18 : v >= 11500 ? 15 : v >= 7500 ? 11 : 6) + genBonus;
        if (r.gpu < 5) r.gpu = 5;
    } else if (h.vendor == 0x8086) {
        r.gpu = v >= 7500 ? 14 : 6;
    } else {
        r.gpu = 6;
    }
    if (r.gpu > 40) r.gpu = 40;
    unsigned long long m = h.ramMB;
    r.ram = m >= 60000 ? 15 : m >= 30000 ? 13 : m >= 15000 ? 9 : m >= 11000 ? 6 : 3;
    r.total = r.cpu + r.gpu + r.ram;
    r.tier = r.total >= 75 ? 3 : r.total >= 55 ? 2 : r.total >= 35 ? 1 : 0;
    if (h.vendor == 0x1002) {
        if (r.total > 65) r.total = 65;
        int maxAmdTier = (v >= 11500 && h.amdGen >= 60) ? 2 : 1;
        if (r.tier > maxAmdTier) r.tier = maxAmdTier;
    }
    if (v < 4000) r.tier = 0;
    else if (v < 6000 && r.tier > 1) r.tier = 1;
    if (m < 15000 && r.tier > 1) r.tier = 1;
    bool rtx = h.vendor == 0x10DE && h.rtxGen >= 20;
    bool amd = h.vendor == 0x1002;
    // AMD ve non-RTX kartlarda Intel XeSS (ve 12GB+ AMD'de XeFG 2X), FSR'a gore daha temiz goruntu ve daha az takilma verir
    r.upscaler = rtx ? "dlss" : "xess";
    if (mode == 1) {
        if (rtx) {
            r.fps = t >= 20 ? 40 : 30;
            r.fg = (h.rtxGen >= 30) ? "4x" : "3x";
        } else if (amd) {
            r.fps = t >= 16 ? 40 : 30;
            r.fg = (v >= 11500) ? "2x" : "off";
        } else {
            r.fps = t >= 12 ? 40 : 30;
            r.fg = "off";
        }
    } else {
        if (rtx) {
            r.fps = t >= 32 ? 60 : t >= 16 ? 40 : 30;
            r.fg = (h.rtxGen >= 40 || (h.rtxGen >= 30 && h.vramMB >= 11500)) ? "3x" : "2x";
        } else if (amd) {
            r.fps = t >= 16 ? 40 : 30;
            r.fg = (v >= 11500 && h.amdGen >= 60) ? "2x" : "off";
        } else {
            r.fps = t >= 16 ? 40 : 30;
            r.fg = "off";
        }
    }
    return r;
}

}  // namespace kzsc
