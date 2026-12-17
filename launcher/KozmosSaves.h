// KozmosSaves.h - GTA VI hikaye kayitlari: bulma, ice aktarma ve yedekleme (Kozmos launcher + KozmosSetup ortak)
//
// Kayit yapisi: <veri>\7952987A\saves\<kullanici>\<baslik>\SARC00NN~<id>\v<N>\{0,1,blobs,manifest}
// Icinde en az bir SARC yuvasi olan klasor "hikaye kaydi" sayilir.
// Aranan yerler: LarpCity (%LOCALAPPDATA%\larp ya da tasinabilir Larp\), Darner, VIctory/FoxHound, Americas Launcher,
// CNF Larp, VODKA (tasinabilir klasor), baska klasordeki Kozmos kurulumlari, kendi klasorundeki saves.old /
// saves-backup* ve silinen profiller. Kaynak dosyalara ASLA yazilmaz; ice aktarma kopyalar ve kopyayi dogrular.
// Gerekli: <windows.h>, KozmosLang.h (T) bu dosyadan once eklenmis olmali.
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <set>
#include <string>
#include <vector>

namespace kzs {

enum Kind { K_EXTERNAL = 0, K_KOZMOS = 1, K_OLD = 2, K_PICKED = 3, K_TRASH = 4 };

struct Found {
    std::wstring dir;     // ice aktarilacak kok (altinda <kullanici>\<baslik>\SARC...)
    std::wstring source;  // "LarpCity", "Darner", ... (bos: Kozmos'un kendi klasoru)
    std::wstring hint;    // saves.old, profil adi, ...
    int kind = K_EXTERNAL;
    ULONGLONG lastWrite = 0;  // en yeni kayit dosyasi (FILETIME)
    int slots = 0;            // SARC yuvasi sayisi
    uint64_t fp = 0;          // icerik parmak izi: ayni kayit iki kez eklenmez
    bool known = false;       // zaten profillerde var
};

inline std::wstring Lower(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size());
    return s;
}
inline bool IsDirW(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
inline bool ExistsW(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline std::wstring ParentW(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"" : p.substr(0, i);
}
inline std::wstring LeafW(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? p : p.substr(i + 1);
}
inline void MkDirsW(const std::wstring& p) {
    if (p.size() < 3 || IsDirW(p)) return;
    MkDirsW(ParentW(p));
    CreateDirectoryW(p.c_str(), nullptr);
}

inline std::vector<std::wstring> SubDirs(const std::wstring& p) {
    std::vector<std::wstring> r;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((p + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchLimitToDirectories, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;  // baglantilari/junction'lari izleme
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        r.push_back(fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return r;
}

struct FileEnt { std::wstring name; ULONGLONG mtime; ULONGLONG size; };
inline std::vector<FileEnt> Files(const std::wstring& p) {
    std::vector<FileEnt> r;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((p + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0);
    if (h == INVALID_HANDLE_VALUE) return r;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        r.push_back({fd.cFileName, ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime,
                     ((ULONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow});
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return r;
}

inline void Fnv(uint64_t& h, const void* d, size_t n) {
    const uint8_t* p = (const uint8_t*)d;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ull; }
}
inline bool HashFile(uint64_t& h, const std::wstring& f) {
    HANDLE x = CreateFileW(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (x == INVALID_HANDLE_VALUE) return false;
    std::vector<char> b(1 << 16);
    DWORD n = 0;
    while (ReadFile(x, b.data(), (DWORD)b.size(), &n, nullptr) && n) Fnv(h, b.data(), n);
    CloseHandle(x);
    return true;
}

inline void CollectSlots(const std::wstring& dir, int depth, std::vector<std::wstring>& out) {
    if (depth > 4 || out.size() > 96) return;
    for (auto& d : SubDirs(dir)) {
        std::wstring l = Lower(d);
        if (l.compare(0, 4, L"sarc") == 0) out.push_back(dir + L"\\" + d);
        else if (depth < 4) CollectSlots(dir + L"\\" + d, depth + 1, out);
    }
}

// Klasordeki hikaye: yuva sayisi, en yeni kayit zamani, parmak izi ve ice aktarma koku.
// Parmak izi yalnizca hikaye yuvalarinin (SARC) en guncel surumunden hesaplanir; ayarlar/oyuncu dosyalari katilmaz.
inline bool StoryInfo(const std::wstring& dir, int& slots, ULONGLONG& last, uint64_t& fp, std::wstring* root = nullptr) {
    slots = 0;
    last = 0;
    fp = 1469598103934665603ull;
    if (!IsDirW(dir)) return false;
    std::vector<std::wstring> ss;
    CollectSlots(dir, 0, ss);
    std::vector<std::pair<std::wstring, std::wstring>> named;
    for (auto& s : ss) named.push_back({Lower(LeafW(s)), s});
    std::sort(named.begin(), named.end());
    for (auto& ns : named) {
        const std::wstring& s = ns.second;
        std::wstring vd = s;
        long best = -1;
        for (auto& v : SubDirs(s)) {
            if (v.size() > 1 && (v[0] == L'v' || v[0] == L'V') && iswdigit(v[1])) {
                long n = wcstol(v.c_str() + 1, nullptr, 10);
                if (n > best) { best = n; vd = s + L"\\" + v; }
            }
        }
        auto fs = Files(vd);
        if (fs.empty()) continue;
        std::sort(fs.begin(), fs.end(), [](const FileEnt& a, const FileEnt& b) { return a.name < b.name; });
        Fnv(fp, ns.first.data(), ns.first.size() * sizeof(wchar_t));
        for (auto& f : fs) {
            std::wstring ln = Lower(f.name);
            Fnv(fp, ln.data(), ln.size() * sizeof(wchar_t));
            if (f.size <= (64ull << 20)) HashFile(fp, vd + L"\\" + f.name);
            else Fnv(fp, &f.size, sizeof(f.size));
            if (f.mtime > last) last = f.mtime;
        }
        if (slots == 0 && root) {
            // SARC -> <baslik> -> <kullanici> -> kok (saves klasorunun karsiligi)
            std::wstring r = ParentW(ParentW(ParentW(s)));
            *root = (r.size() >= dir.size() && Lower(r).compare(0, dir.size(), Lower(dir)) == 0) ? r : dir;
        }
        slots++;
    }
    return slots > 0;
}
inline bool HasStory(const std::wstring& dir) {
    int s; ULONGLONG t; uint64_t f;
    return StoryInfo(dir, s, t, f);
}

// ---------------------------------------------------------------- tarama
inline std::wstring SourceOf(const std::wstring& dataDir) {
    std::wstring l = Lower(dataDir);
    auto has = [&](const wchar_t* k) { return l.find(k) != std::wstring::npos; };
    if (has(L"\\darner\\")) return L"Darner";
    if (has(L"\\victory\\") || has(L"foxhound")) return L"VIctory";
    if (has(L"americas")) return L"Americas Launcher";
    if (has(L"kozmos")) return L"Kozmos";
    if (has(L"cnf-larp") || has(L"cnf_larp")) return L"CNF Larp";
    if (has(L"\\larp\\") || has(L"larpcity")) return L"LarpCity";
    // ...\<ad>\data\7952987A ya da ...\<ad>\7952987A
    std::wstring p = ParentW(dataDir);
    if (Lower(LeafW(p)) == L"data") p = ParentW(p);
    std::wstring n = LeafW(p);
    return n.empty() ? L"GTA VI" : n;
}

struct ScanCtx {
    std::wstring ownData;
    std::set<std::wstring> dataSeen, probed;
    std::vector<Found> out;
    int probes = 0;
};

inline void AddCandidate(ScanCtx& c, const std::wstring& dir, const std::wstring& src, const std::wstring& hint, int kind) {
    Found f;
    std::wstring root;
    if (!StoryInfo(dir, f.slots, f.lastWrite, f.fp, &root)) return;
    f.dir = root.empty() ? dir : root;
    f.source = src;
    f.hint = hint;
    f.kind = kind;
    c.out.push_back(f);
}

inline void AddDataDir(ScanCtx& c, const std::wstring& d) {
    std::wstring l = Lower(d);
    if (!c.dataSeen.insert(l).second || c.dataSeen.size() > 200) return;
    bool own = !c.ownData.empty() && l == Lower(c.ownData);
    std::wstring src = own ? L"" : SourceOf(d);
    for (auto& x : SubDirs(d)) {
        std::wstring xl = Lower(x), full = d + L"\\" + x;
        if (xl.compare(0, 5, L"saves") == 0) {
            if (own && xl == L"saves") continue;  // canli kayit: aktif profilin kendisi
            AddCandidate(c, full, src, x, (!own && xl == L"saves") ? K_EXTERNAL : K_OLD);
        } else if (xl == L"kozmos-saves" && !own) {
            for (auto& p : SubDirs(full))
                if (!p.empty() && p[0] != L'_') AddCandidate(c, full + L"\\" + p, L"Kozmos", p, K_KOZMOS);
        } else if (xl == L"kozmos-backup" && own) {
            std::wstring td = full + L"\\_silinen";
            for (auto& p : SubDirs(td)) {
                size_t t = p.find(L'~');
                AddCandidate(c, td + L"\\" + p, L"", t == std::wstring::npos ? p : p.substr(t + 1), K_TRASH);
            }
        }
    }
}

inline bool SkipDir(const std::wstring& l) {
    static const wchar_t* skip[] = {L"windows", L"program files", L"program files (x86)", L"programdata", L"$recycle.bin",
                                    L"system volume information", L"recovery", L"perflogs", L"users", L"temp", L"tmp",
                                    L"packages", L"microsoft", L"google", L"mozilla", L"node_modules", L"d3dscache",
                                    L"nvidia", L"nvidia corporation", L"amd", L"crashdumps", L"cache", L"cache-vodka",
                                    L"shader-cache", L"shader-replace", L"shaders", L"logs", L"7952987a", L"windowsapps",
                                    L"xboxgames", L"onedrive", L"steamapps", L"$windows.~ws", L"$windows.~bt", L"msocache"};
    if (l.empty() || l[0] == L'.' || l[0] == L'$') return true;
    if (l.find(L"kozmosdublaj") != std::wstring::npos) return true;  // 20 GB dublaj arsivi: hic girilmez
    for (auto s : skip) if (l == s) return true;
    return false;
}

inline void Probe(ScanCtx& c, const std::wstring& dir, int depth) {
    if (dir.size() < 2 || c.probes > 30000) return;
    if (!c.probed.insert(Lower(dir)).second) return;
    c.probes++;
    std::wstring d1 = dir + L"\\data\\7952987A", d2 = dir + L"\\7952987A";
    if (IsDirW(d1)) AddDataDir(c, d1);
    if (IsDirW(d2)) AddDataDir(c, d2);
    if (depth <= 0) return;
    for (auto& s : SubDirs(dir)) {
        if (SkipDir(Lower(s))) continue;
        Probe(c, dir + L"\\" + s, depth - 1);
    }
}

inline std::wstring KnownDir(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) { r = p; CoTaskMemFree(p); }
    return r;
}

// Ayni kaydi bir kez listeler, profillerde olanlari isaretler, bilinmeyen ve en yeni once gelir.
inline void MarkKnown(std::vector<Found>& v, const std::wstring& kozSavesDir, const std::wstring& liveDir) {
    std::vector<uint64_t> have;
    for (auto& p : SubDirs(kozSavesDir)) {
        int s; ULONGLONG t; uint64_t f;
        if (StoryInfo(kozSavesDir + L"\\" + p, s, t, f)) have.push_back(f);
    }
    {
        int s; ULONGLONG t; uint64_t f;
        if (StoryInfo(liveDir, s, t, f)) have.push_back(f);
    }
    std::stable_sort(v.begin(), v.end(), [](const Found& a, const Found& b) { return a.kind < b.kind; });
    std::vector<Found> r;
    for (auto& f : v) {
        bool dup = false;
        for (auto& x : r) if (x.fp == f.fp) { dup = true; break; }
        if (dup) continue;
        f.known = std::find(have.begin(), have.end(), f.fp) != have.end();
        r.push_back(f);
    }
    std::stable_sort(r.begin(), r.end(), [](const Found& a, const Found& b) {
        if (a.known != b.known) return !a.known;
        return a.lastWrite > b.lastWrite;
    });
    if (r.size() > 60) r.resize(60);
    v.swap(r);
}

// Bilgisayardaki hikaye kayitlarini arar (yalnizca okur). ownBase: bu Kozmos kurulumu, gameDir: oyun klasoru.
inline std::vector<Found> Scan(const std::wstring& ownBase, const std::wstring& gameDir) {
    ScanCtx c;
    if (!ownBase.empty()) {
        c.ownData = ownBase + L"\\data\\7952987A";
        if (IsDirW(c.ownData)) AddDataDir(c, c.ownData);
        c.probed.insert(Lower(ownBase));
        Probe(c, ownBase, 1);  // ayni klasordeki test kurulumlari (or. _kurulum_testi)
    }
    Probe(c, KnownDir(FOLDERID_LocalAppData), 2);
    Probe(c, KnownDir(FOLDERID_RoamingAppData), 2);
    Probe(c, KnownDir(FOLDERID_Desktop), 3);
    Probe(c, KnownDir(FOLDERID_Downloads), 3);
    Probe(c, KnownDir(FOLDERID_Documents), 3);
    Probe(c, KnownDir(FOLDERID_Profile), 1);
    if (!gameDir.empty()) Probe(c, ParentW(gameDir), 2);
    DWORD m = GetLogicalDrives();
    for (int i = 2; i < 26; i++) {
        if (!(m & (1u << i))) continue;
        wchar_t r[4] = {(wchar_t)(L'A' + i), L':', L'\\', 0};
        if (GetDriveTypeW(r) == DRIVE_FIXED) Probe(c, std::wstring(r, 2), 2);
    }
    return c.out;
}

// Kullanicinin sectigi klasor: kendisi bir kayit klasoru olabilir ya da icinde Larp/VODKA klasoru olabilir.
inline std::vector<Found> ScanFolder(const std::wstring& dir, const std::wstring& ownBase) {
    ScanCtx c;
    if (!ownBase.empty()) c.ownData = ownBase + L"\\data\\7952987A";
    if (Lower(LeafW(dir)) == L"7952987a") AddDataDir(c, dir);
    Probe(c, dir, 3);
    // hicbir duzen tutmadiysa secilen klasorun kendisi bir kayit klasoru olabilir (saves, yedek...)
    if (c.out.empty()) AddCandidate(c, dir, SourceOf(dir), LeafW(dir), K_PICKED);
    return c.out;
}

// ---------------------------------------------------------------- kopyalama / yedek
inline bool CopyTree(const std::wstring& s, const std::wstring& d) {
    MkDirsW(d);
    if (!IsDirW(d)) return false;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((s + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        std::wstring a = s + L"\\" + fd.cFileName, b = d + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!CopyTree(a, b)) ok = false; }
        else if (!CopyFileW(a.c_str(), b.c_str(), FALSE)) ok = false;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ok;
}
inline bool DeleteTree(const std::wstring& d) {
    if (!ExistsW(d)) return true;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
    bool ok = true;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring a = d + L"\\" + fd.cFileName;
            SetFileAttributesW(a.c_str(), FILE_ATTRIBUTE_NORMAL);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                if (!DeleteTree(a)) ok = false;
            } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!RemoveDirectoryW(a.c_str())) ok = false;
            } else if (!DeleteFileW(a.c_str())) ok = false;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    SetFileAttributesW(d.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!RemoveDirectoryW(d.c_str())) ok = false;
    return ok;
}

inline std::wstring SafeName(std::wstring n) {
    for (auto& ch : n)
        if (ch < 32 || wcschr(L"\\/:*?\"<>|~", ch)) ch = L' ';
    while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back();
    while (!n.empty() && n.front() == L' ') n.erase(0, 1);
    if (n.size() > 28) n.resize(28);
    while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back();
    if (n.empty() || n[0] == L'_') n = L"Hikaye" + n;
    return n;
}
inline std::wstring UniqueName(const std::wstring& kozSavesDir, const std::wstring& want) {
    std::wstring base = SafeName(want), n = base;
    for (int i = 2; ExistsW(kozSavesDir + L"\\" + n) && i < 1000; ++i)
        n = base.substr(0, std::min<size_t>(base.size(), 24)) + L" " + std::to_wstring(i);
    return n;
}

// Gorunen ad ve onerilen profil adi (T: cagiran dilde)
inline std::wstring Fmt1(const wchar_t* f, const std::wstring& a) {
    wchar_t b[256];
    swprintf(b, 256, f, a.c_str());
    return b;
}
inline std::wstring DayMonth(ULONGLONG ft) {
    if (!ft) return L"";
    FILETIME u{(DWORD)(ft & 0xFFFFFFFF), (DWORD)(ft >> 32)}, l{};
    SYSTEMTIME st{};
    FileTimeToLocalFileTime(&u, &l);
    FileTimeToSystemTime(&l, &st);
    wchar_t b[16];
    swprintf(b, 16, L"%02u.%02u", st.wDay, st.wMonth);
    return b;
}
inline std::wstring Title(const Found& f) {
    switch (f.kind) {
    case K_EXTERNAL: return Fmt1(T(L"%ls hik\x00E2yesi"), f.source);
    case K_KOZMOS: return L"Kozmos \x2022 " + f.hint;
    case K_OLD: return (f.source.empty() ? std::wstring(T(L"Eski kay\x0131t")) : Fmt1(T(L"%ls hik\x00E2yesi"), f.source)) + L" \x2022 " + f.hint;
    case K_TRASH: return std::wstring(T(L"Silinen profil")) + L" \x2022 " + f.hint;
    default: return f.source.empty() ? std::wstring(T(L"Eski kay\x0131t")) : f.source;
    }
}
inline std::wstring ProfileNameFor(const Found& f) {
    std::wstring d = DayMonth(f.lastWrite);
    switch (f.kind) {
    case K_KOZMOS:
    case K_TRASH: return f.hint;
    case K_EXTERNAL: return Fmt1(T(L"%ls hik\x00E2yesi"), f.source) + (d.empty() ? L"" : L" " + d);
    default: return (f.source.empty() || f.kind == K_PICKED ? std::wstring(T(L"Eski kay\x0131t")) : f.source) + (d.empty() ? L"" : L" " + d);
    }
}

// Bulunan kaydi yeni profil olarak kopyalar: once gecici klasore, parmak izi tutarsa yerine tasir.
inline bool Import(const Found& f, const std::wstring& dataDir, const std::wstring& kozSavesDir, const std::wstring& name) {
    std::wstring tmpRoot = dataDir + L"\\kozmos-tmp", tmp = tmpRoot + L"\\" + name, dst = kozSavesDir + L"\\" + name;
    if (ExistsW(dst)) return false;
    DeleteTree(tmp);
    MkDirsW(kozSavesDir);
    if (!CopyTree(f.dir, tmp)) { DeleteTree(tmp); return false; }
    int s; ULONGLONG t; uint64_t fp;
    if (!StoryInfo(tmp, s, t, fp) || fp != f.fp) { DeleteTree(tmp); return false; }
    if (!MoveFileExW(tmp.c_str(), dst.c_str(), 0)) {
        bool ok = CopyTree(tmp, dst) && HasStory(dst);
        DeleteTree(tmp);
        if (!ok) { DeleteTree(dst); return false; }
    }
    RemoveDirectoryW(tmpRoot.c_str());
    return true;
}

inline std::wstring Stamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t b[32];
    swprintf(b, 32, L"%04u%02u%02u-%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}
// Alt klasorleri ada gore (zaman damgasi ile basliyor) siralar, en yeni 'keep' tanesi kalir.
inline void Prune(const std::wstring& dir, size_t keep) {
    auto d = SubDirs(dir);
    std::sort(d.begin(), d.end(), [](const std::wstring& a, const std::wstring& b) { return a > b; });
    for (size_t i = keep; i < d.size(); ++i) DeleteTree(dir + L"\\" + d[i]);
}
inline std::string ReadSmall(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    char b[4096];
    DWORD n = 0;
    ReadFile(h, b, sizeof(b) - 1, &n, nullptr);
    CloseHandle(h);
    return std::string(b, n);
}
inline void WriteSmall(const std::wstring& p, const std::string& s) {
    MkDirsW(ParentW(p));
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD w = 0;
    WriteFile(h, s.data(), (DWORD)s.size(), &w, nullptr);
    CloseHandle(h);
}
inline std::string Hex(uint64_t v) {
    char b[24];
    snprintf(b, sizeof(b), "%016llx", (unsigned long long)v);
    return b;
}

// Donen yedek: profil degistiyse kozmos-backup\<profil>\<zaman> altina kopyalar, en yeni 'keep' yedek kalir.
inline bool Backup(const std::wstring& storyDir, const std::wstring& backupRoot, const std::wstring& profile, size_t keep = 5) {
    int s; ULONGLONG t; uint64_t fp;
    if (!StoryInfo(storyDir, s, t, fp)) return false;
    std::wstring bd = backupRoot + L"\\" + SafeName(profile), last = bd + L"\\_son.txt";
    if (ReadSmall(last) == Hex(fp)) return true;  // degisiklik yok
    std::wstring dst = bd + L"\\" + Stamp();
    if (ExistsW(dst)) return true;
    if (!CopyTree(storyDir, dst)) { DeleteTree(dst); return false; }
    WriteSmall(last, Hex(fp));
    Prune(bd, keep);
    return true;
}
// Silinen profil cop kutusuna: kozmos-backup\_silinen\<zaman>~<ad> (KAYIT BUL ile geri getirilebilir)
inline bool Trash(const std::wstring& profileDir, const std::wstring& backupRoot, const std::wstring& name, size_t keep = 10) {
    std::wstring td = backupRoot + L"\\_silinen";
    MkDirsW(td);
    std::wstring dst = td + L"\\" + Stamp() + L"~" + SafeName(name);
    if (!HasStory(profileDir)) return DeleteTree(profileDir);  // bos profil: saklanacak bir sey yok
    if (!MoveFileExW(profileDir.c_str(), dst.c_str(), 0)) {
        if (!CopyTree(profileDir, dst) || !HasStory(dst)) { DeleteTree(dst); return false; }
        DeleteTree(profileDir);
    }
    Prune(td, keep);
    return true;
}

#ifndef KZS_NO_UI
// Klasor secme penceresi
inline std::wstring PickFolder(HWND owner, const wchar_t* title) {
    std::wstring out;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dlg->SetTitle(title);
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(dlg->GetResult(&it))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { out = p; CoTaskMemFree(p); }
            it->Release();
        }
    }
    dlg->Release();
    while (out.size() > 3 && out.back() == L'\\') out.pop_back();
    return out;
}
#endif

}  // namespace kzs
