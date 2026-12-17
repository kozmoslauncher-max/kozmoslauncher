// kz_core.h - KozmosUpdater'in platformdan bagimsiz cekirdegi (Linux'ta da test edilir)
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n\xEF\xBB\xBF");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}
static std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find('\n', a);
        if (b == std::string::npos) b = s.size();
        std::string l = s.substr(a, b - a);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        out.push_back(l);
        a = b + 1;
    }
    return out;
}
static std::vector<int> verParts(std::string v) {
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v = v.substr(1);
    std::vector<int> p;
    int cur = 0;
    bool any = false;
    for (char c : v) {
        if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); any = true; }
        else if (c == '.') { p.push_back(cur); cur = 0; any = false; }
        else break;
    }
    if (any || !p.empty()) p.push_back(cur);
    return p;
}
static int verCmp(const std::string& a, const std::string& b) {
    auto x = verParts(a), y = verParts(b);
    size_t n = std::max(x.size(), y.size());
    for (size_t i = 0; i < n; i++) {
        int u = i < x.size() ? x[i] : 0, v = i < y.size() ? y[i] : 0;
        if (u != v) return u < v ? -1 : 1;
    }
    return 0;
}
static std::string normVer(std::string v) {
    v = trim(v);
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v = v.substr(1);
    return v;
}
static bool validVer(const std::string& v) {
    if (v.empty() || v.size() > 32) return false;
    for (char c : v) if (!((c >= '0' && c <= '9') || c == '.' || c == '-' || (c >= 'a' && c <= 'z'))) return false;
    return verParts(v).size() >= 2;
}

struct TrPair { std::string en, tr; };
static const TrPair kDefaultTr[] = {
#include "vodka_tr_table.inc"
};
static const char* kKnownSingle[] = {"Settings", "Picture", "Untested", "Controls", "Resolution", "Upscaler", "Vignette", "Gamma", "Tessellation"};

struct TrReport { int occ = 0, ok = 0, total = 0, fat = 0, uniq = 0; std::vector<std::string> skipped; };

static size_t findIn(const std::vector<uint8_t>& h, const uint8_t* n, size_t nl, size_t start, size_t end) {
    if (end > h.size()) end = h.size();
    if (nl == 0 || start >= end || end - start < nl) return SIZE_MAX;
    const uint8_t* b = h.data() + start;
    const uint8_t* e = h.data() + end;
    const uint8_t first = n[0];
    for (const uint8_t* p = b; p + nl <= e;) {
        p = (const uint8_t*)memchr(p, first, (size_t)(e - p) - nl + 1);
        if (!p) break;
        if (memcmp(p, n, nl) == 0) return (size_t)(p - h.data());
        ++p;
    }
    return SIZE_MAX;
}

static bool trPatch(std::vector<uint8_t>& raw, const std::vector<TrPair>& tr, TrReport& rep, std::string& err) {
    auto u16 = [&](size_t o) { return (uint32_t)raw[o] | ((uint32_t)raw[o + 1] << 8); };
    auto u32 = [&](size_t o) { return u16(o) | (u16(o + 2) << 16); };
    auto u64 = [&](size_t o) { return (uint64_t)u32(o) | ((uint64_t)u32(o + 4) << 32); };
    if (raw.size() < 0x200) { err = "dosya cok kucuk"; return false; }
    uint32_t e = u32(0x3C);
    if (e + 24 > raw.size() || memcmp(&raw[e], "PE\0\0", 4) != 0) { err = "PE imzasi yok"; return false; }
    size_t coff = e + 4;
    uint32_t nsec = u16(coff + 2), optsz = u16(coff + 16);
    size_t opt = coff + 20;
    if (u16(opt) != 0x20B) { err = "PE32+ degil"; return false; }
    uint64_t imageBase = u64(opt + 24);
    size_t so = opt + optsz;
    bool hr = false, hd = false;
    uint32_t rva = 0, rra = 0, rrs = 0, dra = 0, drs = 0;
    for (uint32_t i = 0; i < nsec; i++) {
        size_t s = so + i * 40;
        if (s + 40 > raw.size()) break;
        char nm[9] = {};
        memcpy(nm, &raw[s], 8);
        uint32_t va = u32(s + 12), rs = u32(s + 16), ra = u32(s + 20);
        if (!strcmp(nm, ".rdata")) { hr = true; rva = va; rra = ra; rrs = rs; }
        if (!strcmp(nm, ".data")) { hd = true; dra = ra; drs = rs; }
    }
    if (!hr || !hd) { err = ".rdata/.data yok"; return false; }
    size_t rEnd = (size_t)rra + rrs;
    std::pair<size_t, size_t> regions[2] = {{rra, rEnd}, {dra, (size_t)dra + drs}};
    rep = TrReport{};
    rep.total = (int)tr.size();
    for (auto& t : tr) {
        const std::string& en = t.en;
        const std::string& tv = t.tr;
        bool ascii = true;
        for (unsigned char ch : tv) if (ch < 0x20 || ch > 0x7E) ascii = false;
        if (tv.size() > en.size() || !ascii) { rep.skipped.push_back(en + ": ceviri uzun ya da ASCII disi"); continue; }
        std::vector<size_t> hits;
        for (size_t pos = rra;;) {
            size_t f = findIn(raw, (const uint8_t*)en.data(), en.size(), pos, rEnd);
            if (f == SIZE_MAX) break;
            hits.push_back(f);
            pos = f + 1;
        }
        if (hits.empty()) { rep.skipped.push_back(en + ": bu surumde yok"); continue; }
        std::vector<size_t> fat;
        for (size_t off : hits) {
            uint64_t ptr = imageBase + rva + (off - rra), len = en.size();
            uint8_t fp[16];
            for (int k = 0; k < 8; k++) { fp[k] = (uint8_t)(ptr >> (8 * k)); fp[8 + k] = (uint8_t)(len >> (8 * k)); }
            for (auto& rg : regions)
                if (findIn(raw, fp, 16, rg.first, rg.second) != SIZE_MAX) { fat.push_back(off); break; }
        }
        std::vector<size_t> targets;
        bool known = std::any_of(std::begin(kKnownSingle), std::end(kKnownSingle), [&](const char* k) { return en == k; });
        if (!fat.empty()) { targets = fat; rep.fat++; }
        else if (hits.size() == 1 && (en.find(' ') != std::string::npos || known)) { targets = hits; rep.uniq++; }
        else { rep.skipped.push_back(en + ": belirsiz (" + std::to_string(hits.size()) + " eslesme)"); continue; }
        std::string padded = tv;
        padded.resize(en.size(), ' ');
        for (size_t off : targets) { memcpy(&raw[off], padded.data(), padded.size()); rep.occ++; }
    }
    rep.ok = rep.fat + rep.uniq;
    return true;
}

static std::string jsonStr(const std::string& j, const std::string& key) {
    size_t k = j.find("\"" + key + "\"");
    if (k == std::string::npos) return "";
    size_t c = j.find(':', k), q1 = j.find('"', c + 1), q2 = q1 == std::string::npos ? q1 : j.find('"', q1 + 1);
    if (c == std::string::npos || q1 == std::string::npos || q2 == std::string::npos) return "";
    return j.substr(q1 + 1, q2 - q1 - 1);
}
