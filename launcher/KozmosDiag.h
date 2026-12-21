// KozmosDiag.h - SISTEM > PC TANILAMA: cokme ve takilmanin bilinen PC kaynaklari ve tek tikla duzeltmeler
//
//   * Sanal bellek (pagefile): cekirdek, shader/pipeline onbellegini RAM + Windows commit alani yettigince yukler
//   * Donanim hizlandirmali GPU zamanlamasi (HAGS): NVIDIA kare olusturma icin acik olmali
//   * Iki ekran kartli PC'ler: oyunu yuksek performansli karta atama (HKCU, yonetici gerekmez)
//   * NVIDIA shader heap profili: cekirdegin kendi "nvprofile" komutu (0 ayarlandi, 2 yonetici gerekli, 3 zaten tamam)
//   * Shader onbellegi: boyut, ONAR (bos/yarim dosyalar) ve TEMIZLE. Yalnizca <kurulum>\cache-vodka ve <kurulum>\cache;
//     data\ (kayitlar) ve baska hicbir klasor silinmez, baglanti noktalarinin (junction) icine girilmez.
//   * Disk alani
// Kontroller ve duzeltmeler arka plan is parcaciginda calisir; bitince WM_KZ_DIAG_DONE gonderilir.
#pragma once
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <dxgi.h>
#include <string>
#include <vector>

#define WM_KZ_DIAG_DONE (WM_APP + 8)

namespace kzd {

enum St { ST_WAIT = 0, ST_OK, ST_WARN, ST_BAD, ST_NA };
enum Item { D_PAGEFILE = 0, D_HAGS, D_GPU, D_NVPROF, D_CACHE, D_DISK, D_DEFENDER, D__COUNT };
enum Op {
    OP_CHECK = 0, OP_PAGEFILE_AUTO, OP_HAGS_ON, OP_GPU_PREF, OP_NVPROF, OP_CACHE_REPAIR, OP_CACHE_CLEAR,
    OP_PAGEFILE_32G, OP_DEFENDER_EXCL, OP_PRELAUNCH_FIX
};

struct Result {
    int st[D__COUNT] = {ST_WAIT, ST_WAIT, ST_WAIT, ST_WAIT, ST_WAIT, ST_WAIT, ST_WAIT};
    unsigned long long ramMB = 0, commitMB = 0;
    bool pfAuto = false, pfNone = false;
    int hags = -1;              // -1 bilinmiyor, 0 kapali, 1 acik
    bool nvidia = false;
    int gpuCount = 0;
    bool gpuPref = false;
    int nvCode = -1;            // -1 calismadi, 0/1/2/3 cekirdek cikis kodu
    bool gameRunning = false;
    int defenderExcl = -1;      // -1 bilinmiyor, 0 yok, 1 dislamada
    unsigned long long cacheBytes = 0, cacheFiles = 0, brokenFiles = 0, nvCacheBytes = 0;
    unsigned long long freeBytes = 0;
    // son islemin sonucu (toast icin)
    int op = OP_CHECK;
    int opResult = 0;           // 0 basarili, 1 basarisiz, 2 iptal (UAC), 3 oyun acik
    unsigned long long opCount = 0;
};

inline std::wstring VodkaExe(const std::wstring& base) { return base + L"\\vodka\\vodka.exe"; }

inline bool GameRunning() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"vodka.exe") == 0 || _wcsicmp(pe.szExeFile, L"larp.exe") == 0) { found = true; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

// ---------------------------------------------------------------- klasor boyutu / onbellek
inline bool BrokenName(const wchar_t* n) {
    size_t l = wcslen(n);
    auto ends = [&](const wchar_t* e) { size_t k = wcslen(e); return l >= k && _wcsicmp(n + l - k, e) == 0; };
    return ends(L".tmp") || ends(L".partial") || ends(L".part");
}
// Boyut ve dosya sayisi; reparse point (junction/symlink) klasorlerine girilmez.
inline void DirSize(const std::wstring& d, unsigned long long& bytes, unsigned long long& files, unsigned long long* broken, int depth = 0) {
    if (depth > 24) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            DirSize(d + L"\\" + fd.cFileName, bytes, files, broken, depth + 1);
        } else {
            unsigned long long sz = (static_cast<unsigned long long>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
            bytes += sz;
            files++;
            if (broken && (sz == 0 || BrokenName(fd.cFileName))) (*broken)++;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// onlyBroken: yalnizca bos ve yarim (.tmp/.partial) dosyalar. Klasorun kendisi kalir.
inline void ClearDir(const std::wstring& d, bool onlyBroken, unsigned long long& removed, int depth = 0) {
    if (depth > 24) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileExW((d + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;  // baglantinin hedefine asla dokunulmaz
        std::wstring p = d + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ClearDir(p, onlyBroken, removed, depth + 1);
            if (!onlyBroken) RemoveDirectoryW(p.c_str());  // bossa silinir
        } else {
            unsigned long long sz = (static_cast<unsigned long long>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
            if (onlyBroken && !(sz == 0 || BrokenName(fd.cFileName))) continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileW(p.c_str())) removed++;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
// Silinebilecek onbellek klasorleri: yalnizca kurulumun kendi cache-vodka ve cache klasorleri.
inline std::vector<std::wstring> CacheDirs(const std::wstring& base) {
    std::vector<std::wstring> v;
    if (base.size() < 4) return v;
    for (const wchar_t* n : {L"\\cache-vodka", L"\\cache"}) {
        std::wstring p = base + n;
        DWORD a = GetFileAttributesW(p.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_REPARSE_POINT)) v.push_back(p);
    }
    return v;
}

// ---------------------------------------------------------------- calistirma
inline DWORD RunWait(const std::wstring& exe, const std::wstring& args, const std::wstring& cwd, bool elevated, DWORD timeoutMs, bool* cancelled = nullptr) {
    if (cancelled) *cancelled = false;
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC;
    sei.lpVerb = elevated ? L"runas" : L"open";
    sei.lpFile = exe.c_str();
    sei.lpParameters = args.c_str();
    sei.lpDirectory = cwd.empty() ? nullptr : cwd.c_str();
    sei.nShow = SW_HIDE;
    if (!ShellExecuteExW(&sei) || !sei.hProcess) {
        if (cancelled && GetLastError() == ERROR_CANCELLED) *cancelled = true;
        return 9999;
    }
    DWORD code = 9998;
    if (WaitForSingleObject(sei.hProcess, timeoutMs) == WAIT_OBJECT_0) GetExitCodeProcess(sei.hProcess, &code);
    CloseHandle(sei.hProcess);
    return code;
}
// Gorunmez pencereyle (konsol acilmadan) calistirir
inline DWORD RunHiddenWait(const std::wstring& cmd, const std::wstring& cwd, DWORD timeoutMs) {
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    DWORD code = 9999;
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, cwd.empty() ? nullptr : cwd.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        if (WaitForSingleObject(pi.hProcess, timeoutMs) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
        else { TerminateProcess(pi.hProcess, 9998); code = 9998; }
        CloseHandle(pi.hProcess);
    }
    return code;
}
inline std::wstring SysDir() {
    wchar_t b[MAX_PATH] = {};
    GetSystemDirectoryW(b, MAX_PATH);
    return b;
}

// ---------------------------------------------------------------- kontroller
inline void RecommendedPagefile(unsigned long long ramMB, unsigned long long freeDiskMB,
                                 unsigned long long& initMB, unsigned long long& maxMB, bool& skipStatic) {
    initMB = 0; maxMB = 0; skipStatic = false;
    // Yuksek RAM (48+ GB): statik sanal bellek olusturma, Windows otomatik kalsin.
    if (ramMB >= 47000ull) {
        skipStatic = true;
        return;
    }
    unsigned long long targetInit = 0, targetMax = 0;
    if (ramMB >= 28000ull) {
        // 32 GB sistemler: 8-16 GB sanal bellek (toplam 40-48 GB commit, SSD dostu)
        targetInit = 8192ull;
        targetMax = 16384ull;
    } else if (ramMB >= 15000ull) {
        // 16-24 GB sistemler: 16-32 GB (toplam 32-48+ GB commit)
        targetInit = 16384ull;
        targetMax = 32768ull;
    } else {
        // 8-12 GB sistemler: 24-36 GB (cokme onleyici guvenli commit)
        targetInit = 24576ull;
        targetMax = 36864ull;
    }
    // C: surucusunde en az 10 GB nefes payi birak; yer yetmezse statik dosya zorlama.
    if (freeDiskMB > 0) {
        if (freeDiskMB <= 14336ull) { skipStatic = true; return; }
        unsigned long long usable = freeDiskMB - 10240ull;
        if (targetMax > usable) targetMax = usable;
        if (targetInit > targetMax) targetInit = targetMax;
        if (targetMax < 4096ull) { skipStatic = true; return; }
    }
    initMB = targetInit;
    maxMB = targetMax;
}

inline unsigned long long DiskFreeMB(const wchar_t* driveRoot) {
    ULARGE_INTEGER fb{}, tb{}, tf{};
    if (!GetDiskFreeSpaceExW(driveRoot, &fb, &tb, &tf)) return 0;
    return fb.QuadPart / (1024ull * 1024ull);
}

inline void CheckPagefile(Result& r) {
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    r.ramMB = ms.ullTotalPhys / (1024ull * 1024ull);
    r.commitMB = ms.ullTotalPageFile / (1024ull * 1024ull);
    wchar_t buf[2048] = {};
    DWORD sz = sizeof(buf) - sizeof(wchar_t);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management", L"PagingFiles",
                     RRF_RT_REG_MULTI_SZ, nullptr, buf, &sz) == ERROR_SUCCESS) {
        bool any = false;
        for (const wchar_t* p = buf; *p; p += wcslen(p) + 1) {
            any = true;
            std::wstring e = p;
            if (e.size() >= 2 && e[0] == L'?' && e[1] == L':') r.pfAuto = true;
            // "C:\pagefile.sys 0 0" = Windows yonetir
            size_t sp = e.find(L' ');
            if (sp != std::wstring::npos && e.substr(sp) == L" 0 0") r.pfAuto = true;
        }
        r.pfNone = !any;
    }
    unsigned long long pfMB = r.commitMB > r.ramMB ? r.commitMB - r.ramMB : 0;
    if (r.ramMB >= 47000ull || r.commitMB >= 36864ull) r.st[D_PAGEFILE] = ST_OK;
    else if (r.commitMB < 24576ull || pfMB < 4000ull) r.st[D_PAGEFILE] = ST_BAD;
    else r.st[D_PAGEFILE] = ST_WARN;
}

inline std::wstring DiagReadGameDir(const std::wstring& base) {
    HANDLE h = CreateFileW((base + L"\\game-dir.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    char buf[2048] = {};
    DWORD rd = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &rd, nullptr);
    CloseHandle(h);
    std::string s(buf, rd);
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF) s.erase(0, 3);
    size_t nl = s.find_first_of("\r\n");
    if (nl != std::string::npos) s.resize(nl);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '"' || s.back() == '\\')) s.pop_back();
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, 0);
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

inline std::wstring PsQuote(const std::wstring& s) {
    std::wstring out = L"'";
    for (wchar_t c : s) {
        if (c == L'\'') out += L"''";
        else out += c;
    }
    out += L"'";
    return out;
}

inline void CheckDefender(const std::wstring& base, const std::wstring& gameDir, Result& r) {
    HKEY hk = nullptr;
    r.defenderExcl = -1;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows Defender\\Exclusions\\Paths", 0, KEY_READ | KEY_WOW64_64KEY, &hk) == ERROR_SUCCESS) {
        bool hasBase = false, hasGame = gameDir.empty();
        for (DWORD i = 0; ; ++i) {
            wchar_t nm[512] = {};
            DWORD nml = 512;
            if (RegEnumValueW(hk, i, nm, &nml, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            if (!_wcsicmp(nm, base.c_str())) hasBase = true;
            if (!gameDir.empty() && !_wcsicmp(nm, gameDir.c_str())) hasGame = true;
        }
        RegCloseKey(hk);
        r.defenderExcl = (hasBase && hasGame) ? 1 : 0;
    }
    r.st[D_DEFENDER] = (r.defenderExcl == 1) ? ST_OK : ST_WARN;
}

inline bool NeedsPrelaunchCommitWarn(unsigned long long& ramGB, unsigned long long& commitGB) {
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    unsigned long long rMB = ms.ullTotalPhys / (1024ull * 1024ull);
    unsigned long long cMB = ms.ullTotalPageFile / (1024ull * 1024ull);
    ramGB = (rMB + 512) / 1024;
    commitGB = (cMB + 512) / 1024;
    // 48+ GB RAM sistemlerde gereksiz sanal bellek uyarisi cikarma.
    if (rMB >= 47000ull) return false;
    return cMB < 36864ull;
}

inline void CheckGpus(Result& r) {
    IDXGIFactory1* f = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f)))) return;
    IDXGIAdapter1* a = nullptr;
    for (UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 d{};
        a->GetDesc1(&d);
        a->Release();
        if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
        if (d.VendorId == 0x1414) continue;  // Microsoft Basic Render
        r.gpuCount++;
        if (d.VendorId == 0x10DE) r.nvidia = true;
    }
    f->Release();
}

inline bool GpuPrefSet(const std::wstring& exe) {
    wchar_t v[256] = {};
    DWORD sz = sizeof(v) - sizeof(wchar_t);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", exe.c_str(), RRF_RT_REG_SZ, nullptr, v, &sz) != ERROR_SUCCESS)
        return false;
    return wcsstr(v, L"GpuPreference=2;") != nullptr;
}

inline void CheckAll(const std::wstring& base, Result& r, bool runNvProfile) {
    CheckPagefile(r);
    // HAGS
    DWORD hw = 0, sz = sizeof(hw);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers", L"HwSchMode", RRF_RT_REG_DWORD, nullptr, &hw, &sz) == ERROR_SUCCESS)
        r.hags = (hw == 2) ? 1 : 0;
    CheckGpus(r);
    if (r.hags == 1) r.st[D_HAGS] = ST_OK;
    else if (!r.nvidia) r.st[D_HAGS] = ST_NA;
    else r.st[D_HAGS] = ST_WARN;
    // hibrit GPU
    std::wstring vexe = VodkaExe(base);
    if (r.gpuCount <= 1) r.st[D_GPU] = ST_OK;
    else {
        r.gpuPref = GpuPrefSet(vexe);
        r.st[D_GPU] = r.gpuPref ? ST_OK : ST_WARN;
    }
    // NVIDIA shader heap profili
    r.gameRunning = GameRunning();
    if (!r.nvidia) r.st[D_NVPROF] = ST_NA;
    else if (GetFileAttributesW(vexe.c_str()) == INVALID_FILE_ATTRIBUTES) r.st[D_NVPROF] = ST_NA;
    else if (runNvProfile && !r.gameRunning) {
        r.nvCode = static_cast<int>(RunHiddenWait(L"\"" + vexe + L"\" nvprofile", base, 30000));
        r.st[D_NVPROF] = (r.nvCode == 0 || r.nvCode == 3) ? ST_OK : (r.nvCode == 2 ? ST_WARN : ST_BAD);
    } else {
        r.st[D_NVPROF] = ST_WAIT;
    }
    // shader onbellegi
    for (auto& d : CacheDirs(base)) DirSize(d, r.cacheBytes, r.cacheFiles, &r.brokenFiles);
    {
        wchar_t la[MAX_PATH] = {};
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH)) {
            unsigned long long f = 0;
            DirSize(std::wstring(la) + L"\\NVIDIA\\DXCache", r.nvCacheBytes, f, nullptr);
        }
    }
    r.st[D_CACHE] = r.brokenFiles ? ST_WARN : ST_OK;
    // disk
    ULARGE_INTEGER fb{}, tb{}, tf{};
    if (GetDiskFreeSpaceExW((base + L"\\").c_str(), &fb, &tb, &tf)) r.freeBytes = fb.QuadPart;
    unsigned long long gb = r.freeBytes / (1024ull * 1024ull * 1024ull);
    r.st[D_DISK] = gb >= 20 ? ST_OK : (gb >= 6 ? ST_WARN : ST_BAD);
    CheckDefender(base, DiagReadGameDir(base), r);
}

// ---------------------------------------------------------------- is parcacigi
struct Job { HWND hwnd; std::wstring base; int op; };

inline DWORD RunPagefile32G(bool* cancelled) {
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    unsigned long long ramMB = ms.ullTotalPhys / (1024ull * 1024ull);
    unsigned long long initMB = 0, maxMB = 0;
    bool skipStatic = false;
    RecommendedPagefile(ramMB, DiskFreeMB(L"C:\\"), initMB, maxMB, skipStatic);
    std::wstring ps = SysDir() + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    if (skipStatic) {
        return RunWait(ps, L"-NoProfile -ExecutionPolicy Bypass -Command \"$c = Get-CimInstance Win32_ComputerSystem; "
                           L"Set-CimInstance -InputObject $c -Property @{AutomaticManagedPagefile=$true}; exit 0\"",
                       L"", true, 120000, cancelled);
    }
    std::wstring cmd =
        L"-NoProfile -ExecutionPolicy Bypass -Command \""
        L"$cs = Get-CimInstance Win32_ComputerSystem; "
        L"if ($cs.AutomaticManagedPagefile) { Set-CimInstance -InputObject $cs -Property @{AutomaticManagedPagefile=$false} }; "
        L"$pf = Get-CimInstance Win32_PageFileSetting | Where-Object { $_.Name -like 'C:*' } | Select-Object -First 1; "
        L"if ($pf) { Set-CimInstance -InputObject $pf -Property @{InitialSize=" + std::to_wstring(initMB) + L"; MaximumSize=" + std::to_wstring(maxMB) + L"} } "
        L"else { New-CimInstance -ClassName Win32_PageFileSetting -Property @{Name='C:\\pagefile.sys'; InitialSize=" + std::to_wstring(initMB) + L"; MaximumSize=" + std::to_wstring(maxMB) + L"} | Out-Null }; "
        L"exit 0\"";
    return RunWait(ps, cmd, L"", true, 120000, cancelled);
}

inline DWORD RunDefenderExcl(const std::wstring& base, const std::wstring& gameDir, bool* cancelled) {
    std::wstring ps = SysDir() + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    std::wstring paths = PsQuote(base);
    if (!gameDir.empty()) paths += L", " + PsQuote(gameDir);
    std::wstring cmd = L"-NoProfile -ExecutionPolicy Bypass -Command \"Add-MpPreference -ExclusionPath @(" + paths + L") -ErrorAction SilentlyContinue; exit 0\"";
    return RunWait(ps, cmd, L"", true, 60000, cancelled);
}

inline DWORD WINAPI Thread(LPVOID p) {
    Job* j = static_cast<Job*>(p);
    Result* r = new Result();
    r->op = j->op;
    bool cancelled = false;
    switch (j->op) {
    case OP_PAGEFILE_AUTO: {
        std::wstring ps = SysDir() + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        DWORD c = RunWait(ps, L"-NoProfile -ExecutionPolicy Bypass -Command \"$c = Get-CimInstance Win32_ComputerSystem; "
                              L"Set-CimInstance -InputObject $c -Property @{AutomaticManagedPagefile=$true}; exit 0\"",
                          L"", true, 120000, &cancelled);
        r->opResult = cancelled ? 2 : (c == 0 ? 0 : 1);
        break;
    }
    case OP_PAGEFILE_32G: {
        DWORD c = RunPagefile32G(&cancelled);
        r->opResult = cancelled ? 2 : (c == 0 ? 0 : 1);
        break;
    }
    case OP_DEFENDER_EXCL: {
        DWORD c = RunDefenderExcl(j->base, DiagReadGameDir(j->base), &cancelled);
        r->opResult = cancelled ? 2 : (c == 0 ? 0 : 1);
        break;
    }
    case OP_PRELAUNCH_FIX: {
        MEMORYSTATUSEX ms{sizeof(ms)};
        GlobalMemoryStatusEx(&ms);
        unsigned long long initMB = 0, maxMB = 0;
        bool skipStatic = false;
        RecommendedPagefile(ms.ullTotalPhys / (1024ull * 1024ull), DiskFreeMB(L"C:\\"), initMB, maxMB, skipStatic);
        std::wstring ps = SysDir() + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        std::wstring gd = DiagReadGameDir(j->base);
        std::wstring paths = PsQuote(j->base);
        if (!gd.empty()) paths += L", " + PsQuote(gd);
        std::wstring pfCmd;
        if (!skipStatic) {
            pfCmd =
                L"$cs = Get-CimInstance Win32_ComputerSystem; "
                L"if ($cs.AutomaticManagedPagefile) { Set-CimInstance -InputObject $cs -Property @{AutomaticManagedPagefile=$false} }; "
                L"$pf = Get-CimInstance Win32_PageFileSetting | Where-Object { $_.Name -like 'C:*' } | Select-Object -First 1; "
                L"if ($pf) { Set-CimInstance -InputObject $pf -Property @{InitialSize=" + std::to_wstring(initMB) + L"; MaximumSize=" + std::to_wstring(maxMB) + L"} } "
                L"else { New-CimInstance -ClassName Win32_PageFileSetting -Property @{Name='C:\\pagefile.sys'; InitialSize=" + std::to_wstring(initMB) + L"; MaximumSize=" + std::to_wstring(maxMB) + L"} | Out-Null }; ";
        }
        std::wstring cmd =
            L"-NoProfile -ExecutionPolicy Bypass -Command \"" + pfCmd +
            L"Add-MpPreference -ExclusionPath @(" + paths + L") -ErrorAction SilentlyContinue; "
            L"exit 0\"";
        DWORD c = RunWait(ps, cmd, L"", true, 120000, &cancelled);
        r->opResult = cancelled ? 2 : (c == 0 ? 0 : 1);
        break;
    }
    case OP_HAGS_ON: {
        DWORD c = RunWait(SysDir() + L"\\reg.exe",
                          L"add \"HKLM\\SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers\" /v HwSchMode /t REG_DWORD /d 2 /f",
                          L"", true, 60000, &cancelled);
        r->opResult = cancelled ? 2 : (c == 0 ? 0 : 1);
        break;
    }
    case OP_GPU_PREF: {
        std::wstring vexe = VodkaExe(j->base);
        const wchar_t* v = L"GpuPreference=2;";
        LSTATUS s = RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", vexe.c_str(), REG_SZ, v,
                                    static_cast<DWORD>((wcslen(v) + 1) * sizeof(wchar_t)));
        r->opResult = (s == ERROR_SUCCESS) ? 0 : 1;
        break;
    }
    case OP_NVPROF: {
        if (GameRunning()) { r->opResult = 3; break; }
        DWORD c = RunWait(VodkaExe(j->base), L"nvprofile", j->base, true, 60000, &cancelled);
        r->opResult = cancelled ? 2 : ((c == 0 || c == 3) ? 0 : 1);
        break;
    }
    case OP_CACHE_REPAIR:
    case OP_CACHE_CLEAR: {
        if (GameRunning()) { r->opResult = 3; break; }
        for (auto& d : CacheDirs(j->base)) ClearDir(d, j->op == OP_CACHE_REPAIR, r->opCount);
        r->opResult = 0;
        break;
    }
    default: break;
    }
    // islemden sonra her sey yeniden kontrol edilir (nvprofile yalnizca ilk kontrolde ve kendi islemi sonrasi calisir)
    CheckAll(j->base, *r, j->op == OP_CHECK || j->op == OP_NVPROF);
    PostMessageW(j->hwnd, WM_KZ_DIAG_DONE, 0, reinterpret_cast<LPARAM>(r));
    delete j;
    return 0;
}

inline bool Start(HWND hwnd, const std::wstring& base, int op) {
    Job* j = new Job{hwnd, base, op};
    HANDLE t = CreateThread(nullptr, 0, Thread, j, 0, nullptr);
    if (!t) { delete j; return false; }
    CloseHandle(t);
    return true;
}

inline std::wstring FmtSize(unsigned long long b) {
    wchar_t buf[48];
    double g = b / (1024.0 * 1024.0 * 1024.0);
    if (g >= 1.0) swprintf(buf, 48, L"%.1f GB", g);
    else swprintf(buf, 48, L"%.0f MB", b / (1024.0 * 1024.0));
    return buf;
}

}  // namespace kzd
