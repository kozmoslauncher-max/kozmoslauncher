// KozmosUpdater - Kozmos icin VODKA calisma zamani guncelleyicisi
//
// Ne yapar:
//   * GitHub'dan VODKA'nin son (ya da senin onayladigin "stable") surumunu bulur
//   * vodka-win64.zip'i indirir, SHA256SUMS.txt ile dogrular
//   * staging'e acar, vodka.exe'ye Turkce arayuz yamasini uygular
//   * vodka\ icinde YALNIZCA upstream'e ait dosyalari degistirir; degisen her dosyanin
//     eski halini kozmos\rollback\vodka-<eski>\ altina yedekler (geri alinabilir)
//   * Kozmos'a ait dosyalara (protected.txt) ve vodka\ / kozmos\ disina asla yazmaz
//
// Komutlar:
//   KozmosUpdater status
//   KozmosUpdater check   [--force]                 (cikis: 0 guncel, 10 yeni surum var)
//   KozmosUpdater update  [--version X] [--zip Z --sums S] [--yes]
//   KozmosUpdater auto                              (updater.ini politikasina gore)
//   KozmosUpdater rollback
//   KozmosUpdater patch-tr                          (vodka.exe Turkce yamasini garanti et)
//   Ortak: --base <CNF-Larp-Community klasoru>
//
// Derleme (MSVC):  build.bat
// Derleme (mingw): x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -static -DUNICODE -D_UNICODE
//                  KozmosUpdater.cpp miniz.o -lwinhttp -lbcrypt -lversion -o KozmosUpdater.exe

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "miniz.h"
#include "kz_core.h"

#ifdef _MSC_VER
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "version.lib")
#endif

static const char* KOZMOS_UPDATER_VERSION = "1.1.0";

// ---------------------------------------------------------------- utils

static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static std::string U8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}
static std::wstring joinp(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}
static std::wstring parentDir(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"" : p.substr(0, i);
}
static std::wstring toBackslash(std::wstring s) {
    std::replace(s.begin(), s.end(), L'/', L'\\');
    return s;
}
static bool fileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static bool dirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring fullPath(const std::wstring& p) {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetFullPathNameW(p.c_str(), (DWORD)(sizeof(buf) / sizeof(buf[0])), buf, nullptr);
    if (!n || n >= sizeof(buf) / sizeof(buf[0])) return p;
    std::wstring r(buf, n);
    while (r.size() > 3 && (r.back() == L'\\' || r.back() == L'/')) r.pop_back();
    return r;
}
static bool isUnder(const std::wstring& path, const std::wstring& root) {
    std::wstring p = lower(fullPath(path)), r = lower(fullPath(root));
    if (p.size() < r.size()) return false;
    if (p.compare(0, r.size(), r) != 0) return false;
    return p.size() == r.size() || p[r.size()] == L'\\';
}
static bool mkdirs(const std::wstring& p) {
    if (p.empty() || dirExists(p)) return true;
    std::wstring par = parentDir(p);
    if (!par.empty() && par != p && !dirExists(par)) mkdirs(par);
    return CreateDirectoryW(p.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}
static bool readFile(const std::wstring& p, std::vector<uint8_t>& out) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    out.resize((size_t)sz.QuadPart);
    size_t off = 0;
    while (off < out.size()) {
        DWORD chunk = (DWORD)std::min<size_t>(out.size() - off, 1u << 24), got = 0;
        if (!ReadFile(h, out.data() + off, chunk, &got, nullptr) || !got) { CloseHandle(h); return false; }
        off += got;
    }
    CloseHandle(h);
    return true;
}
static bool writeFileAtomic(const std::wstring& p, const void* data, size_t n) {
    mkdirs(parentDir(p));
    std::wstring tmp = p + L".kztmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const uint8_t* b = (const uint8_t*)data;
    size_t off = 0;
    while (off < n) {
        DWORD chunk = (DWORD)std::min<size_t>(n - off, 1u << 24), put = 0;
        if (!WriteFile(h, b + off, chunk, &put, nullptr) || !put) { CloseHandle(h); DeleteFileW(tmp.c_str()); return false; }
        off += put;
    }
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}
static bool writeText(const std::wstring& p, const std::string& s) { return writeFileAtomic(p, s.data(), s.size()); }
static std::string readText(const std::wstring& p) {
    std::vector<uint8_t> v;
    if (!readFile(p, v)) return "";
    return std::string(v.begin(), v.end());
}
static bool removeTree(const std::wstring& dir) {
    if (!dirExists(dir)) return true;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(dir, L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring p = joinp(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) removeTree(p);
            else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return RemoveDirectoryW(dir.c_str()) != 0;
}
static void listFiles(const std::wstring& root, const std::wstring& rel, std::vector<std::wstring>& out) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(joinp(root, rel), L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        std::wstring r = rel.empty() ? n : rel + L"\\" + n;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) listFiles(root, r, out);
        else out.push_back(r);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
static std::string nowIso() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char b[64];
    snprintf(b, sizeof(b), "%04u-%02u-%02uT%02u:%02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}
static long long nowUnix() { return (long long)time(nullptr); }

// ---------------------------------------------------------------- logging

static std::wstring g_logPath;
static bool g_quiet = false;
static void logf(const char* fmt, ...) {
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (!g_quiet) { fputs(buf, stdout); fputc('\n', stdout); fflush(stdout); }
    if (!g_logPath.empty()) {
        HANDLE h = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            std::string l = "[" + nowIso() + "] " + buf + "\r\n";
            DWORD w;
            WriteFile(h, l.data(), (DWORD)l.size(), &w, nullptr);
            CloseHandle(h);
        }
    }
}

// ---------------------------------------------------------------- sha256

static std::string hex(const uint8_t* d, size_t n) {
    static const char* x = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; i++) { s += x[d[i] >> 4]; s += x[d[i] & 15]; }
    return s;
}
static std::string sha256(const uint8_t* data, size_t n) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hh = nullptr;
    uint8_t out[32] = {};
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return "";
    if (BCryptCreateHash(alg, &hh, nullptr, 0, nullptr, 0, 0) == 0) {
        size_t off = 0;
        while (off < n) {
            ULONG c = (ULONG)std::min<size_t>(n - off, 1u << 26);
            BCryptHashData(hh, (PUCHAR)data + off, c, 0);
            off += c;
        }
        BCryptFinishHash(hh, out, 32, 0);
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex(out, 32);
}
static std::string sha256v(const std::vector<uint8_t>& v) { return sha256(v.data(), v.size()); }
static std::string sha256File(const std::wstring& p) {
    std::vector<uint8_t> v;
    if (!readFile(p, v)) return "";
    return sha256v(v);
}

// ---------------------------------------------------------------- ini (UTF-8, simple)

struct Ini {
    std::map<std::string, std::map<std::string, std::string>> d;
    void load(const std::wstring& p) {
        std::string sec;
        for (auto& l0 : lines(readText(p))) {
            std::string l = trim(l0);
            if (l.empty() || l[0] == ';' || l[0] == '#') continue;
            if (l[0] == '[') { size_t e = l.find(']'); sec = l.substr(1, e == std::string::npos ? std::string::npos : e - 1); continue; }
            size_t eq = l.find('=');
            if (eq == std::string::npos) continue;
            d[sec][trim(l.substr(0, eq))] = trim(l.substr(eq + 1));
        }
    }
    std::string get(const std::string& s, const std::string& k, const std::string& def = "") const {
        auto i = d.find(s);
        if (i == d.end()) return def;
        auto j = i->second.find(k);
        return j == i->second.end() ? def : j->second;
    }
    void set(const std::string& s, const std::string& k, const std::string& v) { d[s][k] = v; }
    std::string dump() const {
        std::string o;
        for (auto& s : d) {
            o += "[" + s.first + "]\r\n";
            for (auto& kv : s.second) o += kv.first + "=" + kv.second + "\r\n";
            o += "\r\n";
        }
        return o;
    }
};

// ---------------------------------------------------------------- versions

// ---------------------------------------------------------------- http (WinHTTP)

struct HttpResult { DWORD status = 0; std::string location; std::vector<uint8_t> body; std::string err; };

static HttpResult httpGet(const std::wstring& url, bool followRedirects, size_t maxBytes = (size_t)512 << 20) {
    HttpResult r;
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { r.err = "URL cozumlenemedi"; return r; }
    HINTERNET ses = WinHttpOpen(L"KozmosUpdater/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) ses = WinHttpOpen(L"KozmosUpdater/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) { r.err = "WinHttpOpen basarisiz"; return r; }
    WinHttpSetTimeouts(ses, 15000, 15000, 30000, 60000);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    HINTERNET req = con ? WinHttpOpenRequest(con, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                             uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (!req) { r.err = "baglanti kurulamadi"; if (con) WinHttpCloseHandle(con); WinHttpCloseHandle(ses); return r; }
    if (!followRedirects) {
        DWORD pol = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof(pol));
    }
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr)) {
        r.err = "istek basarisiz (internet/guvenlik duvari?) kod=" + std::to_string(GetLastError());
    } else {
        DWORD st = 0, sz = sizeof(st);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &st, &sz, WINHTTP_NO_HEADER_INDEX);
        r.status = st;
        wchar_t loc[2048] = {};
        DWORD lsz = sizeof(loc);
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc, &lsz, WINHTTP_NO_HEADER_INDEX))
            r.location = U8(loc);
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail)) { r.err = "veri okunamadi"; break; }
            if (!avail) break;
            size_t old = r.body.size();
            if (old + avail > maxBytes) { r.err = "yanit cok buyuk"; break; }
            r.body.resize(old + avail);
            DWORD got = 0;
            if (!WinHttpReadData(req, r.body.data() + old, avail, &got)) { r.err = "veri okunamadi"; break; }
            r.body.resize(old + got);
        }
    }
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return r;
}

// ---------------------------------------------------------------- context

struct Ctx {
    std::wstring base, vodka, kozmos, state, cache, staging, rollback, logs;
    Ini cfg;
    std::string repo = "skuza-oss/vodka";
    std::string asset = "vodka-win64.zip";
    std::string channel = "latest";
    std::string manifestUrl;
    int keepRollbacks = 2;
    int checkHours = 6;
    bool autoUpdate = true;
    std::vector<std::wstring> protectedList;  // lower-case, backslash; "dir\" prefixes
    std::set<std::wstring> skipPrefixes;      // zip prefixes that are never installed (linux\)
};

static std::wstring exeDir() {
    wchar_t b[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, b, (DWORD)(sizeof(b) / sizeof(b[0])));
    return parentDir(std::wstring(b, n));
}

static bool initCtx(Ctx& c, const std::wstring& baseArg) {
    std::wstring b = baseArg;
    if (b.empty()) {
        std::wstring e = exeDir();
        if (dirExists(joinp(e, L"vodka"))) b = e;
        else if (dirExists(joinp(parentDir(e), L"vodka"))) b = parentDir(e);
        else {
            wchar_t la[MAX_PATH * 2] = {};
            GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH * 2);
            b = joinp(la, L"CNF-Larp-Community");
        }
    }
    c.base = fullPath(b);
    c.vodka = joinp(c.base, L"vodka");
    c.kozmos = joinp(c.base, L"kozmos");
    c.state = joinp(c.kozmos, L"state");
    c.cache = joinp(c.kozmos, L"cache");
    c.staging = joinp(c.kozmos, L"staging");
    c.rollback = joinp(c.kozmos, L"rollback");
    c.logs = joinp(c.kozmos, L"logs");
    mkdirs(c.state); mkdirs(c.logs);
    g_logPath = joinp(c.logs, L"updater.log");

    c.cfg.load(joinp(c.kozmos, L"updater.ini"));
    c.repo = c.cfg.get("vodka", "repo", c.repo);
    c.asset = c.cfg.get("vodka", "asset", c.asset);
    c.channel = lower(W(c.cfg.get("updater", "channel", c.channel))) == L"stable" ? "stable" : "latest";
    c.manifestUrl = c.cfg.get("updater", "manifest_url", "");
    c.keepRollbacks = std::max(1, atoi(c.cfg.get("updater", "keep_rollbacks", "2").c_str()));
    c.checkHours = std::max(0, atoi(c.cfg.get("updater", "check_interval_hours", "6").c_str()));
    c.autoUpdate = c.cfg.get("updater", "auto_update", "1") != "0";

    for (auto& l0 : lines(readText(joinp(c.kozmos, L"protected.txt")))) {
        std::string l = trim(l0);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        c.protectedList.push_back(lower(toBackslash(W(l))));
    }
    if (c.protectedList.empty()) {
        for (const wchar_t* p : {L"launch-vodka.ps1", L"bindings.ini", L"dlssg_sm86.ini", L"dlssg_sm86\\", L"dxgi.dll",
                                 L"winmm.dll", L"tr_yama\\", L"mfg\\", L"streamline\\", L"dlss\\", L"d3d12\\", L"sdl3.dll"})
            c.protectedList.push_back(p);
    }
    c.skipPrefixes = {L"linux\\"};

    if (!dirExists(c.vodka)) { logf("HATA: vodka klasoru yok: %s", U8(c.vodka).c_str()); return false; }
    return true;
}

static bool isProtected(const Ctx& c, const std::wstring& rel) {
    std::wstring r = lower(rel);
    for (auto& p : c.protectedList) {
        if (!p.empty() && p.back() == L'\\') { if (r.compare(0, p.size(), p) == 0) return true; }
        else if (r == p) return true;
    }
    return false;
}
// Kozmos'un yazabilecegi tek yerler: vodka\ ve kozmos\ (oyun klasoru ve D:\KozmosDublaj asla)
static bool safeTarget(const Ctx& c, const std::wstring& p) {
    if (lower(p).find(L"kozmosdublaj") != std::wstring::npos) return false;
    return isUnder(p, c.vodka) || isUnder(p, c.kozmos);
}

// ---------------------------------------------------------------- Turkce yama (patch_vodka_tr.py ile ayni algoritma)

static std::vector<TrPair> loadTr(const Ctx& c) {
    std::vector<TrPair> v;
    std::wstring p = joinp(joinp(c.kozmos, L"tr"), L"vodka-ui-tr.tsv");
    for (auto& l0 : lines(readText(p))) {
        std::string l = l0;
        if (!l.empty() && (unsigned char)l[0] == 0xEF) l = trim(l);
        if (l.empty() || l[0] == '#') continue;
        size_t t = l.find('\t');
        if (t == std::string::npos) continue;
        v.push_back({l.substr(0, t), l.substr(t + 1)});
    }
    if (v.empty()) v.assign(std::begin(kDefaultTr), std::end(kDefaultTr));
    return v;
}

static std::string trStateJson(const std::string& orig, const std::string& patched, const TrReport& r) {
    return "{\n  \"orig_sha256\": \"" + orig + "\",\n  \"patched_sha256\": \"" + patched + "\",\n  \"labels_ok\": " +
           std::to_string(r.ok) + ",\n  \"labels_total\": " + std::to_string(r.total) + "\n}";
}

// Bir klasordeki vodka.exe'nin Turkce yamali olmasini garanti eder (Python run_dir ile ayni mantik).
// changed=true ise dosya yazildi.
static int ensureTrInDir(const Ctx& c, const std::wstring& dir, bool& changed) {
    changed = false;
    std::wstring exe = joinp(dir, L"vodka.exe"), bak = exe + L".orig.bak", stp = exe + L".tr.json";
    std::vector<uint8_t> cur;
    if (!readFile(exe, cur)) { logf("HATA: okunamadi: %s", U8(exe).c_str()); return 2; }
    std::string curH = sha256v(cur);
    if (curH.size() != 64) { logf("HATA: SHA-256 hesaplanamadi, hicbir dosyaya dokunulmadi."); return 2; }
    std::string st = readText(stp);
    if (!st.empty() && jsonStr(st, "patched_sha256") == curH) { logf("Turkce yama: zaten uygulanmis."); return 0; }
    auto tr = loadTr(c);
    std::vector<uint8_t> orig;
    bool haveOrig = false;
    if (!st.empty() && jsonStr(st, "orig_sha256") == curH) { orig = cur; haveOrig = true; }
    else if (fileExists(bak)) {
        std::vector<uint8_t> b;
        if (readFile(bak, b)) {
            if (sha256v(b) == curH) { orig = cur; haveOrig = true; }
            else {
                std::vector<uint8_t> tmp = b;
                TrReport r; std::string err;
                if (trPatch(tmp, tr, r, err) && sha256v(tmp) == curH) {
                    if (safeTarget(c, stp)) writeText(stp, trStateJson(sha256v(b), curH, r));
                    logf("Turkce yama: zaten uygulanmis (durum dosyasi olusturuldu).");
                    return 0;
                }
            }
        }
    }
    if (!haveOrig) { orig = cur; logf("Yeni VODKA exe algilandi: orijinal yedek yenileniyor."); }
    if (!safeTarget(c, exe)) { logf("HATA: guvenli olmayan hedef"); return 2; }
    std::vector<uint8_t> out = orig;
    TrReport r; std::string err;
    if (!trPatch(out, tr, r, err)) { logf("HATA: Turkce yama: %s", err.c_str()); return 2; }
    if (!fileExists(bak) || sha256File(bak) != sha256v(orig)) {
        if (!writeFileAtomic(bak, orig.data(), orig.size())) { logf("HATA: orig.bak yazilamadi"); return 2; }
    }
    if (!writeFileAtomic(exe, out.data(), out.size())) { logf("HATA: vodka.exe yazilamadi (oyun acik mi?)"); return 2; }
    writeText(stp, trStateJson(sha256v(orig), sha256v(out), r));
    changed = true;
    logf("Turkce yama: %d yer, %d/%d etiket (fat-ptr=%d, tekil=%d)", r.occ, r.ok, r.total, r.fat, r.uniq);
    for (auto& s : r.skipped) logf("  atlandi: %s", s.c_str());
    return 0;
}

// ---------------------------------------------------------------- process guard

static bool gameRunning(std::string& which) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (s == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(s, &pe)) {
        do {
            std::wstring n = lower(pe.szExeFile);
            if (n == L"vodka.exe" || n == L"vodka-launcher.exe" || n == L"game_scarlett_master.exe") { found = true; which = U8(pe.szExeFile); break; }
        } while (Process32NextW(s, &pe));
    }
    CloseHandle(s);
    return found;
}

// ---------------------------------------------------------------- installed state

// vodka-launcher.exe FileVersion tasir (vodka.exe tasimaz): gercek kurulu surumun en guvenilir kaynagi
static std::string fileVersion(const std::wstring& p) {
    DWORD hnd = 0, n = GetFileVersionInfoSizeW(p.c_str(), &hnd);
    if (!n) return "";
    std::vector<uint8_t> b(n);
    if (!GetFileVersionInfoW(p.c_str(), 0, n, b.data())) return "";
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT l = 0;
    if (!VerQueryValueW(b.data(), L"\\", (void**)&fi, &l) || !fi) return "";
    char s[64];
    snprintf(s, sizeof(s), "%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS));
    return s;
}
static std::string installedVersion(const Ctx& c) {
    std::string lv = fileVersion(joinp(c.vodka, L"vodka-launcher.exe"));
    if (validVer(lv)) return lv;
    Ini st;
    st.load(joinp(c.state, L"vodka-installed.ini"));
    std::string v = st.get("vodka", "version");
    if (v.empty()) v = trim(readText(joinp(c.vodka, L"VERSION.txt")));
    return normVer(v);
}
// relpath(lower? no: original case) -> sha
static std::map<std::wstring, std::string> loadFileList(const std::wstring& p) {
    std::map<std::wstring, std::string> m;
    for (auto& l : lines(readText(p))) {
        if (l.empty() || l[0] == '#') continue;
        size_t t = l.find('\t');
        if (t == std::string::npos) continue;
        m[toBackslash(W(l.substr(0, t)))] = l.substr(t + 1);
    }
    return m;
}
static std::string dumpFileList(const std::map<std::wstring, std::string>& m) {
    std::string o = "# vodka\\ altinda upstream'e (ve Kozmos yamasina) ait dosyalar: yol<TAB>sha256\r\n";
    for (auto& kv : m) o += U8(kv.first) + "\t" + kv.second + "\r\n";
    return o;
}

// ---------------------------------------------------------------- resolve target version

static bool resolveLatest(const Ctx& c, std::string& ver, std::string& err) {
    HttpResult r = httpGet(W("https://github.com/" + c.repo + "/releases/latest"), false, 1 << 20);
    std::string loc = r.location;
    size_t t = loc.find("/releases/tag/");
    if ((r.status == 301 || r.status == 302 || r.status == 303 || r.status == 307) && t != std::string::npos) {
        ver = normVer(loc.substr(t + 14));
        if (validVer(ver)) return true;
    }
    // Yedek yol: GitHub API (saatte 60 istek siniri var)
    HttpResult a = httpGet(W("https://api.github.com/repos/" + c.repo + "/releases/latest"), true, 4 << 20);
    if (a.status == 200) {
        std::string j(a.body.begin(), a.body.end());
        ver = normVer(jsonStr(j, "tag_name"));
        if (validVer(ver)) return true;
    }
    err = "son surum bulunamadi (" + (r.err.empty() ? "HTTP " + std::to_string(r.status) : r.err) + ")";
    return false;
}

struct Target { std::string ver, pinnedZipSha, kozmosUrl, kozmosSha; };

static bool resolveTarget(const Ctx& c, Target& t, std::string& err) {
    if (c.channel == "stable") {
        if (c.manifestUrl.empty()) { err = "stable kanal icin manifest_url ayarlanmamis"; return false; }
        HttpResult r = httpGet(W(c.manifestUrl), true, 1 << 20);
        if (r.status != 200) { err = "manifest indirilemedi (" + (r.err.empty() ? "HTTP " + std::to_string(r.status) : r.err) + ")"; return false; }
        std::wstring tmp = joinp(c.state, L"channel-remote.ini");
        writeFileAtomic(tmp, r.body.data(), r.body.size());
        Ini m;
        m.load(tmp);
        t.ver = normVer(m.get("vodka", "stable"));
        t.pinnedZipSha = lower(W(m.get("vodka", "zip_sha256"))).empty() ? "" : U8(lower(W(m.get("vodka", "zip_sha256"))));
        if (!validVer(t.ver)) { err = "manifestte gecerli [vodka] stable= yok"; return false; }
        return true;
    }
    return resolveLatest(c, t.ver, err);
}

static void writeStatus(const Ctx& c, const std::string& installed, const std::string& latest, const std::string& msg) {
    Ini s;
    s.set("status", "installed", installed);
    s.set("status", "target", latest);
    s.set("status", "channel", c.channel);
    s.set("status", "available", (!latest.empty() && verCmp(latest, installed) > 0) ? "1" : "0");
    s.set("status", "last_check", nowIso());
    s.set("status", "last_check_unix", std::to_string(nowUnix()));
    s.set("status", "message", msg);
    s.set("status", "updater", KOZMOS_UPDATER_VERSION);
    writeText(joinp(c.state, L"update-status.ini"), s.dump());
}

// ---------------------------------------------------------------- zip extract

static bool extractZip(const Ctx& c, const std::vector<uint8_t>& zip, const std::wstring& dest,
                       std::map<std::wstring, std::string>& files, std::string& err) {
    mz_zip_archive za{};
    if (!mz_zip_reader_init_mem(&za, zip.data(), zip.size(), 0)) { err = "zip acilamadi"; return false; }
    mz_uint n = mz_zip_reader_get_num_files(&za);
    bool ok = true;
    for (mz_uint i = 0; i < n && ok; i++) {
        mz_zip_archive_file_stat fs;
        if (!mz_zip_reader_file_stat(&za, i, &fs)) { err = "zip girdisi okunamadi"; ok = false; break; }
        if (mz_zip_reader_is_file_a_directory(&za, i)) continue;
        std::wstring rel = toBackslash(W(fs.m_filename));
        while (!rel.empty() && rel[0] == L'\\') rel.erase(0, 1);
        if (rel.empty() || rel.find(L"..") != std::wstring::npos || rel.find(L':') != std::wstring::npos) { err = "supheli zip yolu: " + U8(rel); ok = false; break; }
        bool skip = false;
        for (auto& p : c.skipPrefixes) if (lower(rel).compare(0, p.size(), p) == 0) skip = true;
        if (skip) continue;
        size_t sz = 0;
        void* data = mz_zip_reader_extract_to_heap(&za, i, &sz, 0);
        if (!data) { err = "cikarilamadi: " + U8(rel); ok = false; break; }
        std::wstring out = joinp(dest, rel);
        if (!isUnder(out, dest) || !writeFileAtomic(out, data, sz)) { err = "yazilamadi: " + U8(out); ok = false; }
        else files[rel] = sha256((const uint8_t*)data, sz);
        mz_free(data);
    }
    mz_zip_reader_end(&za);
    return ok;
}

// ---------------------------------------------------------------- update

static int pruneRollbacks(const Ctx& c) {
    std::vector<std::pair<FILETIME, std::wstring>> dirs;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(c.rollback, L"vodka-*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back({fd.ftCreationTime, fd.cFileName}); } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(dirs.begin(), dirs.end(), [](auto& a, auto& b) { return CompareFileTime(&a.first, &b.first) > 0; });
    int removed = 0;
    for (size_t i = (size_t)c.keepRollbacks; i < dirs.size(); i++) {
        std::wstring d = joinp(c.rollback, dirs[i].second);
        if (safeTarget(c, d) && removeTree(d)) removed++;
    }
    return removed;
}

static int doUpdate(Ctx& c, std::string wantVer, const std::wstring& zipArg, const std::wstring& sumsArg) {
    std::string which;
    if (gameRunning(which)) { logf("Oyun/VODKA acik (%s). Kapatip tekrar dene.", which.c_str()); return 3; }
    std::string inst = installedVersion(c);
    std::string pinned;
    std::vector<uint8_t> zip, sums;

    if (!zipArg.empty()) {
        if (!readFile(zipArg, zip)) { logf("HATA: zip okunamadi: %s", U8(zipArg).c_str()); return 2; }
        if (sumsArg.empty() || !readFile(sumsArg, sums)) { logf("HATA: --sums SHA256SUMS.txt gerekli"); return 2; }
        if (wantVer.empty()) { logf("HATA: --zip ile birlikte --version gerekli"); return 2; }
    } else {
        if (wantVer.empty()) {
            Target t; std::string err;
            if (!resolveTarget(c, t, err)) { logf("HATA: %s", err.c_str()); writeStatus(c, inst, "", err); return 2; }
            wantVer = t.ver; pinned = t.pinnedZipSha;
            if (!inst.empty() && verCmp(wantVer, inst) < 0) {
                logf("Kanal surumu (v%s) kurulu surumden (v%s) eski; otomatik geri donus yapilmaz. Gerekirse: update --version %s",
                     wantVer.c_str(), inst.c_str(), wantVer.c_str());
                return 0;
            }
        }
    }
    wantVer = normVer(wantVer);
    if (!validVer(wantVer)) { logf("HATA: gecersiz surum: %s", wantVer.c_str()); return 2; }
    if (!inst.empty() && verCmp(wantVer, inst) == 0) {
        logf("VODKA zaten v%s.", inst.c_str());
        bool ch; ensureTrInDir(c, c.vodka, ch);
        writeStatus(c, inst, wantVer, "guncel");
        return 0;
    }
    logf("VODKA v%s -> v%s guncelleniyor (kanal: %s)", inst.empty() ? "?" : inst.c_str(), wantVer.c_str(), c.channel.c_str());

    if (zip.empty()) {
        std::string relBase = "https://github.com/" + c.repo + "/releases/download/v" + wantVer + "/";
        logf("Indiriliyor: %sSHA256SUMS.txt", relBase.c_str());
        HttpResult s = httpGet(W(relBase + "SHA256SUMS.txt"), true, 1 << 20);
        if (s.status != 200) { logf("HATA: SHA256SUMS indirilemedi (%s)", s.err.empty() ? ("HTTP " + std::to_string(s.status)).c_str() : s.err.c_str()); return 2; }
        sums = s.body;
        logf("Indiriliyor: %s%s", relBase.c_str(), c.asset.c_str());
        HttpResult z = httpGet(W(relBase + c.asset), true);
        if (z.status != 200) { logf("HATA: zip indirilemedi (%s)", z.err.empty() ? ("HTTP " + std::to_string(z.status)).c_str() : z.err.c_str()); return 2; }
        zip.swap(z.body);
        mkdirs(c.cache);
        writeFileAtomic(joinp(c.cache, W("vodka-" + wantVer + "-" + c.asset)), zip.data(), zip.size());
        writeFileAtomic(joinp(c.cache, W("vodka-" + wantVer + "-SHA256SUMS.txt")), sums.data(), sums.size());
    }

    // 1) dogrula
    std::string zipH = sha256v(zip), expect;
    if (zipH.size() != 64) { logf("HATA: SHA-256 hesaplanamadi"); return 2; }
    for (auto& l : lines(std::string(sums.begin(), sums.end()))) {
        std::string t = trim(l);
        size_t sp = t.find_first_of(" \t");
        if (sp == std::string::npos) continue;
        std::string name = trim(t.substr(sp));
        if (!name.empty() && name[0] == '*') name.erase(0, 1);
        if (name == c.asset) expect = U8(lower(W(t.substr(0, sp))));
    }
    if (expect.empty() || expect != zipH) { logf("HATA: SHA-256 uyusmuyor! beklenen=%s gelen=%s", expect.c_str(), zipH.c_str()); return 2; }
    if (!pinned.empty() && pinned != zipH) { logf("HATA: manifestteki sabit SHA-256 ile uyusmuyor"); return 2; }
    logf("SHA-256 dogrulandi: %s", zipH.c_str());

    // 2) staging'e ac
    std::wstring stg = joinp(c.staging, W("vodka-" + wantVer));
    if (!safeTarget(c, stg)) return 2;
    removeTree(stg);
    mkdirs(stg);
    std::map<std::wstring, std::string> newFiles;
    std::string err;
    if (!extractZip(c, zip, stg, newFiles, err)) { logf("HATA: %s", err.c_str()); removeTree(stg); return 2; }
    for (const wchar_t* req : {L"vodka.exe", L"vodka-launcher.exe"})
        if (!newFiles.count(req)) { logf("HATA: pakette %s yok, iptal.", U8(req).c_str()); removeTree(stg); return 2; }

    // 3) Turkce yama (staging'de)
    bool ch = false;
    if (ensureTrInDir(c, stg, ch) != 0) { removeTree(stg); return 2; }
    newFiles[L"vodka.exe"] = sha256File(joinp(stg, L"vodka.exe"));
    newFiles[L"vodka.exe.orig.bak"] = sha256File(joinp(stg, L"vodka.exe.orig.bak"));
    newFiles[L"vodka.exe.tr.json"] = sha256File(joinp(stg, L"vodka.exe.tr.json"));
    writeText(joinp(stg, L"VERSION.txt"), wantVer + "\r\n");
    newFiles[L"VERSION.txt"] = sha256File(joinp(stg, L"VERSION.txt"));

    // 4) plan
    std::wstring listPath = joinp(c.state, L"vodka-files.txt");
    auto oldFiles = loadFileList(listPath);
    std::map<std::wstring, std::wstring> oldLower;
    for (auto& kv : oldFiles) oldLower[lower(kv.first)] = kv.first;
    std::vector<std::wstring> toWrite, toRemove, skippedProt;
    for (auto& kv : newFiles) {
        if (isProtected(c, kv.first)) { skippedProt.push_back(kv.first); continue; }
        std::wstring dst = joinp(c.vodka, kv.first);
        if (fileExists(dst) && sha256File(dst) == kv.second) continue;
        toWrite.push_back(kv.first);
    }
    std::set<std::wstring> newLower;
    for (auto& kv : newFiles) newLower.insert(lower(kv.first));
    for (auto& kv : oldFiles)
        if (!newLower.count(lower(kv.first)) && !isProtected(c, kv.first) && fileExists(joinp(c.vodka, kv.first)))
            toRemove.push_back(kv.first);
    for (auto& p : skippedProt) logf("  korunuyor (yazilmadi): %s", U8(p).c_str());
    logf("Plan: %zu dosya yazilacak, %zu eski upstream dosyasi kaldirilacak.", toWrite.size(), toRemove.size());

    // 5) uygula (yedekle -> yaz), hata olursa geri al
    std::wstring rb = joinp(c.rollback, W("vodka-" + (inst.empty() ? std::string("onceki") : inst)));
    if (!safeTarget(c, rb)) return 2;
    if (dirExists(rb)) removeTree(rb);
    mkdirs(rb);
    std::string journal = "# KozmosUpdater geri alma gunlugu: R=degisti A=eklendi D=kaldirildi\r\nfrom=" + inst + "\r\nto=" + wantVer + "\r\n";
    std::vector<std::pair<char, std::wstring>> done;
    auto undo = [&]() {
        for (auto it = done.rbegin(); it != done.rend(); ++it) {
            std::wstring dst = joinp(c.vodka, it->second), bk = joinp(rb, it->second);
            if (it->first == 'A') DeleteFileW(dst.c_str());
            else { mkdirs(parentDir(dst)); CopyFileW(bk.c_str(), dst.c_str(), FALSE); }
        }
    };
    for (auto& rel : toWrite) {
        std::wstring dst = joinp(c.vodka, rel), src = joinp(stg, rel), bk = joinp(rb, rel);
        if (!safeTarget(c, dst)) { logf("HATA: guvenli olmayan hedef %s", U8(dst).c_str()); undo(); return 2; }
        char kind = 'A';
        if (fileExists(dst)) {
            mkdirs(parentDir(bk));
            if (!CopyFileW(dst.c_str(), bk.c_str(), FALSE)) { logf("HATA: yedeklenemedi %s", U8(rel).c_str()); undo(); return 2; }
            kind = 'R';
        }
        mkdirs(parentDir(dst));
        if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
            logf("HATA: yazilamadi %s (kod %lu). Degisiklikler geri aliniyor.", U8(rel).c_str(), GetLastError());
            undo();
            return 2;
        }
        done.push_back({kind, rel});
        journal += std::string(1, kind) + " " + U8(rel) + "\r\n";
    }
    for (auto& rel : toRemove) {
        std::wstring dst = joinp(c.vodka, rel), bk = joinp(rb, rel);
        mkdirs(parentDir(bk));
        if (!MoveFileExW(dst.c_str(), bk.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
            logf("UYARI: eski dosya tasinamadi %s", U8(rel).c_str());
            continue;
        }
        done.push_back({'D', rel});
        journal += "D " + U8(rel) + "\r\n";
    }
    // eski durum dosyalarini yedege koy
    CopyFileW(listPath.c_str(), joinp(rb, L"_vodka-files.txt").c_str(), FALSE);
    CopyFileW(joinp(c.state, L"vodka-installed.ini").c_str(), joinp(rb, L"_vodka-installed.ini").c_str(), FALSE);
    writeText(joinp(rb, L"_journal.txt"), journal);

    // 6) yeni durum
    std::map<std::wstring, std::string> keep;
    for (auto& kv : newFiles) if (!isProtected(c, kv.first)) keep[kv.first] = kv.second;
    writeText(listPath, dumpFileList(keep));
    Ini st;
    st.set("vodka", "version", wantVer);
    st.set("vodka", "zip_sha256", zipH);
    st.set("vodka", "installed_at", nowIso());
    st.set("vodka", "previous", inst);
    st.set("vodka", "rollback_dir", U8(rb));
    writeText(joinp(c.state, L"vodka-installed.ini"), st.dump());
    writeStatus(c, wantVer, wantVer, "guncellendi");
    removeTree(stg);
    int pr = pruneRollbacks(c);
    if (pr) logf("Eski geri alma klasoru temizlendi: %d", pr);
    logf("TAMAM: VODKA v%s kuruldu. Geri almak icin: KozmosUpdater rollback", wantVer.c_str());
    logf("Not: shader cache'e dokunulmadi; ilk acilista bir kez yeniden derleme olabilir.");
    return 0;
}

static int doRollback(Ctx& c) {
    std::string which;
    if (gameRunning(which)) { logf("Oyun/VODKA acik (%s). Kapatip tekrar dene.", which.c_str()); return 3; }
    Ini st;
    st.load(joinp(c.state, L"vodka-installed.ini"));
    std::wstring rb = W(st.get("vodka", "rollback_dir"));
    if (rb.empty() || !dirExists(rb) || !safeTarget(c, rb)) { logf("Geri alinacak kayit yok."); return 2; }
    std::string j = readText(joinp(rb, L"_journal.txt"));
    if (j.empty()) { logf("HATA: gunluk yok: %s", U8(rb).c_str()); return 2; }
    int n = 0;
    for (auto& l : lines(j)) {
        if (l.size() < 3 || l[1] != ' ' || (l[0] != 'R' && l[0] != 'A' && l[0] != 'D')) continue;
        std::wstring rel = toBackslash(W(l.substr(2)));
        std::wstring dst = joinp(c.vodka, rel), bk = joinp(rb, rel);
        if (!safeTarget(c, dst)) continue;
        if (l[0] == 'A') { DeleteFileW(dst.c_str()); n++; }
        else { mkdirs(parentDir(dst)); if (CopyFileW(bk.c_str(), dst.c_str(), FALSE)) n++; else logf("UYARI: geri yuklenemedi %s", U8(rel).c_str()); }
    }
    CopyFileW(joinp(rb, L"_vodka-files.txt").c_str(), joinp(c.state, L"vodka-files.txt").c_str(), FALSE);
    if (!CopyFileW(joinp(rb, L"_vodka-installed.ini").c_str(), joinp(c.state, L"vodka-installed.ini").c_str(), FALSE)) {
        Ini s2;
        s2.set("vodka", "version", st.get("vodka", "previous"));
        writeText(joinp(c.state, L"vodka-installed.ini"), s2.dump());
    }
    std::string prev = installedVersion(c);
    if (!prev.empty()) writeText(joinp(c.vodka, L"VERSION.txt"), prev + "\r\n");
    writeStatus(c, prev, "", "geri alindi");
    logf("Geri alindi: %d dosya. Kurulu surum: v%s", n, prev.c_str());
    return 0;
}

static int doCheck(Ctx& c, bool force, std::string* outTarget = nullptr) {
    std::string inst = installedVersion(c);
    Ini s;
    s.load(joinp(c.state, L"update-status.ini"));
    long long last = atoll(s.get("status", "last_check_unix", "0").c_str());
    if (!force && c.checkHours > 0 && nowUnix() - last < (long long)c.checkHours * 3600 && s.get("status", "installed") == inst) {
        std::string tv = s.get("status", "target");
        if (outTarget) *outTarget = tv;
        bool avail = !tv.empty() && verCmp(tv, inst) > 0;
        logf("Kurulu: v%s | %s kanal: v%s (onbellek) | %s", inst.c_str(), c.channel.c_str(), tv.c_str(), avail ? "YENI SURUM VAR" : "guncel");
        return avail ? 10 : 0;
    }
    Target t; std::string err;
    if (!resolveTarget(c, t, err)) { logf("Kontrol edilemedi: %s", err.c_str()); writeStatus(c, inst, "", err); return 2; }
    if (outTarget) *outTarget = t.ver;
    bool avail = verCmp(t.ver, inst) > 0;
    writeStatus(c, inst, t.ver, avail ? "yeni surum var" : "guncel");
    logf("Kurulu: v%s | %s kanal: v%s | %s", inst.c_str(), c.channel.c_str(), t.ver.c_str(), avail ? "YENI SURUM VAR" : "guncel");
    return avail ? 10 : 0;
}

// Kozmos Cekirdek (Kozmos'un kendi derledigi cekirdek): vodka\kozmos-cekirdek.txt varsa resmi surum
// indirilmez, Turkce yama uygulanmaz (Turkce yerlesik); cekirdek Kozmos guncelleme paketiyle gelir.
static bool kozmosCore(const Ctx& c, std::string* ver = nullptr) {
    std::wstring m = joinp(c.vodka, L"kozmos-cekirdek.txt");
    if (!fileExists(m)) return false;
    if (ver) {
        std::string t = readText(m);
        size_t e = t.find_first_of("\r\n");
        std::string v = trim(e == std::string::npos ? t : t.substr(0, e));
        if (v.size() >= 3 && (unsigned char)v[0] == 0xEF) v = v.substr(3);
        *ver = v.empty() ? std::string("kozmos") : v;
    }
    return true;
}

static int doStatus(Ctx& c) {
    logf("KozmosUpdater %s", KOZMOS_UPDATER_VERSION);
    logf("Klasor : %s", U8(c.base).c_str());
    logf("Kanal  : %s%s", c.channel.c_str(), c.channel == "stable" ? (" (" + c.manifestUrl + ")").c_str() : "");
    logf("Kurulu : v%s", installedVersion(c).c_str());
    Ini s;
    s.load(joinp(c.state, L"update-status.ini"));
    logf("Son kontrol: %s -> hedef v%s (%s)", s.get("status", "last_check", "-").c_str(), s.get("status", "target", "-").c_str(), s.get("status", "message", "").c_str());
    std::string st = readText(joinp(c.vodka, L"vodka.exe.tr.json"));
    bool patched = !st.empty() && jsonStr(st, "patched_sha256") == sha256File(joinp(c.vodka, L"vodka.exe"));
    logf("Turkce yama: %s", patched ? "uygulanmis" : "UYGULANMAMIS (KozmosUpdater patch-tr)");
    return 0;
}


// ---------------------------------------------------------------- main

static void usage() {
    puts("KozmosUpdater - VODKA guncelleyici (Kozmos)\n"
         "  status | check [--force] | update [--version X] [--zip Z --sums S] | auto | rollback | patch-tr\n"
         "  Kozmos Menu ve diger Kozmos dosyalari: launcher > GUNCELLEME > Kozmos Guncelleme Paketi\n"
         "  --base <klasor>  --quiet");
}

int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::wstring> a(argv + 1, argv + argc);
    std::wstring cmd, base, zip, sums;
    std::string ver;
    bool force = false;
    for (size_t i = 0; i < a.size(); i++) {
        std::wstring x = a[i];
        auto next = [&]() { return i + 1 < a.size() ? a[++i] : std::wstring(); };
        if (x == L"--base") base = next();
        else if (x == L"--version") ver = U8(next());
        else if (x == L"--zip") zip = next();
        else if (x == L"--sums") sums = next();
        else if (x == L"--force") force = true;
        else if (x == L"--quiet") g_quiet = true;
        else if (x == L"--yes") {}
        else if (cmd.empty()) cmd = lower(x);
        else { usage(); return 2; }
    }
    if (cmd.empty() || cmd == L"help" || cmd == L"-h" || cmd == L"--help") { usage(); return cmd.empty() ? 2 : 0; }

    // Ayni anda tek updater
    HANDLE mtx = CreateMutexW(nullptr, TRUE, L"Local\\KozmosUpdater");
    if (mtx && GetLastError() == ERROR_ALREADY_EXISTS) { puts("Baska bir KozmosUpdater calisiyor."); return 4; }

    Ctx c;
    if (!initCtx(c, base)) return 2;
    int rc = 2;
    std::string kozVer;
    bool kozCore = kozmosCore(c, &kozVer);
    if (kozCore && (cmd == L"status" || cmd == L"check" || cmd == L"update" || cmd == L"rollback" || cmd == L"auto" || cmd == L"patch-tr")) {
        if (cmd != L"patch-tr") writeStatus(c, kozVer, kozVer, "Kozmos Cekirdek: guncellemeler Kozmos paketiyle gelir");
        logf("Kozmos Cekirdek v%s: '%s' atlandi (Turkce yerlesik; cekirdek Kozmos guncelleme paketiyle gelir).", kozVer.c_str(), U8(cmd).c_str());
        if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }
        return 0;
    }
    if (cmd == L"status") rc = doStatus(c);
    else if (cmd == L"check") rc = doCheck(c, force);
    else if (cmd == L"update") rc = doUpdate(c, ver, zip, sums);
    else if (cmd == L"rollback") rc = doRollback(c);
    else if (cmd == L"patch-tr") { bool ch; rc = ensureTrInDir(c, c.vodka, ch); }
    else if (cmd == L"auto") {
        bool ch;
        ensureTrInDir(c, c.vodka, ch);
        std::string tv;
        int r = doCheck(c, force, &tv);
        rc = (r == 10 && c.autoUpdate) ? doUpdate(c, tv, L"", L"") : (r == 10 ? 10 : r);
    } else usage();
    if (mtx) { ReleaseMutex(mtx); CloseHandle(mtx); }
    return rc;
}
