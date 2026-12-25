// KozmosRpfMods: redirects GTA VI .rpf / .ttpf archive reads to D:\KozmosDublaj\rpf for VODKA v0.6.1.
#include <windows.h>
#include <winternl.h>
#include "minhook/include/MinHook.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace {

const wchar_t kSep = L'\\';
const uint8_t kSigCheck[] = {0x8A, 0x42, 0x08, 0xA8, 0x01, 0x0F, 0x94, 0xC2, 0xE9};

std::wstring g_dllDir;
std::wstring g_rpfDir;
std::wstring g_rpfDirLower;
std::wstring g_gameDirLower;
std::wstring g_profile;  // "full", "police_only", or "stock"
bool g_dublajActive = true;
FILE* g_log = nullptr;
std::mutex g_lock;
std::vector<std::pair<std::wstring, std::wstring>> g_mods;  // (normalized path below game root, full rebuilt file)
std::atomic<int> g_seen{0};
std::atomic<bool> g_sigDone{false};
DWORD g_sigRva = 0;

thread_local bool tl_inHook = false;

void logf(const wchar_t* fmt, ...) {
    if (!g_log) return;
    std::lock_guard<std::mutex> lock(g_lock);
    va_list ap;
    va_start(ap, fmt);
    vfwprintf(g_log, fmt, ap);
    va_end(ap);
    fputwc(L'\n', g_log);
    fflush(g_log);
}

std::wstring trimWs(const std::wstring& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) a++;
    size_t b = s.size();
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) b--;
    std::wstring r = s.substr(a, b - a);
    if (r.size() >= 2 && ((r.front() == L'"' && r.back() == L'"') || (r.front() == L'\'' && r.back() == L'\''))) {
        r = r.substr(1, r.size() - 2);
    }
    return r;
}

std::wstring lowerNorm(std::wstring s) {
    for (auto& c : s) c = (c == L'/') ? kSep : static_cast<wchar_t>(towlower(c));
    while (!s.empty() && s.back() == kSep) s.pop_back();
    if (s.rfind(L"\\\\?\\", 0) == 0) {
        if (s.rfind(L"\\\\?\\unc\\", 0) == 0) s = L"\\" + s.substr(7);
        else s = s.substr(4);
    }
    return s;
}

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], n);
    return out;
}

void loadConfig() {
    g_rpfDir = g_dllDir + L"\\rpf";
    std::wstring iniPath = g_dllDir + L"\\KozmosRpfMods.ini";
    FILE* f = _wfsopen(iniPath.c_str(), L"rb", _SH_DENYNO);
    if (!f) {
        logf(L"config %s not found; using default rpf_dir=%s", iniPath.c_str(), g_rpfDir.c_str());
        g_rpfDirLower = lowerNorm(g_rpfDir);
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string raw;
    if (sz > 0 && sz < 1024 * 1024) {
        raw.resize(static_cast<size_t>(sz));
        size_t got = fread(&raw[0], 1, raw.size(), f);
        raw.resize(got);
    }
    fclose(f);
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }
    std::wstring w = utf8ToWide(raw);
    size_t pos = 0;
    while (pos < w.size()) {
        size_t nl = w.find(L'\n', pos);
        if (nl == std::wstring::npos) nl = w.size();
        std::wstring line = trimWs(w.substr(pos, nl - pos));
        pos = nl + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring k = lowerNorm(trimWs(line.substr(0, eq)));
        std::wstring v = trimWs(line.substr(eq + 1));
        if (k == L"game_dir" && !v.empty()) g_gameDirLower = lowerNorm(v);
        else if (k == L"rpf_dir" && !v.empty()) {
            g_rpfDir = v;
            while (!g_rpfDir.empty() && (g_rpfDir.back() == L'\\' || g_rpfDir.back() == L'/')) g_rpfDir.pop_back();
        }
    }
    g_rpfDirLower = lowerNorm(g_rpfDir);
}

std::wstring collapseRel(const std::wstring& tail) {
    std::wstring out;
    size_t at = 0;
    while (at < tail.size()) {
        size_t end = tail.find(kSep, at);
        if (end == std::wstring::npos) end = tail.size();
        std::wstring part = tail.substr(at, end - at);
        if (!part.empty() && part != L".") out += kSep + part;
        at = end + 1;
    }
    return out;
}

std::wstring parentDir(std::wstring p) {
    while (!p.empty() && (p.back() == L'\\' || p.back() == L'/')) p.pop_back();
    size_t sl = p.find_last_of(L"\\/");
    return (sl == std::wstring::npos) ? L"" : p.substr(0, sl);
}

bool fileExistsW(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool endsWith(const std::wstring& s, const wchar_t* tail) {
    size_t n = wcslen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

bool isVehicleArchiveRel(const std::wstring& relLower) {
    if (relLower == L"\\levels.rpf" || relLower == L"\\data.rpf" || relLower == L"\\packs.rpf") return true;
    if (relLower.rfind(L"\\data\\ttdb\\vehicles\\", 0) == 0 && endsWith(relLower, L".ttpf")) return true;
    return false;
}

std::wstring readSmallText(const std::wstring& path) {
    FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO);
    if (!f) return L"";
    char buf[256]{};
    size_t got = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    std::string raw(buf, got);
    return trimWs(utf8ToWide(raw));
}

bool writeSmallTextAtomic(const std::wstring& path, const char* text) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0, len = static_cast<DWORD>(strlen(text));
    BOOL ok = WriteFile(h, text, len, &wr, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || wr != len) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}

bool applySliceToFile(const std::wstring& srcPath, const std::wstring& dstPath, uint64_t dstOffset) {
    HANDLE hr = CreateFileW(srcPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hr == INVALID_HANDLE_VALUE) {
        logf(L"[profile] ERROR opening slice %s (%lu)", srcPath.c_str(), GetLastError());
        return false;
    }
    LARGE_INTEGER srcSize{};
    if (!GetFileSizeEx(hr, &srcSize) || srcSize.QuadPart <= 0) {
        CloseHandle(hr);
        logf(L"[profile] ERROR invalid slice size %s", srcPath.c_str());
        return false;
    }
    HANDLE hw = CreateFileW(dstPath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hw == INVALID_HANDLE_VALUE) {
        CloseHandle(hr);
        logf(L"[profile] ERROR opening target %s (%lu)", dstPath.c_str(), GetLastError());
        return false;
    }
    LARGE_INTEGER dstPos{};
    dstPos.QuadPart = static_cast<LONGLONG>(dstOffset);
    if (!SetFilePointerEx(hw, dstPos, nullptr, FILE_BEGIN)) {
        CloseHandle(hw);
        CloseHandle(hr);
        logf(L"[profile] ERROR seek %s @ %llu (%lu)", dstPath.c_str(), static_cast<unsigned long long>(dstOffset), GetLastError());
        return false;
    }
    constexpr size_t kChunk = 16u << 20;
    std::vector<uint8_t> buf(kChunk);
    uint64_t left = static_cast<uint64_t>(srcSize.QuadPart);
    bool ok = true;
    while (left > 0) {
        DWORD toRead = static_cast<DWORD>((std::min<uint64_t>)(left, kChunk));
        DWORD rd = 0;
        if (!ReadFile(hr, buf.data(), toRead, &rd, nullptr) || rd == 0) { ok = false; break; }
        DWORD wr = 0;
        if (!WriteFile(hw, buf.data(), rd, &wr, nullptr) || wr != rd) { ok = false; break; }
        left -= rd;
    }
    if (ok) {
        FlushFileBuffers(hw);
        FILETIME ft{};
        GetSystemTimeAsFileTime(&ft);
        SetFileTime(hw, nullptr, nullptr, &ft);
    }
    CloseHandle(hw);
    CloseHandle(hr);
    if (!ok) {
        logf(L"[profile] ERROR writing slice %s -> %s @ %llu", srcPath.c_str(), dstPath.c_str(), static_cast<unsigned long long>(dstOffset));
    }
    return ok;
}

bool isDubbingArchiveRel(const std::wstring& normRel) {
    return normRel.find(L"story000") != std::wstring::npos;
}

void resolveAndApplyVehicleProfile() {
    std::wstring rootDir = g_dllDir;
    std::wstring low = lowerNorm(g_dllDir);
    if (endsWith(low, L"\\mods")) rootDir = parentDir(g_dllDir);
    std::wstring stateIni = rootDir + L"\\kozmos\\state\\mod-toggles.ini";
    bool policeDll = fileExistsW(g_dllDir + L"\\Florinida FR.dll");
    UINT policeVal = GetPrivateProfileIntW(L"Mods", L"police", 0, stateIni.c_str());
    UINT vehiclesVal = GetPrivateProfileIntW(L"Mods", L"vehicles", 0, stateIni.c_str());
    UINT dubVal = GetPrivateProfileIntW(L"Mods", L"dublaj", 1, stateIni.c_str());
    g_dublajActive = (dubVal != 0);
    bool policeActive = policeDll && (policeVal != 0);
    bool vehiclesActive = (vehiclesVal == 1);

    if (vehiclesActive) g_profile = L"full";
    else if (policeActive) g_profile = L"police_only";
    else g_profile = L"stock";

    logf(L"[profile] policeDll=%d policeIni=%u vehiclesIni=%u dublajIni=%u -> target=%s",
         policeDll ? 1 : 0, policeVal, vehiclesVal, dubVal, g_profile.c_str());

    if (g_profile == L"stock") {
        logf(L"[profile] stock active (dubbing kept, 8 vehicles vanilla)");
        return;
    }

    std::wstring profilesDir = parentDir(g_rpfDir) + L"\\rpf_profiles";
    std::wstring activePath = profilesDir + L"\\active_profile.txt";
    std::wstring current = lowerNorm(readSmallText(activePath));
    if (current == g_profile) {
        logf(L"[profile] already %s (0 bytes written)", g_profile.c_str());
        return;
    }

    struct SliceJob { const wchar_t* srcRel; const wchar_t* dstRel; uint64_t dstOff; };
    static const SliceJob kFullJobs[] = {
        { L"\\full\\tablo_full.bin",        L"\\levels.rpf", 0ULL },
        { L"\\full\\compact_full.bin",      L"\\levels.rpf", 72294805504ULL },
        { L"\\full\\coupe_full.bin",        L"\\levels.rpf", 72353730560ULL },
        { L"\\full\\plaka_full.bin",        L"\\levels.rpf", 75268710400ULL },
        { L"\\full\\sedan_full.rpf",        L"\\levels.rpf", 76154945536ULL },
        { L"\\full\\packs_arac_full.bin",   L"\\packs.rpf",  145514496ULL },
        { L"\\full\\data_full.rpf",         L"\\data.rpf",   0ULL },
    };
    static const SliceJob kPolJobs[] = {
        { L"\\police_only\\tablo_police_only.bin",      L"\\levels.rpf", 0ULL },
        { L"\\police_only\\compact_stock.bin",          L"\\levels.rpf", 72294805504ULL },
        { L"\\police_only\\coupe_stock.bin",            L"\\levels.rpf", 72353730560ULL },
        { L"\\full\\plaka_full.bin",                    L"\\levels.rpf", 75268710400ULL },
        { L"\\police_only\\sedan_police_only.rpf",      L"\\levels.rpf", 76154945536ULL },
        { L"\\police_only\\packs_arac_police_only.bin", L"\\packs.rpf",  145514496ULL },
        { L"\\police_only\\data_police_only.rpf",       L"\\data.rpf",   0ULL },
    };

    const SliceJob* jobs = (g_profile == L"full") ? kFullJobs : kPolJobs;
    size_t count = (g_profile == L"full") ? (sizeof(kFullJobs) / sizeof(kFullJobs[0])) : (sizeof(kPolJobs) / sizeof(kPolJobs[0]));

    for (size_t i = 0; i < count; ++i) {
        if (!fileExistsW(profilesDir + jobs[i].srcRel)) {
            logf(L"[profile] slice missing %s; skipping switch (keeping current=%s)",
                 (profilesDir + jobs[i].srcRel).c_str(), current.c_str());
            return;
        }
    }

    ULONGLONG t0 = GetTickCount64();
    bool allOk = true;
    for (size_t i = 0; i < count; ++i) {
        std::wstring sp = profilesDir + jobs[i].srcRel;
        std::wstring dp = g_rpfDir + jobs[i].dstRel;
        if (!applySliceToFile(sp, dp, jobs[i].dstOff)) {
            allOk = false;
            break;
        }
    }
    if (allOk) {
        writeSmallTextAtomic(activePath, (g_profile == L"full") ? "full\n" : "police_only\n");
        logf(L"[profile] switched %s -> %s in %llu ms (timestamps updated)",
             current.empty() ? L"(none)" : current.c_str(), g_profile.c_str(), GetTickCount64() - t0);
    } else {
        logf(L"[profile] switch FAILED -> %s (active_profile.txt unchanged)", g_profile.c_str());
    }
}

void findMods(const std::wstring& dir, const std::wstring& rel) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + kSep + L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            findMods(dir + kSep + n, rel + kSep + n);
        } else {
            std::wstring normRel = lowerNorm(rel + kSep + n);
            if (g_profile == L"stock" && isVehicleArchiveRel(normRel)) {
                logf(L"[profile] stock: skip redirect %s", normRel.c_str());
                continue;
            }
            if (!g_dublajActive && isDubbingArchiveRel(normRel)) {
                logf(L"[dublaj] off: skip redirect %s", normRel.c_str());
                continue;
            }
            g_mods.emplace_back(normRel, dir + kSep + n);
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

std::wstring belowGame(const wchar_t* path) {
    std::wstring p = lowerNorm(path);
    if (!g_rpfDirLower.empty() &&
        (p == g_rpfDirLower || p.rfind(g_rpfDirLower + kSep, 0) == 0)) {
        return L"";  // never redirect reads already targeting rebuilt folder
    }
    if (!g_gameDirLower.empty() && p.rfind(g_gameDirLower + kSep, 0) == 0) {
        return collapseRel(p.substr(g_gameDirLower.size() + 1));
    }
    size_t at = p.find(L':');
    at = (at == std::wstring::npos) ? 0 : at + 1;
    return collapseRel(p.substr(at));
}

const wchar_t* modFor(const wchar_t* path, DWORD access) {
    if (!path || !*path) return nullptr;
    std::wstring p = belowGame(path);
    if (p.empty()) return nullptr;
    if ((endsWith(p, L".rpf") || endsWith(p, L".ttpf")) && g_seen.fetch_add(1) < 400) {
        logf(L"open %s -> rel %s (access=0x%08lX)", path, p.c_str(), access);
    }
    if (access & (GENERIC_WRITE | GENERIC_ALL)) return nullptr;
    for (const auto& m : g_mods) {
        if (p == m.first) {
            logf(L"  -> %s", m.second.c_str());
            return m.second.c_str();
        }
    }
    return nullptr;
}

using CreateW = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
using Create2 = HANDLE(WINAPI*)(LPCWSTR, DWORD, DWORD, DWORD, void*);
CreateW g_createW = nullptr;
Create2 g_create2 = nullptr;

bool fallBack(HANDLE h, const wchar_t* mod, const wchar_t* path) {
    if (!mod || h != INVALID_HANDLE_VALUE) return false;
    logf(L"  %s did not open (error %lu): fallback to %s", mod, GetLastError(), path);
    return true;
}

HANDLE WINAPI hkCreateW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tmpl) {
    if (tl_inHook) return g_createW(path, access, share, sa, disp, flags, tmpl);
    tl_inHook = true;
    const wchar_t* mod = modFor(path, access);
    DWORD modShare = mod ? (share | FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE) : share;
    HANDLE h = g_createW(mod ? mod : path, access, modShare, sa, disp, flags, tmpl);
    if (fallBack(h, mod, path)) h = g_createW(path, access, share, sa, disp, flags, tmpl);
    tl_inHook = false;
    return h;
}

HANDLE WINAPI hkCreate2(LPCWSTR path, DWORD access, DWORD share, DWORD disp, void* params) {
    if (tl_inHook) return g_create2(path, access, share, disp, params);
    tl_inHook = true;
    const wchar_t* mod = modFor(path, access);
    DWORD modShare = mod ? (share | FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE) : share;
    HANDLE h = g_create2(mod ? mod : path, access, modShare, disp, params);
    if (fallBack(h, mod, path)) h = g_create2(path, access, share, disp, params);
    tl_inHook = false;
    return h;
}

DWORD findCode(const uint8_t* hdr, const uint8_t* pat, size_t n) {
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(hdr);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(hdr + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    auto sec = IMAGE_FIRST_SECTION(nt);
    DWORD found = 0, hits = 0;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (!(sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        DWORD len = (std::min)(sec[i].Misc.VirtualSize, sec[i].SizeOfRawData);
        const uint8_t* p = hdr + sec[i].VirtualAddress;
        for (DWORD j = 0; j + n <= len; j++) {
            if (p[j] == pat[0] && memcmp(p + j, pat, n) == 0) {
                found = sec[i].VirtualAddress + j;
                hits++;
            }
        }
    }
    return hits == 1 ? found : 0;
}

std::wstring processCommandLine() {
    auto peb = reinterpret_cast<PEB*>(NtCurrentTeb()->ProcessEnvironmentBlock);
    if (!peb || !peb->ProcessParameters) return GetCommandLineW();
    const UNICODE_STRING& s = peb->ProcessParameters->CommandLine;
    return std::wstring(s.Buffer, s.Length / sizeof(wchar_t));
}

std::vector<std::wstring> splitArgs(const std::wstring& line) {
    std::vector<std::wstring> out;
    std::wstring cur;
    bool quoted = false, any = false;
    for (wchar_t c : line) {
        if (c == L'"') { quoted = !quoted; any = true; }
        else if ((c == L' ' || c == L'\t') && !quoted) {
            if (any || !cur.empty()) out.push_back(cur);
            cur.clear();
            any = false;
        } else cur += c;
    }
    if (any || !cur.empty()) out.push_back(cur);
    return out;
}

void readLayout(const uint8_t* mapped) {
    std::wstring line = processCommandLine();
    logf(L"command line: %s", line.c_str());
    std::vector<std::wstring> args = splitArgs(line);
    const uint8_t* hdr = nullptr;
    HMODULE orig = nullptr;
    for (size_t i = 1; i < args.size() && !orig; i++) {
        const std::wstring& a = args[i];
        if (a.size() > 4 && _wcsicmp(a.c_str() + a.size() - 4, L".exe") == 0 &&
            GetFileAttributesW(a.c_str()) != INVALID_FILE_ATTRIBUTES) {
            orig = LoadLibraryExW(a.c_str(), nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
            logf(L"original executable %s: %s", a.c_str(), orig ? L"mapped" : L"NOT mapped");
            if (orig) hdr = reinterpret_cast<const uint8_t*>(reinterpret_cast<uintptr_t>(orig) & ~uintptr_t(3));
        }
    }
    if (!hdr && !g_gameDirLower.empty()) {
        std::wstring fallbackExe = g_gameDirLower + L"\\game_scarlett_master.exe";
        if (GetFileAttributesW(fallbackExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
            orig = LoadLibraryExW(fallbackExe.c_str(), nullptr, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
            logf(L"fallback executable %s: %s", fallbackExe.c_str(), orig ? L"mapped" : L"NOT mapped");
            if (orig) hdr = reinterpret_cast<const uint8_t*>(reinterpret_cast<uintptr_t>(orig) & ~uintptr_t(3));
        }
    }
    if (!hdr) hdr = mapped;
    g_sigRva = findCode(hdr, kSigCheck, sizeof(kSigCheck));
    logf(L"archive signature switch RVA 0x%X", g_sigRva);
    if (orig) FreeLibrary(orig);
}

void patchSignatureCheck(uint8_t* base) {
    if (!g_sigRva) {
        logf(L"archive signature switch not found: rebuilt archives will be refused");
        return;
    }
    uint8_t* at = base + g_sigRva;
    if (memcmp(at, kSigCheck, sizeof(kSigCheck)) != 0) {
        logf(L"archive signature switch: unexpected bytes at %p, not patched", at);
        return;
    }
    DWORD old = 0;
    if (!VirtualProtect(at + 5, 3, PAGE_EXECUTE_READWRITE, &old)) {
        logf(L"archive signature switch: VirtualProtect failed (%lu)", GetLastError());
        return;
    }
    static const uint8_t xorDl[3] = {0x30, 0xD2, 0x90};  // xor dl,dl; nop
    memcpy(at + 5, xorDl, 3);
    VirtualProtect(at + 5, 3, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at + 5, 3);
    logf(L"archive signature check off at %p", at);
}

template <typename F>
void hookTarget(void* target, void* detour, F* orig, const wchar_t* what) {
    if (!target) {
        logf(L"%s: target null", what);
        return;
    }
    MH_STATUS st = MH_CreateHook(target, detour, reinterpret_cast<void**>(orig));
    if (st == MH_OK) st = MH_EnableHook(target);
    logf(L"%s at %p: %S", what, target, MH_StatusToString(st));
}

void installFileHooks() {
    if (MH_Initialize() != MH_OK) {
        logf(L"MinHook did not start");
        return;
    }
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
    void* kbW = kb ? reinterpret_cast<void*>(GetProcAddress(kb, "CreateFileW")) : nullptr;
    void* kb2 = kb ? reinterpret_cast<void*>(GetProcAddress(kb, "CreateFile2")) : nullptr;
    void* k32W = k32 ? reinterpret_cast<void*>(GetProcAddress(k32, "CreateFileW")) : nullptr;
    logf(L"CreateFile addresses: kb!CreateFileW=%p k32!CreateFileW=%p kb!CreateFile2=%p", kbW, k32W, kb2);
    hookTarget(kbW, reinterpret_cast<void*>(&hkCreateW), &g_createW, L"kernelbase!CreateFileW");
    hookTarget(kb2, reinterpret_cast<void*>(&hkCreate2), &g_create2, L"kernelbase!CreateFile2");
}

struct UNICODE_STR { USHORT Length, MaximumLength; PWSTR Buffer; };
struct NotifyData { ULONG Flags; const UNICODE_STR* FullDllName; const UNICODE_STR* BaseDllName; PVOID DllBase; ULONG SizeOfImage; };
using Callback = VOID(CALLBACK*)(ULONG reason, const NotifyData* data, PVOID ctx);
using Register = LONG(NTAPI*)(ULONG flags, Callback cb, PVOID ctx, PVOID* cookie);

VOID CALLBACK onDll(ULONG reason, const NotifyData* d, PVOID) {
    if (reason != 1 || g_sigDone || !d || !d->BaseDllName || !d->BaseDllName->Buffer) return;
    size_t len = d->BaseDllName->Length / sizeof(wchar_t);
    bool isLarp = (len >= 11 && _wcsnicmp(d->BaseDllName->Buffer, L"larp-image-", 11) == 0);
    bool isVictory = (len >= 14 && _wcsnicmp(d->BaseDllName->Buffer, L"victory-image-", 14) == 0);
    if ((!isLarp && !isVictory) || d->SizeOfImage < (64u << 20)) return;
    if (g_sigDone.exchange(true)) return;
    uint8_t* base = static_cast<uint8_t*>(d->DllBase);
    logf(L"title image %.*s at %p (size=0x%lX)", static_cast<int>(len), d->BaseDllName->Buffer, base, d->SizeOfImage);
    readLayout(base);
    patchSignatureCheck(base);
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, void*) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(inst);
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(inst, path, MAX_PATH);
    g_dllDir = path;
    size_t slash = g_dllDir.find_last_of(L"/\\");
    if (slash != std::wstring::npos) g_dllDir.resize(slash);

    g_log = _wfsopen((g_dllDir + L"\\KozmosRpfMods.log").c_str(), L"w, ccs=UTF-8", _SH_DENYNO);
    loadConfig();
    resolveAndApplyVehicleProfile();
    findMods(g_rpfDir, L"");
    logf(L"KozmosRpfMods: game_dir=%s | rpf_dir=%s | profile=%s | %zu rebuilt files", g_gameDirLower.c_str(), g_rpfDir.c_str(), g_profile.c_str(), g_mods.size());
    for (const auto& m : g_mods) logf(L"  %s -> %s", m.first.c_str(), m.second.c_str());

    installFileHooks();

    auto reg = reinterpret_cast<Register>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrRegisterDllNotification"));
    PVOID cookie = nullptr;
    LONG s = reg ? reg(0, onDll, nullptr, &cookie) : -1;
    logf(L"loader notification: %s", s == 0 ? L"registered" : L"FAILED");
    return TRUE;
}
