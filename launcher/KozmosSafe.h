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
    bool lowVram = false;
    bool amd = false;
    const char* stream = "default";
    const char* console = "series-x";
    bool texDown = false;
    bool rtLow = false;
    const char* prepare = "full";
};

inline Safe Profile(const kzsc::Hw& h) {
    Safe s;
    unsigned long long v = h.vramMB;
    s.amd = (h.vendor == 0x1002);
    s.lowVram = (v > 0 && v < 9000);
    if (v > 0 && v < 6500) {
        s.stream = "3000";
    } else if (v > 0 && v < 9000) {
        s.stream = "3800";
    } else if ((v > 0 && v <= 10800) || (h.ramMB > 0 && h.ramMB <= 18000)) {
        s.stream = "4500";
    } else if (v > 0 && v <= 12800) {
        s.stream = "5500";
    }
    if (s.lowVram) {
        s.texDown = true;
        s.rtLow = true;
    }
    if (v > 0 && v < 6500) s.console = "series-s";
    if (s.amd) {
        s.rtLow = true;
        if (v < 11500) s.texDown = true;
        s.prepare = "balanced";
    }
    if (h.ramMB > 0 && h.ramMB <= 18000) s.prepare = "balanced";
    return s;
}

// RT ile ilgili [untested] anahtarlari (rtLow iken "low" yazilir)
inline bool IsRtKey(const char* k) {
    return k && (!strcmp(k, "bvh_quality") || !strcmp(k, "rt_directional_shadows") || !strcmp(k, "rt_local_shadows"));
}

}  // namespace kzsf
