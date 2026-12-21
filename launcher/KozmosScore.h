// KozmosScore.h - gercek donanim ve kare suresi (frame-time) simulasyon motoru
// (Kozmos launcher + KozmosSetup ortak)
//
// Iki mod desteklenir:
//   * 0 = Kalite: en temiz dogal goruntu, minimum FG / optik-akis artefakti
//   * 1 = Akicilik: CPU/GPU/VRAM ve monitor Hz'ine gore ulasilabilir en yuksek sabit temel FPS + temiz FG
// Gerekli: <windows.h>, <dxgi.h> (dxgi.lib).
#pragma once
#include <windows.h>
#include <winioctl.h>
#include <dxgi.h>
#include <algorithm>
#include <cstring>
#include <cwctype>
#include <string>

namespace kzsc {

struct Hw {
    std::wstring gpuName, cpuName;
    UINT vendor = 0;
    unsigned long long vramMB = 0, ramMB = 0;
    unsigned long long commitLimitMB = 0, pagefileMB = 0;
    int threads = 0;
    int rtxGen = 0;  // 20/30/40/50, 0 = RTX degil
    int amdGen = 0;  // 50/60/70/90, 0 = RX degil
    int monW = 1920, monH = 1080, monHz = 60;
    bool isSsd = true;
    int bottleneckClass = 1;  // 0 = Giris/Dusuk, 1 = Orta, 2 = Yuksek
    const char* bottleneckTag = "orta";
};

struct Rec {
    int cpu = 0, gpu = 0, ram = 0, total = 0;
    int tier = 1;                // 0 dusuk, 1 orta, 2 yuksek, 3 ultra
    int fps = 60;                // 30 / 40 / 60 / 90
    const char* fg = "off";      // off / 2x / 3x / 4x
    const char* upscaler = "fsr";
};

struct SimpleRec {
    int tier = 1;
    int fps = 60;
    const char* fg = "off";
    const char* upscaler = "xess";
    const char* upMode = "quality";
    const char* texDetail = "full";
    const char* console = "series-x";
    const char* res = "1920x1080";
};

struct SimResult {
    int tier = 2;
    int estCpuFps = 60;
    int estGpuFps = 60;
    int estBaseFps = 60;
    int targetFps = 60;      // 30 / 40 / 60 / 90 / 120
    const char* fg = "off";  // off / 2x / 3x / 4x
    int estOutFps = 60;
    const char* upscaler = "dlss";
    const char* upMode = "quality";
    const char* texDetail = "full";
    const char* console = "series-x";
    const char* res = "1920x1080";
    int estVramMB = 8000;
    const char* bottleneck = "Dengeli";
};

inline std::wstring UpperW(const std::wstring& s) {
    std::wstring u = s;
    for (auto& c : u) c = static_cast<wchar_t>(towupper(c));
    return u;
}

inline int FgMult(const char* fg) {
    if (!fg) return 1;
    if (fg[0] == '6') return 6;
    if (fg[0] == '5') return 5;
    if (fg[0] == '4') return 4;
    if (fg[0] == '3') return 3;
    if (fg[0] == '2') return 2;
    return 1;
}

inline int EstimateVramMB(int tier, const std::string& res, const std::string& texDetail, const std::string& fg, bool rtLow) {
    int t = std::max(0, std::min(3, tier));
    static const int kBase[4] = {4600, 6200, 8200, 10400};
    int mb = kBase[t];
    if (res == "1280x720") mb -= 600;
    else if (res == "2560x1440") mb += 1100;
    else if (res == "3440x1440") mb += 1600;
    else if (res == "3840x2160") mb += 2900;
    if (texDetail == "1 level down") mb -= 1300;
    else if (texDetail == "2 levels down") mb -= 2400;
    if (fg == "2x" || fg == "2X") mb += 700;
    else if (fg == "3x" || fg == "3X") mb += 950;
    else if (fg == "4x" || fg == "4X") mb += 1200;
    else if (fg == "5x" || fg == "5X") mb += 1400;
    else if (fg == "6x" || fg == "6X") mb += 1600;
    if (rtLow) mb -= 1100;
    return std::max(3200, mb);
}

inline double ResScale(const std::string& res) {
    if (res == "1280x720") return 1.65;
    if (res == "1920x1080") return 1.32;
    if (res == "3440x1440") return 0.84;
    if (res == "3840x2160") return 0.58;
    return 1.00;  // 2560x1440
}

inline double UpModeScale(const std::string& upMode) {
    if (upMode == "native") return 0.62;
    if (upMode == "balanced") return 1.18;
    if (upMode == "performance") return 1.36;
    if (upMode == "ultra performance") return 1.52;
    return 1.00;  // quality
}

inline const char* NativeResTag(const Hw& h) {
    const char* r = "1920x1080";
    if (h.monW >= 3800 && h.monH >= 2000) r = "3840x2160";
    else if (h.monW >= 3300 && h.monH >= 1300) r = "3440x1440";
    else if (h.monW >= 2400 && h.monH >= 1300) r = "2560x1440";
    else if (h.monW > 0 && h.monW < 1400) r = "1280x720";
    if (h.vramMB > 0 && h.vramMB <= 8600) {
        if (!strcmp(r, "3840x2160") || !strcmp(r, "3440x1440") || !strcmp(r, "2560x1440")) return "1920x1080";
    }
    if (!strcmp(r, "3840x2160") && h.vramMB > 0 && h.vramMB < 15500) return "2560x1440";
    return r;
}

inline int FindFirst4Digit(const std::wstring& u, size_t start) {
    for (size_t i = start; i + 4 <= u.size(); ++i) {
        if (u[i] >= L'0' && u[i] <= L'9' && u[i + 1] >= L'0' && u[i + 1] <= L'9' &&
            u[i + 2] >= L'0' && u[i + 2] <= L'9' && u[i + 3] >= L'0' && u[i + 3] <= L'9') {
            if (i + 4 < u.size() && u[i + 4] >= L'0' && u[i + 4] <= L'9') continue;
            return (u[i] - L'0') * 1000 + (u[i + 1] - L'0') * 100 + (u[i + 2] - L'0') * 10 + (u[i + 3] - L'0');
        }
    }
    return 0;
}

inline int EstimateCpuHighFps(const Hw& h) {
    int t = h.threads > 0 ? h.threads : 8;
    double base = (t >= 24) ? 46.0 : (t >= 20) ? 42.0 : (t >= 16) ? 38.0 : (t >= 12) ? 31.0 : (t >= 8) ? 25.0 : (t >= 6) ? 21.0 : 16.0;
    std::wstring u = UpperW(h.cpuName);
    double ipc = 1.00;
    size_t pr = u.find(L"RYZEN");
    if (pr != std::wstring::npos) {
        int model = FindFirst4Digit(u, pr);
        if (model >= 9000) ipc = 1.24;
        else if (model >= 7000) ipc = 1.18;  // 7xxx & 8xxx (Zen 4)
        else if (model >= 5000) ipc = 1.04;
        else if (model >= 3000) ipc = 0.90;
        else ipc = 0.80;
        if (u.find(L"X3D") != std::wstring::npos) ipc *= 1.15;
    } else if (u.find(L"CORE ULTRA") != std::wstring::npos) {
        ipc = 1.18;
    } else if (u.find(L"INTEL") != std::wstring::npos || u.find(L"CORE") != std::wstring::npos) {
        int model = 0;
        size_t pi = u.find(L"I9-");
        if (pi == std::wstring::npos) pi = u.find(L"I7-");
        if (pi == std::wstring::npos) pi = u.find(L"I5-");
        if (pi == std::wstring::npos) pi = u.find(L"I3-");
        if (pi != std::wstring::npos) {
            size_t d = pi + 3;
            while (d < u.size() && u[d] >= L'0' && u[d] <= L'9') {
                model = model * 10 + (u[d] - L'0');
                ++d;
            }
        }
        if (model >= 13000) ipc = 1.16;
        else if (model >= 12000) ipc = 1.08;
        else if (model >= 10000) ipc = 0.94;
        else if (model > 0) ipc = 0.80;
    }
    double fps = base * ipc;
    return static_cast<int>(std::max(14.0, std::min(90.0, fps + 0.5)));
}

inline int EstimateGpuHigh1440Fps(const Hw& h) {
    std::wstring u = UpperW(h.gpuName);
    double gpu = 0.0;
    if (h.vendor == 0x10DE || u.find(L"RTX") != std::wstring::npos || u.find(L"GEFORCE") != std::wstring::npos) {
        if (u.find(L"5090") != std::wstring::npos) gpu = 115.0;
        else if (u.find(L"5080") != std::wstring::npos) gpu = 98.0;
        else if (u.find(L"5070 TI") != std::wstring::npos) gpu = 82.0;
        else if (u.find(L"5070") != std::wstring::npos) gpu = 72.0;
        else if (u.find(L"5060 TI") != std::wstring::npos) gpu = 60.0;
        else if (u.find(L"5060") != std::wstring::npos) gpu = 52.0;
        else if (u.find(L"4090") != std::wstring::npos) gpu = 105.0;
        else if (u.find(L"4080") != std::wstring::npos) gpu = 88.0;
        else if (u.find(L"4070 TI") != std::wstring::npos) gpu = 76.0;
        else if (u.find(L"4070 SUPER") != std::wstring::npos) gpu = 70.0;
        else if (u.find(L"4070") != std::wstring::npos) gpu = 64.0;
        else if (u.find(L"4060 TI") != std::wstring::npos) gpu = 50.0;
        else if (u.find(L"4060") != std::wstring::npos) gpu = 42.0;
        else if (u.find(L"4050") != std::wstring::npos) gpu = 32.0;
        else if (u.find(L"3090") != std::wstring::npos) gpu = 76.0;
        else if (u.find(L"3080 TI") != std::wstring::npos) gpu = 72.0;
        else if (u.find(L"3080") != std::wstring::npos) gpu = 66.0;
        else if (u.find(L"3070 TI") != std::wstring::npos) gpu = 54.0;
        else if (u.find(L"3070") != std::wstring::npos) gpu = 48.0;
        else if (u.find(L"3060 TI") != std::wstring::npos) gpu = 42.0;
        else if (u.find(L"3060") != std::wstring::npos) gpu = 35.0;
        else if (u.find(L"3050") != std::wstring::npos) gpu = 25.0;
        else if (u.find(L"2080 TI") != std::wstring::npos) gpu = 48.0;
        else if (u.find(L"2080") != std::wstring::npos) gpu = 40.0;
        else if (u.find(L"2070") != std::wstring::npos) gpu = 34.0;
        else if (u.find(L"2060") != std::wstring::npos) gpu = 28.0;
        else {
            gpu = (h.rtxGen >= 50) ? 82.0 : (h.rtxGen >= 40) ? 64.0 : (h.rtxGen >= 30) ? 48.0 : (h.rtxGen >= 20) ? 34.0 : 20.0;
            if (h.vramMB >= 20000) gpu += 12.0;
            else if (h.vramMB >= 15500) gpu += 6.0;
            else if (h.vramMB < 7500) gpu -= 6.0;
        }
    } else if (h.vendor == 0x1002 || u.find(L"RADEON") != std::wstring::npos || u.find(L"RX ") != std::wstring::npos) {
        if (u.find(L"9070 XT") != std::wstring::npos) gpu = 76.0;
        else if (u.find(L"9070") != std::wstring::npos) gpu = 66.0;
        else if (u.find(L"7900 XTX") != std::wstring::npos) gpu = 84.0;
        else if (u.find(L"7900 XT") != std::wstring::npos) gpu = 72.0;
        else if (u.find(L"7900 GRE") != std::wstring::npos) gpu = 62.0;
        else if (u.find(L"7800 XT") != std::wstring::npos) gpu = 55.0;
        else if (u.find(L"7700 XT") != std::wstring::npos) gpu = 46.0;
        else if (u.find(L"7600") != std::wstring::npos) gpu = 34.0;
        else if (u.find(L"6950") != std::wstring::npos || u.find(L"6900") != std::wstring::npos) gpu = 58.0;
        else if (u.find(L"6800") != std::wstring::npos) gpu = 50.0;
        else if (u.find(L"6750") != std::wstring::npos || u.find(L"6700") != std::wstring::npos) gpu = 40.0;
        else if (u.find(L"6650") != std::wstring::npos || u.find(L"6600") != std::wstring::npos) gpu = 30.0;
        else {
            gpu = (h.amdGen >= 90) ? 64.0 : (h.amdGen >= 70) ? 48.0 : (h.amdGen >= 60) ? 38.0 : 24.0;
            if (h.vramMB >= 15500) gpu += 6.0;
            else if (h.vramMB < 7500) gpu -= 6.0;
        }
    } else if (h.vendor == 0x8086 || u.find(L"ARC") != std::wstring::npos) {
        if (u.find(L"B580") != std::wstring::npos) gpu = 42.0;
        else if (u.find(L"A770") != std::wstring::npos) gpu = 36.0;
        else if (u.find(L"A750") != std::wstring::npos) gpu = 32.0;
        else gpu = 24.0;
    } else {
        gpu = (h.vramMB >= 15500) ? 48.0 : (h.vramMB >= 7500) ? 32.0 : 20.0;
    }
    if (u.find(L"LAPTOP") != std::wstring::npos || u.find(L"MOBILE") != std::wstring::npos || u.find(L"MAX-Q") != std::wstring::npos) {
        gpu *= 0.78;
    }
    return static_cast<int>(std::max(14.0, std::min(140.0, gpu + 0.5)));
}

inline SimResult Simulate(const Hw& h, int mode, int level, const std::string& resOverride = "") {
    static const double kCpuTier[4] = {1.32, 1.16, 1.00, 0.78};
    static const double kGpuTier[4] = {1.50, 1.22, 1.00, 0.72};
    SimResult s;
    int lv = std::max(0, std::min(3, level));
    s.tier = lv;

    bool rtx = (h.vendor == 0x10DE && h.rtxGen >= 20);
    bool amd = (h.vendor == 0x1002);
    bool rtLow = (amd || (h.vramMB > 0 && h.vramMB <= 8600) || (h.ramMB > 0 && h.ramMB <= 17000));
    bool needSeriesS = (h.vramMB > 0 && h.vramMB < 6800) || (h.vramMB > 0 && h.vramMB <= 8600 && h.ramMB > 0 && h.ramMB <= 17000);

    s.upscaler = rtx ? "dlss" : "xess";
    s.console = needSeriesS ? "series-s" : "series-x";
    s.res = NativeResTag(h);
    std::string activeRes = resOverride.empty() ? std::string(s.res) : resOverride;
    if (!resOverride.empty()) {
        if (resOverride == "1280x720") s.res = "1280x720";
        else if (resOverride == "1920x1080") s.res = "1920x1080";
        else if (resOverride == "2560x1440") s.res = "2560x1440";
        else if (resOverride == "3440x1440") s.res = "3440x1440";
        else if (resOverride == "3840x2160") s.res = "3840x2160";
    }
    if (h.vramMB > 0 && h.vramMB < 6500) s.texDetail = "2 levels down";
    else if (h.vramMB > 0 && h.vramMB <= 8600) s.texDetail = "1 level down";
    else s.texDetail = "full";

    int cpuHigh = EstimateCpuHighFps(h);
    int gpuHigh = EstimateGpuHigh1440Fps(h);
    double rScale = ResScale(activeRes);
    double probeGpu = gpuHigh * rScale * kGpuTier[lv];
    double probeCpu = cpuHigh * kCpuTier[lv];

    if (mode == 0) {
        // Kalite: asla native (DLAA) zorlama; sadece giris seviyesi dusuk VRAM'de balanced
        s.upMode = (h.vramMB > 0 && h.vramMB <= 8600 && probeGpu < 32.0) ? "balanced" : "quality";
    } else {
        // Akicilik: GPU darbogazindaysa balanced / performance sec
        if (probeGpu < probeCpu && probeGpu < 42.0) {
            s.upMode = (probeGpu * UpModeScale("balanced") < 28.0) ? "performance" : "balanced";
        } else {
            s.upMode = "quality";
        }
    }

    double uScale = UpModeScale(s.upMode);
    int estCpu = static_cast<int>(std::max(14.0, probeCpu + 0.5));
    double rawGpu = probeGpu * uScale;
    int probeVram = EstimateVramMB(lv, activeRes, s.texDetail, "off", rtLow);
    if (h.vramMB > 0 && probeVram > static_cast<int>(h.vramMB * 0.92)) {
        rawGpu *= 0.68;
    }
    int estGpu = static_cast<int>(std::max(12.0, rawGpu + 0.5));
    s.estCpuFps = estCpu;
    s.estGpuFps = estGpu;
    s.estBaseFps = std::min(estCpu, estGpu);

    bool entryPc = (h.bottleneckClass == 0) || (s.estBaseFps < 26);
    bool canFg2x = (rtx && h.rtxGen >= 20 && h.vramMB >= 7500) || (amd && h.amdGen >= 60 && h.vramMB >= 11500);
    bool canMfg3x = (rtx && h.rtxGen >= 20 && h.vramMB >= 7500);
    bool canMfg4x = (rtx && h.rtxGen >= 30 && h.vramMB >= 7500);

    // Tavan (Temel FPS Siniri):
    // - Giris / darbogaz PC'lerde 30-40 koruma
    // - Kalite modunda temiz 60 tavan (F10 canli ayari serbest kalir)
    // - Akicilik modunda yuksek sinif + >=120 Hz sistemlerde 120 tavan (LARP_FRAME_RATE=120 otomatik acilir),
    //   orta sinif + >=120 Hz sistemlerde 90/60, 60-75 Hz ekranlarda 60 tavan
    if (entryPc) {
        s.targetFps = (s.estBaseFps >= 32) ? 40 : 30;
    } else if (mode == 1 && h.monHz >= 120 && (h.bottleneckClass >= 2 || s.estBaseFps >= 45)) {
        s.targetFps = 120;
    } else if (mode == 1 && h.monHz >= 90 && (h.bottleneckClass >= 2 || s.estBaseFps >= 36)) {
        s.targetFps = 90;
    } else {
        s.targetFps = 60;
    }

    if (mode == 0) {
        // Kalite: DLSS/XeSS Kalite + temiz 2X FG (60 Hz ekranda temel >= 52 ise FG gereksiz)
        if (h.monHz <= 75 && s.estBaseFps >= 52) {
            s.fg = "off";
        } else {
            s.fg = canFg2x ? "2x" : "off";
        }
    } else {
        // Akicilik: yuksek Hz'de 4X / 3X MFG, 60-75 Hz'de gereksiz 4X yok
        if (h.monHz <= 75) {
            s.fg = (s.estBaseFps >= 52) ? "off" : (canFg2x ? "2x" : "off");
        } else if (s.estBaseFps >= 56) {
            s.fg = (canMfg3x && h.monHz >= 165) ? "3x" : (canFg2x ? "2x" : "off");
        } else if (!entryPc) {
            s.fg = canMfg4x ? "4x" : (canMfg3x ? "3x" : (canFg2x ? "2x" : "off"));
        } else {
            s.fg = canMfg3x ? "3x" : (canFg2x ? "2x" : "off");
        }
    }

    s.estVramMB = EstimateVramMB(lv, activeRes, s.texDetail, s.fg, rtLow);
    int effBase = std::min(s.estBaseFps, s.targetFps);
    s.estOutFps = effBase * FgMult(s.fg);

    if (h.vramMB > 0 && s.estVramMB > static_cast<int>(h.vramMB * 0.90)) s.bottleneck = "VRAM";
    else if (s.estCpuFps + 6 < s.estGpuFps) s.bottleneck = "CPU";
    else if (s.estGpuFps + 6 < s.estCpuFps) s.bottleneck = "GPU";
    else s.bottleneck = "Dengeli";
    return s;
}

inline SimResult SimulateCurrent(const Hw& h, int level, const std::string& res, const std::string& upMode,
                                 const std::string& texDetail, int fpsCap, const std::string& fgStr, bool rtLow) {
    static const double kCpuTier[4] = {1.32, 1.16, 1.00, 0.78};
    static const double kGpuTier[4] = {1.50, 1.22, 1.00, 0.72};
    SimResult s;
    int lv = std::max(0, std::min(3, level));
    s.tier = lv;
    std::string activeRes = res.empty() ? std::string(NativeResTag(h)) : res;
    std::string activeUp = upMode.empty() ? "quality" : upMode;
    std::string activeTex = texDetail.empty() ? "full" : texDetail;
    int cap = fpsCap > 0 ? fpsCap : 60;

    int cpuHigh = EstimateCpuHighFps(h);
    int gpuHigh = EstimateGpuHigh1440Fps(h);
    int estCpu = static_cast<int>(std::max(14.0, cpuHigh * kCpuTier[lv] + 0.5));
    double rawGpu = gpuHigh * ResScale(activeRes) * UpModeScale(activeUp) * kGpuTier[lv];
    s.estVramMB = EstimateVramMB(lv, activeRes, activeTex, fgStr, rtLow);
    if (h.vramMB > 0 && s.estVramMB > static_cast<int>(h.vramMB * 0.92)) {
        rawGpu *= 0.68;
    }
    int estGpu = static_cast<int>(std::max(12.0, rawGpu + 0.5));

    s.estCpuFps = estCpu;
    s.estGpuFps = estGpu;
    s.estBaseFps = std::min(estCpu, estGpu);
    s.targetFps = cap;
    int mult = FgMult(fgStr.c_str());
    s.fg = (mult == 6) ? "6x" : (mult == 5) ? "5x" : (mult == 4) ? "4x" : (mult == 3) ? "3x" : (mult == 2) ? "2x" : "off";
    s.estOutFps = std::min(s.estBaseFps, cap) * mult;
    if (h.vramMB > 0 && s.estVramMB > static_cast<int>(h.vramMB * 0.90)) s.bottleneck = "VRAM";
    else if (s.estCpuFps + 6 < s.estGpuFps) s.bottleneck = "CPU";
    else if (s.estGpuFps + 6 < s.estCpuFps) s.bottleneck = "GPU";
    else s.bottleneck = "Dengeli";
    return s;
}

inline int DefaultFluidMode(const Hw& h) {
    return (h.vendor == 0x10DE && h.rtxGen >= 30 && h.threads >= 8) ? 1 : 0;
}

inline int ParseRtxGen(const std::wstring& gpuName, UINT vendor) {
    if (vendor != 0x10DE && gpuName.find(L"NVIDIA") == std::wstring::npos && gpuName.find(L"RTX") == std::wstring::npos) return 0;
    std::wstring u = UpperW(gpuName);
    size_t p = u.find(L"RTX");
    if (p == std::wstring::npos) return 0;
    size_t i = p + 3;
    while (i < u.size() && (u[i] == L' ' || u[i] == L'-' || u[i] == L'_')) ++i;
    if (i < u.size() && u[i] >= L'2' && u[i] <= L'9') return (u[i] - L'0') * 10;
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
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm)) {
        if (dm.dmPelsWidth >= 800 && dm.dmPelsHeight >= 600) {
            h.monW = static_cast<int>(dm.dmPelsWidth);
            h.monH = static_cast<int>(dm.dmPelsHeight);
        }
        if (dm.dmDisplayFrequency >= 30 && dm.dmDisplayFrequency <= 500) {
            h.monHz = static_cast<int>(dm.dmDisplayFrequency);
        }
    }
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    h.ramMB = ms.ullTotalPhys / (1024ull * 1024ull);
    h.commitLimitMB = ms.ullTotalPageFile / (1024ull * 1024ull);
    h.pagefileMB = h.commitLimitMB > h.ramMB ? (h.commitLimitMB - h.ramMB) : 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    h.threads = static_cast<int>(si.dwNumberOfProcessors);
    h.isSsd = true;
    {
        HANDLE pd = CreateFileW(L"\\\\.\\PhysicalDrive0", 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (pd != INVALID_HANDLE_VALUE) {
            STORAGE_PROPERTY_QUERY q{StorageDeviceSeekPenaltyProperty, PropertyStandardQuery};
            DEVICE_SEEK_PENALTY_DESCRIPTOR d{};
            DWORD ret = 0;
            if (DeviceIoControl(pd, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), &d, sizeof(d), &ret, nullptr))
                h.isSsd = (d.IncursSeekPenalty == FALSE);
            CloseHandle(pd);
        }
    }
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
    bool tinyVram = (h.vramMB > 0 && h.vramMB < 6800);
    bool lowVram = (h.vramMB > 0 && h.vramMB <= 8600);
    bool lowRam = (h.ramMB > 0 && h.ramMB <= 17000);
    bool veryLowCpu = (h.threads > 0 && h.threads < 8);
    if (tinyVram || (lowVram && lowRam) || (h.ramMB > 0 && h.ramMB < 14000) || veryLowCpu) {
        h.bottleneckClass = 0;
        h.bottleneckTag = (h.ramMB > 0 && h.ramMB < 14000) || (lowVram && lowRam) ? "ram" : (tinyVram ? "vram" : "cpu");
    } else if (h.vramMB >= 15500 && h.ramMB >= 28000 && h.threads >= 12) {
        h.bottleneckClass = 2;
        h.bottleneckTag = "yuksek";
    } else {
        h.bottleneckClass = 1;
        h.bottleneckTag = "orta";
    }
}

inline Rec Recommend(const Hw& h, int mode = 0) {
    Rec r;
    int cpuHigh = EstimateCpuHighFps(h);
    int gpu1440 = EstimateGpuHigh1440Fps(h);
    r.cpu = std::min(45, std::max(8, static_cast<int>(cpuHigh * 0.85)));
    r.gpu = std::min(40, std::max(6, static_cast<int>(gpu1440 * 0.45)));
    if (h.vendor == 0x1002 && h.vramMB > 0 && h.vramMB < 11500 && r.gpu > 24) r.gpu = 24;
    unsigned long long m = h.ramMB;
    r.ram = m >= 60000 ? 15 : m >= 30000 ? 13 : m >= 15000 ? 9 : m >= 11000 ? 6 : 3;
    r.total = std::min(100, r.cpu + r.gpu + r.ram);
    r.tier = r.total >= 86 ? 3 : r.total >= 62 ? 2 : r.total >= 40 ? 1 : 0;
    if (h.vramMB > 0 && h.vramMB < 4000) r.tier = 0;
    else if (h.vramMB > 0 && h.vramMB < 6000 && r.tier > 1) r.tier = 1;
    if (m > 0 && m < 15000 && r.tier > 1) r.tier = 1;
    if (h.vendor == 0x1002 && h.vramMB > 0 && h.vramMB < 11500 && r.tier > 1) r.tier = 1;

    SimResult sim = Simulate(h, mode, r.tier);
    r.fps = sim.targetFps;
    r.fg = sim.fg;
    r.upscaler = sim.upscaler;
    return r;
}

inline SimpleRec RecommendSimple(const Hw& h, int simpleMode) {
    // simpleMode: 0 = Akicilik, 1 = Otomatik (Donanima Ozel), 2 = Kalite
    int simMode = (simpleMode == 0) ? 1 : (simpleMode == 2) ? 0 : DefaultFluidMode(h);
    Rec rec = Recommend(h, simMode);
    int tier = rec.tier;
    if (simpleMode == 0) tier = std::max(0, rec.tier - 1);
    else if (simpleMode == 2) tier = std::min(3, rec.tier + 1);
    if (h.vendor == 0x1002 && h.vramMB > 0 && h.vramMB < 11500 && tier > 1) tier = 1;
    SimResult sim = Simulate(h, simMode, tier);
    SimpleRec sr;
    sr.tier = sim.tier;
    sr.fps = sim.targetFps;
    sr.fg = sim.fg;
    sr.upscaler = sim.upscaler;
    sr.upMode = sim.upMode;
    sr.texDetail = sim.texDetail;
    sr.console = sim.console;
    sr.res = sim.res;
    return sr;
}

inline std::wstring SimulationNote(const Hw& h, int mode, int level = -1, const std::string& resOverride = "") {
    int lv = (level < 0) ? Recommend(h, mode).tier : std::max(0, std::min(3, level));
    SimResult s = Simulate(h, mode, lv, resOverride);
    int mult = FgMult(s.fg);
    int effBase = std::min(s.estBaseFps, s.targetFps);
    std::wstring line = L"Sim\u00FClasyon: CPU ~" + std::to_wstring(s.estCpuFps) + L" / GPU ~" + std::to_wstring(s.estGpuFps) + L" FPS  \u2022  ";
    if (mult > 1) {
        line += L"~" + std::to_wstring(effBase) + L" \u00D7 " + std::to_wstring(mult) + L"X = ~" + std::to_wstring(s.estOutFps) + L" FPS";
    } else {
        line += L"~" + std::to_wstring(s.estOutFps) + L" FPS (saf)";
    }
    line += L"  \u2022  Ekran: " + std::to_wstring(h.monH) + L"p " + std::to_wstring(h.monHz) + L" Hz";
    return line;
}

}  // namespace kzsc
