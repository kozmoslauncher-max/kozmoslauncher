// KozmosRuntimes.h - NVIDIA ekstra bilesenleri (Kozmos): DLSS 5 Noral Goruntu modeli ve
// DLSS Isin Yeniden Olusturma (Ray Reconstruction). Dosyalar ureticilerin kendi yayin
// adreslerinden indirilir; her arsiv ve her dosya sabit SHA-256 ile dogrulanir, dogrulanmayan
// hicbir sey yerine konmaz. (Adresler ve ozetler Kozmos Cekirdek'in dayandigi VODKA
// launcher'indaki "Get Runtimes" listesiyle aynidir.)
#pragma once
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <cstdio>
#include "miniz.h"

namespace kzrt {

enum Pkg { P_NR = 0, P_RR = 1, P_CORE_DLSS = 2, P_CORE_AMD = 3, P__COUNT };

struct Member { const char* inArchive; const wchar_t* folder; const wchar_t* name; const char* sha; };

// DLSS 5: tek arsivde iki model var. Imzali olan (RTX 50, NVIDIA NGX) vodka\dlss'e,
// RTX 20/30/40 icin openNR modeli ayri vodka\dlss-nr-compat klasorune gider
// (imzasiz dosya NGX'in arama yoluna asla konmaz).
static const wchar_t* kNrUrl =
    L"https://github.com/ShyVortex/dlss-unlocked/releases/download/NR-v0.10.11/dlss-unlocked-standalone-NR-v0.10.11.zip";
static const char* kNrZipSha = "ccdaeed76f8a1cf4247909b11635b79aa23a727012a7baf867c8b4796f7488e4";
static const uint64_t kNrZipSize = 745405590ull;
static const Member kNrMembers[] = {
    {"OptiScaler/streamline/nvngx_dlssnr.dll", L"dlss", L"nvngx_dlssnr.dll",
     "2bc19bc09a7b89dd44f73e2ac0108fcc586e2154bdd0830f242f4f040e28789f"},
    {"nvngx_dlssnr.dll", L"dlss-nr-compat", L"nvngx_dlssnr.dll",
     "cdfa6c1ec784867182164c7836f324f087b5c9f374d0c9fe46f54999feabf3ed"},
};
static const wchar_t* kRrUrl =
    L"https://github.com/NVIDIA/DLSS/raw/9981c6350dc58c0ce21f024fd65e31e851c31689/lib/Windows_x86_64/rel/nvngx_dlssd.dll";
static const char* kRrSha = "b49435ae346f227feafe7bbe937d88277ea0ee7323975ec06488f377fdb46cee";

struct Job {
    std::atomic<int> state{0};  // 0 bos, 1 calisiyor, 2 bitti, 3 hata
    std::atomic<uint64_t> got{0}, total{0};
    std::atomic<int> phase{0};  // 0 indiriliyor, 1 dogrulaniyor, 2 cikariliyor
    std::mutex m;
    std::wstring err;
};
static Job g_jobs[P__COUNT];
static HWND g_notify = nullptr;
static UINT g_notifyMsg = 0;

static void Ping() {
    static std::atomic<ULONGLONG> last{0};
    ULONGLONG now = GetTickCount64();
    if (now - last.load() >= 400 && g_notify) { last = now; PostMessageW(g_notify, g_notifyMsg, 0, 0); }
}

struct Sha {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    bool ok = false;
    Sha() {
        ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 &&
             BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) >= 0;
    }
    ~Sha() { if (h) BCryptDestroyHash(h); if (alg) BCryptCloseAlgorithmProvider(alg, 0); }
    void Add(const void* p, size_t n) { if (ok && n) BCryptHashData(h, (PUCHAR)p, (ULONG)n, 0); }
    std::string Hex() {
        unsigned char d[32] = {};
        if (!ok || BCryptFinishHash(h, d, 32, 0) < 0) return "";
        static const char* x = "0123456789abcdef";
        std::string s;
        for (unsigned char c : d) { s += x[c >> 4]; s += x[c & 15]; }
        return s;
    }
};

static bool EqI(const std::string& a, const char* b) { return _stricmp(a.c_str(), b) == 0; }

// HTTPS GET -> dosya, SHA-256 ile. Yonlendirmeler (GitHub -> indirme sunucusu) izlenir.
static bool Download(const wchar_t* url, const std::wstring& out, uint64_t maxBytes, Job& j, std::string& sha, std::wstring& err) {
    URL_COMPONENTS uc{}; uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2048;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) { err = L"adres"; return false; }
    HINTERNET s = WinHttpOpen(L"Kozmos/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
    if (!s) s = WinHttpOpen(L"Kozmos/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!s) { err = L"WinHTTP"; return false; }
    DWORD proto = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | 0x2000 /*TLS1_3*/;
    WinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &proto, sizeof(proto));
    WinHttpSetTimeouts(s, 15000, 15000, 30000, 60000);
    HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : nullptr;
    bool ok = false;
    HANDLE f = INVALID_HANDLE_VALUE;
    do {
        if (!r) { err = L"ba\u011Flant\u0131"; break; }
        if (!WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(r, nullptr)) { err = L"sunucuya ula\u015F\u0131lamad\u0131"; break; }
        DWORD code = 0, sz = sizeof(code);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &sz, nullptr);
        if (code != 200) { err = L"HTTP " + std::to_wstring(code); break; }
        wchar_t lenBuf[32] = {}; DWORD lb = sizeof(lenBuf);
        if (WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, lenBuf, &lb, nullptr)) j.total = _wcstoui64(lenBuf, nullptr, 10);
        f = CreateFileW(out.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) { err = L"dosya yaz\u0131lamad\u0131"; break; }
        Sha h;
        std::string buf(1 << 20, '\0');
        uint64_t got = 0;
        bool fail = false;
        for (;;) {
            DWORD rd = 0;
            if (!WinHttpReadData(r, &buf[0], (DWORD)buf.size(), &rd)) { err = L"indirme kesildi"; fail = true; break; }
            if (!rd) break;
            got += rd;
            if (got > maxBytes) { err = L"beklenenden b\u00FCy\u00FCk"; fail = true; break; }
            DWORD wr = 0;
            if (!WriteFile(f, buf.data(), rd, &wr, nullptr) || wr != rd) { err = L"disk dolu olabilir"; fail = true; break; }
            h.Add(buf.data(), rd);
            j.got = got;
            Ping();
        }
        if (fail) break;
        sha = h.Hex();
        ok = true;
    } while (false);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (!ok) DeleteFileW(out.c_str());
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return ok;
}

struct ExtractCtx { HANDLE f; Sha* h; bool fail; };
static size_t ExtractWrite(void* op, mz_uint64, const void* p, size_t n) {
    auto* x = static_cast<ExtractCtx*>(op);
    DWORD wr = 0;
    if (!WriteFile(x->f, p, (DWORD)n, &wr, nullptr) || wr != n) { x->fail = true; return 0; }
    x->h->Add(p, n);
    return n;
}

static void MkDirs(const std::wstring& d) {
    for (size_t i = 3; i <= d.size(); ++i)
        if (i == d.size() || d[i] == L'\\') CreateDirectoryW(d.substr(0, i).c_str(), nullptr);
}

// Dosyayi .part olarak yaz, ozeti tutarsa yerine koy.
static bool Place(const std::wstring& part, const std::wstring& dst, const std::string& sha, const char* want, std::wstring& err) {
    if (!EqI(sha, want)) { DeleteFileW(part.c_str()); err = L"SHA-256 uyu\u015Fmad\u0131"; return false; }
    if (!MoveFileExW(part.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(part.c_str()); err = L"dosya yerine konamad\u0131 (oyun a\u00E7\u0131k m\u0131?)"; return false;
    }
    return true;
}

static void RunNr(std::wstring vodkaDir, std::wstring tmpDir) {
    Job& j = g_jobs[P_NR];
    std::wstring err;
    MkDirs(tmpDir);
    std::wstring zip = tmpDir + L"\\dlss5-nr.zip";
    std::string sha;
    bool ok = Download(kNrUrl, zip, kNrZipSize, j, sha, err);
    if (ok) { j.phase = 1; Ping(); if (!EqI(sha, kNrZipSha)) { ok = false; err = L"ar\u015Fiv SHA-256 uyu\u015Fmad\u0131"; } }
    if (ok) {
        j.phase = 2; Ping();
        FILE* zf = _wfopen(zip.c_str(), L"rb");
        mz_zip_archive z{};
        if (!zf || !mz_zip_reader_init_cfile(&z, zf, 0, 0)) { ok = false; err = L"ar\u015Fiv a\u00E7\u0131lamad\u0131"; }
        else {
            for (const Member& m : kNrMembers) {
                int idx = mz_zip_reader_locate_file(&z, m.inArchive, nullptr, 0);
                if (idx < 0) { ok = false; err = L"ar\u015Fivde model yok"; break; }
                std::wstring dir = vodkaDir + L"\\" + m.folder, dst = dir + L"\\" + m.name, part = dst + L".part";
                MkDirs(dir);
                HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (f == INVALID_HANDLE_VALUE) { ok = false; err = L"dosya yaz\u0131lamad\u0131"; break; }
                Sha h;
                ExtractCtx x{f, &h, false};
                bool ex = mz_zip_reader_extract_to_callback(&z, (mz_uint)idx, ExtractWrite, &x, 0) && !x.fail;
                CloseHandle(f);
                if (!ex) { DeleteFileW(part.c_str()); ok = false; err = L"model \u00E7\u0131kar\u0131lamad\u0131"; break; }
                if (!Place(part, dst, h.Hex(), m.sha, err)) { ok = false; break; }
            }
            mz_zip_reader_end(&z);
        }
        if (zf) fclose(zf);
    }
    DeleteFileW(zip.c_str());
    { std::lock_guard<std::mutex> lk(j.m); j.err = err; }
    j.state = ok ? 2 : 3;
    if (g_notify) PostMessageW(g_notify, g_notifyMsg, 0, 0);
}

static void RunRr(std::wstring vodkaDir) {
    Job& j = g_jobs[P_RR];
    std::wstring err, dir = vodkaDir + L"\\dlss", dst = dir + L"\\nvngx_dlssd.dll", part = dst + L".part";
    MkDirs(dir);
    std::string sha;
    bool ok = Download(kRrUrl, part, 256ull << 20, j, sha, err) && Place(part, dst, sha, kRrSha, err);
    { std::lock_guard<std::mutex> lk(j.m); j.err = err; }
    j.state = ok ? 2 : 3;
    if (g_notify) PostMessageW(g_notify, g_notifyMsg, 0, 0);
}

static bool Busy(Pkg p) { return g_jobs[p].state == 1; }

static bool FileOk(const std::wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    return GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &a) && (a.nFileSizeHigh || a.nFileSizeLow > 100 * 1024);
}
static bool Installed(Pkg p, const std::wstring& base) {
    if (p == P_NR) return FileOk(base + L"\\vodka\\dlss\\nvngx_dlssnr.dll") || FileOk(base + L"\\vodka\\dlss-nr-compat\\nvngx_dlssnr.dll");
    if (p == P_RR) return FileOk(base + L"\\vodka\\dlss\\nvngx_dlssd.dll");
    if (p == P_CORE_AMD) {
        return FileOk(base + L"\\vodka\\fsr\\amd_fidelityfx_loader_dx12.dll") &&
               FileOk(base + L"\\vodka\\xess\\libxess.dll") &&
               FileOk(base + L"\\vodka\\xess\\libxess_fg.dll") &&
               FileOk(base + L"\\vodka\\xess\\libxell.dll");
    }
    return FileOk(base + L"\\vodka\\dlss\\nvngx_dlss.dll") &&
           FileOk(base + L"\\vodka\\streamline\\sl.interposer.dll") &&
           FileOk(base + L"\\vodka\\streamline\\nvngx_dlssg.dll") &&
           FileOk(base + L"\\vodka\\dlss\\nvngx_latewarp.dll");
}

static void RunCorePack(Pkg pkg, const wchar_t* comps, std::wstring base, std::wstring vodkaDir) {
    Job& j = g_jobs[pkg];
    std::wstring err;
    std::wstring script = vodkaDir + L"\\scripts\\get-runtimes.ps1";
    WIN32_FILE_ATTRIBUTE_DATA a{};
    bool ok = false;
    if (GetFileAttributesExW(script.c_str(), GetFileExInfoStandard, &a)) {
        wchar_t sysDir[MAX_PATH] = {};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        std::wstring ps = std::wstring(sysDir) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        std::wstring cmd = L"\"" + ps + L"\" -NoProfile -ExecutionPolicy Bypass -File \"" + script +
                           L"\" -Destination \"" + vodkaDir + L"\" -Components " + comps;
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> buf(cmd.begin(), cmd.end());
        buf.push_back(0);
        if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, vodkaDir.c_str(), &si, &pi)) {
            CloseHandle(pi.hThread);
            DWORD wait = WaitForSingleObject(pi.hProcess, 15 * 60 * 1000);
            DWORD code = 1;
            if (wait == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
            else TerminateProcess(pi.hProcess, 2);
            CloseHandle(pi.hProcess);
            std::wstring oldDxgi = vodkaDir + L"\\dxgi.dll";
            if (GetFileAttributesW(oldDxgi.c_str()) != INVALID_FILE_ATTRIBUTES) {
                MoveFileExW(oldDxgi.c_str(), (vodkaDir + L"\\dxgi.dll.old_disabled").c_str(), MOVEFILE_REPLACE_EXISTING);
            }
            if (code == 0 && Installed(pkg, base)) ok = true;
            else err = (pkg == P_CORE_AMD) ? L"FSR / XeSS indirilemedi" : L"DLSS / Streamline indirilemedi";
        } else {
            err = L"PowerShell ba\u015Flat\u0131lamad\u0131";
        }
    } else {
        err = L"get-runtimes.ps1 yok";
    }
    { std::lock_guard<std::mutex> lk(j.m); j.err = err; }
    j.state = ok ? 2 : 3;
    if (g_notify) PostMessageW(g_notify, g_notifyMsg, 0, 0);
}

static void Start(Pkg p, const std::wstring& base, HWND notify, UINT msg) {
    if (Busy(p)) return;
    g_notify = notify; g_notifyMsg = msg;
    Job& j = g_jobs[p];
    j.got = 0; j.total = 0; j.phase = 0; j.state = 1;
    std::wstring vodka = base + L"\\vodka";
    if (p == P_NR) std::thread(RunNr, vodka, base + L"\\kozmos\\indir").detach();
    else if (p == P_RR) std::thread(RunRr, vodka).detach();
    else if (p == P_CORE_AMD) std::thread(RunCorePack, P_CORE_AMD, L"D3D12,FSR,XeSS,SDL3", base, vodka).detach();
    else std::thread(RunCorePack, P_CORE_DLSS, L"D3D12,DLSS,DLSSLATEWARP,Streamline,MFG,FSR,XeSS,SDL3", base, vodka).detach();
}

}  // namespace kzrt
