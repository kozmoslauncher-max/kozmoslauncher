// KozmosSafe.h - dusuk VRAM (8 GB ve alti) ve AMD kartlar icin cokme onleyici guvenli profil
// (Kozmos launcher + KozmosSetup ortak; ikisinde de birebir ayni olmali)
//
// Puan ve FPS/FG onerisi KozmosScore.h'de kalir (AMD <= 65 puan, FSR en fazla 2X). Bu dosya yalnizca
// bellek tasmasini ve surucu kaynakli cokmeleri onleyen ek ayarlari verir:
//   * stream: options.ini stream_budget (MB) - kartin bellegi dolmadan doku/geometri butcesini dusurur
//   * console: kozmos.ini konsol - 6 GB alti kartlarda Series S (daha kucuk bellek havuzu)
//   * texDown: texture_detail = 1 level down
//   * rtLow: BVH ve RT golgeleri "low" (VRAM ve surucu derleyici yukunu azaltir)
//   * prepare: shader hazirligi (launch: --prepare-mode). NVIDIA'da full (oyun icinde derleme takilmasi olmaz),
//     AMD ve 16 GB alti RAM'de balanced (surucu derleyicisine ve sanal bellege daha az yuk)
#pragma once
#include <cstring>
#include "KozmosScore.h"

namespace kzsf {

struct Safe {
    int tierClass = 1;   // 0 = Giris/Dusuk, 1 = Orta, 2 = Yuksek
    bool lowVram = false;
    bool lowRam = false;
    bool lowThreads = false;
    bool allowNeural = false;
    bool amd = false;
    const char* stream = "default";
    const char* console = "series-x";
    bool texDown = false;
    bool rtLow = false;
    const char* prepare = "full";
    int hostRamFloorMB = 0;
    int dstorageZlibCapMB = 0;
    int inWorldWorkers = 0;
    int deferLists = -1;
    bool amdGlassSkip = false;
    bool amdAliasShare = false;
    bool amdRdnaExcl = false;
    bool amdSafeStart = false;
};

inline Safe Profile(const kzsc::Hw& h) {
    Safe s;
    unsigned long long v = h.vramMB;
    s.amd = (h.vendor == 0x1002);
    s.lowVram = (v > 0 && v <= 8600);
    s.lowRam = (h.ramMB > 0 && h.ramMB <= 17000);
    s.lowThreads = (h.threads > 0 && h.threads <= 12);
    s.tierClass = h.bottleneckClass;

    bool tinyVram = (v > 0 && v < 6800);
    if (v > 0 && v < 6500) {
        s.stream = "3000";
    } else if (v > 0 && v <= 8600) {
        s.stream = s.lowRam ? "3600" : "4200";
    } else if (v > 0 && v <= 10800) {
        s.stream = s.lowRam ? "4400" : "5000";
    } else if (v > 0 && v <= 12800) {
        s.stream = s.lowRam ? "4800" : "5600";
    } else if (s.lowRam) {
        s.stream = "5200";
    }
    s.console = (tinyVram || (s.lowVram && s.lowRam)) ? "series-s" : "series-x";
    s.texDown = s.lowVram || (s.amd && v < 11500);
    s.rtLow = s.lowVram || s.lowRam || s.amd;
    if (s.lowRam || tinyVram) {
        s.hostRamFloorMB = 768;
        s.dstorageZlibCapMB = 3072;
        s.inWorldWorkers = 2;
        s.prepare = "balanced";
    } else {
        s.hostRamFloorMB = 512;
        s.dstorageZlibCapMB = (h.ramMB >= 28000) ? 6144 : 4096;
    }
    if (s.lowThreads) {
        s.deferLists = 0;
        if (s.inWorldWorkers == 0) s.inWorldWorkers = (h.threads <= 8) ? 2 : 3;
    }
    if (s.amd) {
        s.rtLow = true;
        if (v < 11500) s.texDown = true;
        s.prepare = "balanced";
        s.amdGlassSkip = true;
        s.amdAliasShare = (v > 0 && v <= 12800);
        s.amdRdnaExcl = true;
        s.amdSafeStart = true;
        s.allowNeural = false;
    } else if (h.vendor == 0x10DE && h.rtxGen >= 30) {
        s.allowNeural = (!s.lowRam && !s.lowThreads && v >= 15500);
    }
    if (s.lowRam) s.prepare = "balanced";
    return s;
}

// RT ile ilgili [untested] anahtarlari (rtLow iken "low" yazilir)
inline bool IsRtKey(const char* k) {
    return k && (!strcmp(k, "bvh_quality") || !strcmp(k, "rt_directional_shadows") || !strcmp(k, "rt_local_shadows"));
}

}  // namespace kzsf
