// KozmosSetup - Kozmos GTA VI PC kurulum sihirbazi
//
// Americas Launcher ya da baska bir arac gerekmez. Kurulum:
//   1) Gomulu paketi (Kozmos launcher, guncelleyici, ayar sablonlari, Turkce altyazi) acar
//   2) Kozmos Cekirdek'i (VODKA v0.9.2 tabanli) paketten kurar; internetten cekirdek indirmez
//   3) DLSS / FSR / Streamline / Agility SDK / SDL3 dosyalarini cekirdegin betigiyle
//      yayincilarin resmi adreslerinden indirir ve dogrular
//   4) Donanima gore (GPU, VRAM, RAM, CPU, ekran) kasmayan ayarlari yazar
//   5) Istege bagli NVIDIA surucu ayari (yonetici izni) ve kisayollar
// Oyun dosyalari pakette yoktur; oyun klasorune hicbir sey yazilmaz.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dxgi.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "miniz.h"
#define KZL_TABLE_FILE "setup_lang_table.inc"
#include "KozmosLang.h"  // 8 dil: Turkce kaynak metin -> T(L"...")
#include "KozmosSaves.h"
#include "KozmosScore.h"  // sistem puani ve onerilen ayarlar (launcher ile ortak)
#include "KozmosSafe.h"   // 8 GB VRAM / AMD guvenli profil (launcher ile ortak)
#include "KozmosClean.h"  // kayitlara dokunmadan cakisim / eski shader temizligi
#ifndef KOZMOS_VERSION
#define KOZMOS_VERSION L"1.2.0"
#endif
#include "kz_fx.h"

using namespace Gdiplus;

#ifdef _MSC_VER
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")
#endif

static const char* kVodkaVersion = "1.1.4-kozmos1";  // Kozmos Cekirdek (pakette gelir; Vodka Continued v1.1.4 tabanli)
// Kozmos Menu (MIT lisansli menu tabani + Kozmos temasi/Turkcesi); pakete dahil, test edilip onaylanan surum
static const char* kMenuVersion = "0.12.0-alpha";
static const char* kMenuZipSha = "cae30419f28cccc600ffda81b626aa2141324d5e43047840299684163c37ce50";
// Paketteki mods\KozmosMenu.asi Kozmos derlemesidir (Diller, Kozmos Ekstra, renk kareleri). Eski kurulumlardaki
// eski adli menu dosyalari kurulumda kaldirilir (iki menu birden yuklenmesin).
static const int kMenuKozmosPatch = 5;
static const wchar_t* kAppTitle = L"Kozmos \x2022 GTA VI PC Kurulumu";

// ------------------------------------------------------------------ helpers
static std::string U8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool IsDir(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring Parent(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"" : p.substr(0, i);
}
static void MkDirs(const std::wstring& p) {
    if (p.empty() || IsDir(p)) return;
    MkDirs(Parent(p));
    CreateDirectoryW(p.c_str(), nullptr);
}
static bool WriteBytes(const std::wstring& p, const void* d, size_t n) {
    MkDirs(Parent(p));
    std::wstring tmp = p + L".kztmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    BOOL ok = n ? WriteFile(h, d, (DWORD)n, &w, nullptr) : TRUE;
    CloseHandle(h);
    if (!ok || w != n) { DeleteFileW(tmp.c_str()); return false; }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp.c_str()); return false; }
    return true;
}
static bool WriteText(const std::wstring& p, const std::string& s) { return WriteBytes(p, s.data(), s.size()); }
static std::string ReadTextFile(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    std::string o;
    char b[4096];
    DWORD n = 0;
    while (ReadFile(h, b, sizeof(b), &n, nullptr) && n) { o.append(b, n); if (o.size() > (1u << 20)) break; }
    CloseHandle(h);
    return o;
}
static std::wstring FullPath(const std::wstring& p) {
    wchar_t b[MAX_PATH * 2];
    DWORD n = GetFullPathNameW(p.c_str(), MAX_PATH * 2, b, nullptr);
    std::wstring r = (n && n < MAX_PATH * 2) ? std::wstring(b, n) : p;
    while (r.size() > 3 && (r.back() == L'\\' || r.back() == L'/')) r.pop_back();
    return r;
}
static bool PathInside(const std::wstring& child, const std::wstring& parent) {
    std::wstring c = FullPath(child), p = FullPath(parent);
    CharLowerW(&c[0]);
    CharLowerW(&p[0]);
    return c == p || (c.size() > p.size() && c.compare(0, p.size(), p) == 0 && c[p.size()] == L'\\');
}

static std::wstring g_logPath;
static void Log(const std::string& s) {
    if (g_logPath.empty()) return;
    MkDirs(Parent(g_logPath));
    HANDLE h = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char ts[32];
    snprintf(ts, sizeof(ts), "[%02u:%02u:%02u] ", st.wHour, st.wMinute, st.wSecond);
    std::string l = ts + s + "\r\n";
    DWORD w;
    WriteFile(h, l.data(), (DWORD)l.size(), &w, nullptr);
    CloseHandle(h);
}

// Gizli calistir, ciktiyi setup.log'a ekle, cikis kodunu dondur
static DWORD RunHidden(const std::wstring& cmd, const std::wstring& cwd, DWORD timeoutMs) {
    Log("RUN " + U8(cmd));
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE logH = CreateFileW(g_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS, 0, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | (logH != INVALID_HANDLE_VALUE ? STARTF_USESTDHANDLES : 0);
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = logH;
    si.hStdError = logH;
    si.hStdInput = nullptr;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    DWORD code = 0xFFFFFFFF;
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, logH != INVALID_HANDLE_VALUE, CREATE_NO_WINDOW, nullptr,
                       cwd.empty() ? nullptr : cwd.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        if (WaitForSingleObject(pi.hProcess, timeoutMs) == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 0xFFFFFFFE);
            Log("ZAMAN ASIMI");
        }
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
    } else {
        Log("CreateProcess hatasi " + std::to_string(GetLastError()));
    }
    if (logH != INVALID_HANDLE_VALUE) CloseHandle(logH);
    Log("EXIT " + std::to_string(code));
    return code;
}

// ------------------------------------------------------------------ hardware
struct Hw {
    std::wstring gpuName = L"Bilinmiyor";
    UINT vendor = 0;
    unsigned long long vramMB = 0, ramMB = 0;
    int threads = 0;
    int scrW = 1920, scrH = 1080;
    int rtxGen = 0;  // 20/30/40/50, 0 = RTX degil
};
static Hw g_hw;
static constexpr const char* kDefaultDiscordUrl = "https://discord.gg/xC7tJPDtSa";
static kzsc::Rec g_rec;  // sistem puani ve oneriler
static kzsc::Hw g_scHw;
static int g_fluidMode = 0;

static void DetectHw() {
    IDXGIFactory1* f = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) {
        IDXGIAdapter1* a = nullptr;
        for (UINT i = 0; f->EnumAdapters1(i, &a) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 d{};
            a->GetDesc1(&d);
            a->Release();
            if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            unsigned long long mb = d.DedicatedVideoMemory / (1024ull * 1024ull);
            if (mb > g_hw.vramMB) {
                g_hw.vramMB = mb;
                g_hw.vendor = d.VendorId;
                g_hw.gpuName = d.Description;
            }
        }
        f->Release();
    }
    MEMORYSTATUSEX ms{sizeof(ms)};
    GlobalMemoryStatusEx(&ms);
    g_hw.ramMB = ms.ullTotalPhys / (1024ull * 1024ull);
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    g_hw.threads = (int)si.dwNumberOfProcessors;
    g_hw.scrW = GetSystemMetrics(SM_CXSCREEN);
    g_hw.scrH = GetSystemMetrics(SM_CYSCREEN);
    {
        kzsc::Detect(g_scHw);
        g_fluidMode = kzsc::DefaultFluidMode(g_scHw);
        g_rec = kzsc::Recommend(g_scHw, g_fluidMode);
        Log("Sistem puani " + std::to_string(g_rec.total) + " (cpu " + std::to_string(g_rec.cpu) + ", gpu " + std::to_string(g_rec.gpu) +
            ", ram " + std::to_string(g_rec.ram) + "), seviye " + std::to_string(g_rec.tier) + ", mod " + std::to_string(g_fluidMode) +
            ", fps " + std::to_string(g_rec.fps) + ", fg " + g_rec.fg);
    }
    g_hw.rtxGen = kzsc::ParseRtxGen(g_hw.gpuName, g_hw.vendor);
    Log("GPU=" + U8(g_hw.gpuName) + " vendor=" + std::to_string(g_hw.vendor) + " vram=" + std::to_string(g_hw.vramMB) +
        " ram=" + std::to_string(g_hw.ramMB) + " threads=" + std::to_string(g_hw.threads) + " screen=" +
        std::to_string(g_hw.scrW) + "x" + std::to_string(g_hw.scrH));
}

// ------------------------------------------------------------------ choices
struct Opt { std::wstring label; std::string value; bool enabled = true; };
struct Row { std::wstring label; std::vector<Opt> opts; int sel = 0; bool visible = true; };
enum RowId { R_FLUID, R_TIER, R_RES, R_FPS, R_FG, R_CONSOLE, R_VENDOR, R_NVPROF, R_SHORTCUT, R__N };
static Row g_rows[R__N];
static int g_recTier = 2;

static std::string Val(RowId r) {
    const Row& x = g_rows[r];
    return (x.sel >= 0 && x.sel < (int)x.opts.size()) ? x.opts[x.sel].value : "";
}
static int IndexOf(RowId r, const std::string& v) {
    for (size_t i = 0; i < g_rows[r].opts.size(); ++i) if (g_rows[r].opts[i].value == v) return (int)i;
    return -1;
}
static bool IsNvidiaRtx() { return Val(R_VENDOR) == "nvidia" && g_hw.rtxGen >= 20; }

static void ApplyTier(int t) {
    // cikis cozunurlugu: ekrandan buyuk olmasin
    static const char* resByTier[4] = {"1920x1080", "1920x1080", "2560x1440", "3840x2160"};
    std::string res = resByTier[t];
    auto fits = [](const std::string& r) {
        int w = atoi(r.c_str()), h = atoi(r.substr(r.find('x') + 1).c_str());
        return w <= g_hw.scrW && h <= g_hw.scrH;
    };
    const char* order[] = {"3840x2160", "3440x1440", "2560x1440", "1920x1080", "1280x720"};
    if (!fits(res)) for (auto o : order) if (fits(o) && (atoi(o) <= atoi(res.c_str()))) { res = o; break; }
    if (!fits(res)) res = "1280x720";
    if (t >= 2 && g_hw.scrW == 3440 && g_hw.scrH == 1440) res = "3440x1440";
    int ri = IndexOf(R_RES, res);
    g_rows[R_RES].sel = ri < 0 ? 1 : ri;
    int fm = (Val(R_FLUID) == "high") ? 1 : 0;
    g_fluidMode = fm;
    g_rec = kzsc::Recommend(g_scHw, fm);
    kzsf::Safe sf = kzsf::Profile(g_scHw);
    static const char* upMode[4] = {"performance", "balanced", "quality", "quality"};
    static const char* texBy[4] = {"1 level down", "full", "full", "full"};
    int simFps = g_rec.fps;
    std::string fgTarget = (Val(R_VENDOR) == "intel") ? "off"
                         : (Val(R_VENDOR) == "amd")   ? "off"
                         : (IsNvidiaRtx() ? g_rec.fg : "off");
    if (simFps != 30 && simFps != 40 && simFps != 60 && simFps != 120) {
        simFps = (simFps >= 85) ? 120 : (simFps >= 50) ? 60 : (simFps >= 35) ? 40 : 30;
    }
    (void)kzsc::SimulateCurrent(g_scHw, t, res, upMode[t], texBy[t], simFps, fgTarget, sf.rtLow);
    int fi = IndexOf(R_FPS, std::to_string(simFps));
    g_rows[R_FPS].sel = fi >= 0 ? fi : IndexOf(R_FPS, "60");
    int fgi = IndexOf(R_FG, fgTarget);
    if (fgi < 0 || !g_rows[R_FG].opts[fgi].enabled) fgi = IndexOf(R_FG, "off");
    g_rows[R_FG].sel = fgi >= 0 ? fgi : 0;
    g_rows[R_CONSOLE].sel = IndexOf(R_CONSOLE, (g_scHw.bottleneckClass == 0 || g_hw.vramMB < 11500) ? "series-s" : "series-x");
}
static void RefreshVendorDeps() {
    bool rtx = IsNvidiaRtx();
    bool amd = (Val(R_VENDOR) == "amd");
    for (auto& o : g_rows[R_FG].opts) o.enabled = rtx || o.value == "off" || (amd && o.value == "2x");
    if (!g_rows[R_FG].opts[g_rows[R_FG].sel].enabled) g_rows[R_FG].sel = IndexOf(R_FG, "off");
    g_rows[R_NVPROF].visible = (Val(R_VENDOR) == "nvidia");
}
static int RecommendTier() { return g_rec.tier; }
static void BuildRows() {
    g_rows[R_FLUID] = {L"Ak\u0131c\u0131l\u0131k Modu", {{L"Dengeli", "balanced"}, {L"Y\u00FCksek Ak\u0131c\u0131l\u0131k (\u00D6nerilen) \u2605", "high"}}, g_fluidMode};
    g_rows[R_TIER] = {L"Kalite Paketi", {{L"D\u00FC\u015F\u00FCk", "dusuk"}, {L"Orta", "orta"}, {L"Y\u00FCksek", "yuksek"}, {L"Ultra", "ultra"}}, 2};
    g_recTier = RecommendTier();
    g_rows[R_TIER].sel = g_recTier;
    g_rows[R_TIER].opts[g_recTier].label += L" \u2605";
    g_rows[R_RES] = {L"\u00C7\u00F6z\u00FCn\u00FCrl\u00FCk", {{L"1280x720", "1280x720"}, {L"1920x1080", "1920x1080"}, {L"2560x1440", "2560x1440"}, {L"3440x1440", "3440x1440"}, {L"3840x2160", "3840x2160"}}, 1};
    g_rows[R_FPS] = {L"FPS S\u0131n\u0131r\u0131", {{L"30", "30"}, {L"40", "40"}, {L"60", "60"}, {L"120", "120"}}, 2};
    g_rows[R_FG] = {L"Kare Olu\u015Fturma", {{L"Kapal\u0131", "off"}, {L"2X", "2x"}, {L"3X", "3x"}, {L"4X", "4x"}}, 1};
    g_rows[R_CONSOLE] = {L"Konsol Profili", {{L"Series S", "series-s"}, {L"Series X", "series-x"}}, 1};
    g_rows[R_VENDOR] = {L"Ekran Kart\u0131", {{L"NVIDIA", "nvidia"}, {L"AMD", "amd"}, {L"Intel", "intel"}}, 0};
    g_rows[R_VENDOR].sel = g_hw.vendor == 0x1002 ? 1 : g_hw.vendor == 0x8086 ? 2 : 0;
    g_rows[R_NVPROF] = {L"NVIDIA S\u00FCr\u00FCc\u00FC Ayar\u0131", {{L"Uygula (y\u00F6netici)", "1"}, {L"Atla", "0"}}, 0};
    g_rows[R_SHORTCUT] = {L"K\u0131sayollar", {{L"Masa\u00FCst\u00FC + Ba\u015Flat", "1"}, {L"Hay\u0131r", "0"}}, 0};
    RefreshVendorDeps();
    ApplyTier(g_recTier);
    for (auto& o : g_rows[R_RES].opts) {
        int w = atoi(o.value.c_str()), h = atoi(o.value.substr(o.value.find('x') + 1).c_str());
        o.enabled = (w <= g_hw.scrW && h <= g_hw.scrH) || w == 1280 || w == 1920;
    }
}

// ------------------------------------------------------------------ state
enum Page { P_WELCOME, P_FOLDERS, P_INSTALL, P_DONE, P_FAIL };
static Page g_page = P_WELCOME;
static HWND g_hwnd = nullptr;
static int g_W = 1200, g_H = 740;
static REAL g_s = 1.0f;
static std::wstring g_gameDir, g_installDir;
static bool g_existingInstall = false;
static Image* g_splash = nullptr;
static Image* g_heroBg = nullptr;
static Image* g_railArt = nullptr;
static Image* g_introArt = nullptr;
static std::wstring g_toast;
static ULONGLONG g_toastUntil = 0;
static float g_anim = 0;

struct Step { std::wstring name; int state = 0; std::wstring note; };  // 0 bekliyor, 1 calisiyor, 2 tamam, 3 uyari, 4 hata
static std::vector<Step> g_steps;
static CRITICAL_SECTION g_cs;
static std::wstring g_failMsg;
#define WM_KZ_STEP (WM_APP + 11)
#define WM_KZ_DONE (WM_APP + 12)

struct Hit { int id; RectF r; };
static std::vector<Hit> g_hits;
static int g_hover = 0, g_pressed = 0;
enum {
    H_CLOSE = 1, H_MIN, H_MAX, H_NEXT, H_BACK, H_START, H_PICK_GAME, H_AUTO_GAME, H_PICK_INSTALL, H_LAUNCH, H_OPEN_LOG, H_RETRY,
    H_LANG = 20, H_DISCORD = 21, H_TOG_SHORTCUT = 22, H_TOG_NVPROF = 23, H_LANG_BASE = 30,  // dil secici ve 8 dil (30..37)
    H_OPT_BASE = 100
};
static kzfx::AnimState g_animUi;
static bool g_introActive = true;
static ULONGLONG g_introStartTick = 0;
static constexpr ULONGLONG kIntroMs = 2400;
static void StartUiAnim(HWND h) { if (h) SetTimer(h, 2, 16, nullptr); }

static Bitmap* LoadBitmapFromResource(UINT resId) {
    HRSRC hr = FindResourceW(nullptr, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hr) return nullptr;
    DWORD sz = SizeofResource(nullptr, hr);
    HGLOBAL hg = LoadResource(nullptr, hr);
    if (!hg || sz == 0) return nullptr;
    const void* ptr = LockResource(hg);
    if (!ptr) return nullptr;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, sz);
    if (!hMem) return nullptr;
    void* dst = GlobalLock(hMem);
    if (!dst) { GlobalFree(hMem); return nullptr; }
    memcpy(dst, ptr, sz);
    GlobalUnlock(hMem);
    IStream* stm = nullptr;
    if (FAILED(CreateStreamOnHGlobal(hMem, TRUE, &stm))) { GlobalFree(hMem); return nullptr; }
    Image* img = Image::FromStream(stm);
    Bitmap* out = nullptr;
    if (img && img->GetLastStatus() == Ok) {
        UINT w = img->GetWidth(), h = img->GetHeight();
        out = new Bitmap(w, h, PixelFormat32bppPARGB);
        Graphics g(out);
        g.DrawImage(img, 0, 0, w, h);
    }
    delete img;
    stm->Release();
    return out;
}

static void ApplyWindowChrome(HWND hwnd) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        typedef HRESULT(WINAPI* FnDwmAttr)(HWND, DWORD, const void*, DWORD);
        auto pAttr = reinterpret_cast<FnDwmAttr>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (pAttr) {
            DWORD dark = 1;
            pAttr(hwnd, 20, &dark, sizeof(dark));
            DWORD roundPref = 2;
            pAttr(hwnd, 33, &roundPref, sizeof(roundPref));
            DWORD borderNone = 0xFFFFFFFEu;
            pAttr(hwnd, 34, &borderNone, sizeof(borderNone));
            DWORD capCol = 0x00160A0Du;
            pAttr(hwnd, 35, &capCol, sizeof(capCol));
        }
        FreeLibrary(dwm);
    }
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

// ------------------------------------------------------------------ dil
// Kurulum dili: varsayilan Windows dili (ya da varsayilan klasordeki onceki Kozmos kurulumunun dili).
// Kullanici secerse launcher (kozmos.ini [genel] dil=) ve Kozmos Menu (settings.ini language=) de bu dille kurulur.
static bool g_langOpen = false, g_langChosen = false;
static void SetSetupLang(int l, bool chosen) {
    kzl::SetLang(l);
    if (chosen) g_langChosen = true;
    if (g_hwnd) SetWindowTextW(g_hwnd, T(kAppTitle));
}
// "key=value" satirindan deger (bolumden bagimsiz, ilk eslesme)
static std::string IniValueAny(const std::string& t, const std::string& key) {
    size_t i = 0;
    while (i < t.size()) {
        size_t e = t.find('\n', i);
        std::string l = t.substr(i, e == std::string::npos ? std::string::npos : e - i);
        i = e == std::string::npos ? t.size() : e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
        size_t a = l.find_first_not_of(" \t");
        if (a == std::string::npos) continue;
        l = l.substr(a);
        size_t q = l.find('=');
        if (q == std::string::npos || l[0] == ';' || l[0] == '#' || l[0] == '[') continue;
        std::string k = l.substr(0, q);
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
        if (k == key) {
            std::string v = l.substr(q + 1);
            size_t b = v.find_first_not_of(" \t");
            return b == std::string::npos ? "" : v.substr(b);
        }
    }
    return "";
}
// INI'de [sec] icindeki key= satirini degistirir ya da ekler (sec bos: ilk bolumden onceki ust kisim).
// Satir sonlari ve diger satirlar oldugu gibi kalir.
static std::string IniSetKey(const std::string& t, const std::string& sec, const std::string& key, const std::string& val) {
    bool crlf = t.find("\r\n") != std::string::npos || t.empty();
    const char* nl = crlf ? "\r\n" : "\n";
    std::vector<std::string> ls;
    size_t i = 0;
    while (i < t.size()) {
        size_t e = t.find('\n', i);
        std::string l = t.substr(i, e == std::string::npos ? std::string::npos : e - i);
        if (!l.empty() && l.back() == '\r') l.pop_back();
        ls.push_back(l);
        i = e == std::string::npos ? t.size() : e + 1;
    }
    auto trimmed = [](std::string x) {
        size_t a = x.find_first_not_of(" \t");
        if (a == std::string::npos) return std::string();
        size_t b = x.find_last_not_of(" \t");
        return x.substr(a, b - a + 1);
    };
    bool in = sec.empty();
    int secLine = -1, insertAt = sec.empty() ? 0 : -1;
    for (size_t k = 0; k < ls.size(); ++k) {
        std::string l = trimmed(ls[k]);
        if (!l.empty() && l[0] == '[') {
            if (in && insertAt >= 0 && sec.empty()) { insertAt = (int)k; break; }
            in = (l == "[" + sec + "]");
            if (in) { secLine = (int)k; insertAt = (int)k + 1; }
            continue;
        }
        if (!in) continue;
        if (sec.empty()) insertAt = (int)k + 1;
        else if (!l.empty()) insertAt = (int)k + 1;
        size_t q = l.find('=');
        if (q == std::string::npos || l[0] == ';' || l[0] == '#') continue;
        if (trimmed(l.substr(0, q)) == key) {
            size_t pq = ls[k].find('=');
            bool spaced = pq > 0 && ls[k][pq - 1] == ' ';
            ls[k] = key + (spaced ? " = " : "=") + val;
            goto done;
        }
    }
    if (!sec.empty() && secLine < 0) {
        if (!ls.empty() && !trimmed(ls.back()).empty()) ls.push_back("");
        ls.push_back("[" + sec + "]");
        ls.push_back(key + "=" + val);
    } else {
        ls.insert(ls.begin() + std::min((size_t)std::max(insertAt, 0), ls.size()), key + "=" + val);
    }
done:
    std::string o;
    for (size_t k = 0; k < ls.size(); ++k) { o += ls[k]; if (k + 1 < ls.size()) o += nl; }
    if (!t.empty() && t.back() == '\n') o += nl;
    else if (t.empty()) o += nl;
    return o;
}
static void InitSetupLang() {
    int l = kzl::FromCode(IniValueAny(ReadTextFile(g_installDir + L"\\kozmos\\kozmos.ini"), "dil"));
    if (l < 0) l = kzl::L_TR;
    SetSetupLang(l, false);
}

static void Toast(const std::wstring& t) { g_toast = t; g_toastUntil = GetTickCount64() + 3500; }

static bool GameDirOk(const std::wstring& d) {
    return !d.empty() && (Exists(d + L"\\Foxhound.exe") || Exists(d + L"\\game_scarlett_master.exe"));
}

static void LoadSplash() {
    if (g_splash) { delete g_splash; g_splash = nullptr; }
    std::wstring sp = g_gameDir + L"\\xbs_splash.png";
    if (GameDirOk(g_gameDir) && Exists(sp)) {
        g_splash = Image::FromFile(sp.c_str());
        if (g_splash && g_splash->GetLastStatus() != Ok) { delete g_splash; g_splash = nullptr; }
    }
}

// Surucu koklerinde ve en fazla 2 alt seviyede Foxhound.exe / game_scarlett_master.exe ara (klasor adi bagimsiz)
static std::wstring AutoFindGame() {
    DWORD mask = GetLogicalDrives();
    auto scanDir = [&](const std::wstring& dir, int depth, auto& self) -> std::wstring {
        if (!IsDir(dir)) return L"";
        if (GameDirOk(dir)) return dir;
        if (depth <= 0) return L"";
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + (dir.back() == L'\\' ? L"*" : L"\\*")).c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return L"";
        std::wstring found;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
            if (!_wcsicmp(fd.cFileName, L"Windows") || !_wcsicmp(fd.cFileName, L"$Recycle.Bin") ||
                !_wcsicmp(fd.cFileName, L"System Volume Information") || !_wcsicmp(fd.cFileName, L"Recovery")) continue;
            std::wstring c = (dir.back() == L'\\' ? dir : dir + L"\\") + fd.cFileName;
            if (GameDirOk(c)) { found = c; break; }
            if (depth > 1) {
                found = self(c, depth - 1, self);
                if (!found.empty()) break;
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        return found;
    };
    for (int d = 2; d < 26; ++d) {
        if (!(mask & (1u << d))) continue;
        wchar_t root[4] = {wchar_t(L'A' + d), L':', L'\\', 0};
        UINT type = GetDriveTypeW(root);
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE) continue;
        std::vector<std::wstring> bases = {
            root,
            std::wstring(root) + L"Games",
            std::wstring(root) + L"Oyunlar",
            std::wstring(root) + L"XboxGames",
            std::wstring(root) + L"Program Files",
            std::wstring(root) + L"Program Files (x86)",
            std::wstring(root) + L"SteamLibrary\\steamapps\\common",
        };
        for (const auto& b : bases) {
            std::wstring res = scanDir(b, 2, scanDir);
            if (!res.empty()) return res;
        }
    }
    return L"";
}

static std::wstring PickFolder(const wchar_t* title, const std::wstring& start) {
    IFileOpenDialog* dlg = nullptr;
    std::wstring out;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dlg->SetTitle(title);
    if (!start.empty() && IsDir(start)) {
        IShellItem* si = nullptr;
        if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&si)))) { dlg->SetFolder(si); si->Release(); }
    }
    if (SUCCEEDED(dlg->Show(g_hwnd))) {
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

static std::wstring InstallProblem() {
    if (g_installDir.size() < 4) return T(L"Kurulum klas\x00F6r\x00FC se\x00E7ilmedi");
    if (GameDirOk(g_gameDir) && (PathInside(g_installDir, g_gameDir) || PathInside(g_gameDir, g_installDir)))
        return T(L"Kurulum klas\x00F6r\x00FC oyun klas\x00F6r\x00FCyle i\x00E7 i\x00E7" L"e olamaz");
    std::wstring probe = g_installDir;
    while (!probe.empty() && !IsDir(probe)) probe = Parent(probe);
    ULARGE_INTEGER freeB{};
    if (!probe.empty() && GetDiskFreeSpaceExW((probe + L"\\").c_str(), &freeB, nullptr, nullptr) &&
        freeB.QuadPart < 6ull * 1024 * 1024 * 1024)
        return T(L"Bu s\x00FCr\x00FC" L"c\x00FC" L"de en az 6 GB bo\x015F alan gerekli (shader \x00F6nbelle\x011Fi b\x00FCy\x00FCr)");
    return L"";
}

// ------------------------------------------------------------------ payload
static std::vector<int> VerParts(const std::string& v0) {
    std::string v = v0;
    if (!v.empty() && (v[0] == 'v' || v[0] == 'V')) v.erase(0, 1);
    std::vector<int> p; int cur = 0; bool any = false;
    for (char c : v) {
        if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); any = true; }
        else if (c == '.') { p.push_back(cur); cur = 0; any = false; }
        else break;
    }
    if (any || !p.empty()) p.push_back(cur);
    return p;
}
static int VerCmp(const std::string& a, const std::string& b) {
    auto x = VerParts(a), y = VerParts(b);
    for (size_t i = 0; i < std::max(x.size(), y.size()); i++) {
        int u = i < x.size() ? x[i] : 0, w = i < y.size() ? y[i] : 0;
        if (u != w) return u < w ? -1 : 1;
    }
    return 0;
}
// kozmos\state\kozmos-menu-installed.ini -> [kozmos_menu] version= ve kozmos_patch=
static std::string InstalledMenuVersion(int* outPatch = nullptr) {
    std::string t = ReadTextFile(g_installDir + L"\\kozmos\\state\\kozmos-menu-installed.ini");
    if (t.empty()) t = ReadTextFile(g_installDir + L"\\kozmos\\state\\kerosene-installed.ini");
    if (outPatch) {
        std::string p = IniValueAny(t, "kozmos_patch");
        *outPatch = p.empty() ? 0 : atoi(p.c_str());
    }
    size_t k = t.find("version=");
    while (k != std::string::npos && k > 0 && t[k - 1] != '\n') k = t.find("version=", k + 1);
    if (k == std::string::npos) return "";
    size_t e = t.find_first_of("\r\n", k);
    return t.substr(k + 8, e == std::string::npos ? std::string::npos : e - k - 8);
}
static bool g_menuExtracted = false;

static void DeleteDirTree(const std::wstring& d) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring p = d + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) DeleteDirTree(p);
            else { SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(p.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(d.c_str());
}

static bool ApplyExtractedFile(const std::string& rawRel, const std::wstring& srcPath, bool menuOk, bool& wipedShaders, std::wstring& err) {
    if (rawRel.find("..") != std::string::npos || rawRel.find(':') != std::string::npos) return true;
    std::string dest = rawRel;
    if (rawRel.compare(0, 3, "tr/") == 0) dest = "vodka/" + rawRel.substr(3);
    if (!wipedShaders && dest.compare(0, 21, "vodka/shader-replace/") == 0) {
        kzcln::WipeStaleShaders(g_installDir);
        wipedShaders = true;
    }
    std::wstring out = g_installDir + L"\\" + W(dest);
    for (auto& c : out) if (c == L'/') c = L'\\';
    bool menuFile = dest == "mods/KozmosMenu.asi" || dest == "mods/ViceHook.dll" || dest.compare(0, 16, "mods/KozmosMenu/") == 0;
    if (menuFile && !menuOk) return true;
    if (menuFile) g_menuExtracted = true;
    if (dest == "mods/KozmosDubDemo.asi" && Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf")) return true;
    bool userFile = (dest == "vodka/bindings.ini" || dest.find("kozmos/bindings/") == 0 ||
                     dest == "mods/ViceHook.ini" || dest == "mods/KozmosMenu/banner.png" ||
                     dest == "mods/KozmosCoop.ini" ||
                     dest == "mods/Florinida FR.ini" ||
                     dest == "mods/KozmosSpotify/config.ini" ||
                     dest.find("mods/KozmosSpotify/user/") == 0 ||
                     dest.find("mods/KozmosSpotify/cache/") == 0 ||
                     dest.find("mods/KozmosSpotify/CustomMusic/") == 0);
    if (userFile && Exists(out)) return true;
    if ((dest == "mods/KozmosCoop.asi" || dest == "mods/KozmosSpotify.asi") && !Exists(out) && Exists(out + L".off")) out += L".off";
    if (dest == "mods/Florinida FR.dll" && !Exists(out) && Exists(out + L".off")) out += L".off";
    MkDirs(Parent(out));
    if (!MoveFileExW(srcPath.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        err = std::wstring(T(L"Yaz\x0131lamad\x0131: ")) + out + T(L" (oyun ya da launcher a\x00E7\x0131k olabilir)");
        return false;
    }
    return true;
}

static bool WalkExtractedDir(const std::wstring& root, const std::string& relPrefix, bool menuOk, bool& wipedShaders, std::wstring& err) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    bool ok = true;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
        std::wstring p = root + L"\\" + fd.cFileName;
        std::string r = relPrefix.empty() ? U8(fd.cFileName) : (relPrefix + "/" + U8(fd.cFileName));
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!WalkExtractedDir(p, r, menuOk, wipedShaders, err)) { ok = false; break; }
        } else {
            if (!ApplyExtractedFile(r, p, menuOk, wipedShaders, err)) { ok = false; break; }
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ok;
}

static bool ExtractPayload(std::wstring& err) {
    // Kozmos Menu: daha yeni surum kuruluysa atla; ayni surumde kozmos_patch yukseldiyse guncelle
    int instPatch = 0;
    std::string instMenu = InstalledMenuVersion(&instPatch);
    int cmp = VerCmp(instMenu, kMenuVersion);
    bool menuOk = instMenu.empty() || cmp < 0 || (cmp == 0 && instPatch <= kMenuKozmosPatch);
    if (menuOk) {
        std::wstring oldAsi = g_installDir + L"\\mods\\Kerosene.asi";
        if (Exists(oldAsi)) DeleteFileW(oldAsi.c_str());
        std::wstring oldDir = g_installDir + L"\\mods\\Kerosene";
        std::wstring newDir = g_installDir + L"\\mods\\KozmosMenu";
        if (Exists(oldDir) && !Exists(newDir)) MoveFileW(oldDir.c_str(), newDir.c_str());
        DeleteFileW((newDir + L"\\update.bat").c_str());
        DeleteFileW((newDir + L"\\themes\\midnight_gold.ini").c_str());
        DeleteFileW((newDir + L"\\themes\\README.txt").c_str());
        DeleteFileW((g_installDir + L"\\kozmos\\state\\kerosene-installed.ini").c_str());
        DeleteFileW((g_installDir + L"\\kozmos\\tr\\kerosene-tr-ek.ini").c_str());
    }

    // 1) Birincil format: katmanli Solid BCJ_X86 + LZMA2 (.tar.xz, RCDATA 101)
    if (HRSRC rxz = FindResourceW(nullptr, MAKEINTRESOURCEW(101), RT_RCDATA)) {
        HGLOBAL g = LoadResource(nullptr, rxz);
        const void* data = LockResource(g);
        DWORD size = SizeofResource(nullptr, rxz);
        if (!data || !size) { err = T(L"Kurulum paketi bo\x015F"); return false; }
        wchar_t tmpBase[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmpBase);
        std::wstring stageRoot = std::wstring(tmpBase) + L"KozmosSetupStage_" + std::to_wstring(GetCurrentProcessId());
        std::wstring xzPath = stageRoot + L"\\payload.tar.xz";
        std::wstring stageDir = stageRoot + L"\\stage";
        DeleteDirTree(stageRoot);
        MkDirs(stageDir);
        if (!WriteBytes(xzPath, data, size)) {
            DeleteDirTree(stageRoot);
            err = T(L"Ge\x00E7ici kurulum dosyas\x0131 yaz\x0131lamad\x0131");
            return false;
        }
        wchar_t sysDir[MAX_PATH] = {};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        std::wstring tarExe = std::wstring(sysDir) + L"\\tar.exe";
        std::wstring cmd = L"\"" + tarExe + L"\" -xJf \"" + xzPath + L"\" -C \"" + stageDir + L"\"";
        DWORD code = RunHidden(cmd, stageRoot, 10 * 60 * 1000);
        if (code != 0) {
            DeleteDirTree(stageRoot);
            err = T(L"Kurulum ar\x015Fivi a\x00E7\x0131lamad\x0131 (kod ") + std::to_wstring(code) + L")";
            return false;
        }
        bool wipedShaders = false;
        bool ok = WalkExtractedDir(stageDir, "", menuOk, wipedShaders, err);
        DeleteDirTree(stageRoot);
        return ok;
    }

    // 2) Yedek format: DEFLATE payload.zip (RCDATA 100)
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(100), RT_RCDATA);
    if (!r) { err = T(L"Kurulum paketi bulunamad\x0131 (bozuk setup?)"); return false; }
    HGLOBAL g = LoadResource(nullptr, r);
    const void* data = LockResource(g);
    DWORD size = SizeofResource(nullptr, r);
    mz_zip_archive za{};
    if (!mz_zip_reader_init_mem(&za, data, size, 0)) { err = T(L"Kurulum paketi a\x00E7\x0131lamad\x0131"); return false; }
    bool ok = true;
    bool wipedShaders = false;
    mz_uint n = mz_zip_reader_get_num_files(&za);
    for (mz_uint i = 0; i < n && ok; ++i) {
        mz_zip_archive_file_stat fs;
        if (!mz_zip_reader_file_stat(&za, i, &fs) || mz_zip_reader_is_file_a_directory(&za, i)) continue;
        std::string name = fs.m_filename;
        if (name.find("..") != std::string::npos || name.find(':') != std::string::npos) continue;
        std::string dest = name;
        if (name.compare(0, 3, "tr/") == 0) dest = "vodka/" + name.substr(3);
        if (!wipedShaders && dest.compare(0, 21, "vodka/shader-replace/") == 0) {
            kzcln::WipeStaleShaders(g_installDir);
            wipedShaders = true;
        }
        std::wstring out = g_installDir + L"\\" + W(dest);
        for (auto& c : out) if (c == L'/') c = L'\\';
        bool menuFile = dest == "mods/KozmosMenu.asi" || dest == "mods/ViceHook.dll" || dest.compare(0, 16, "mods/KozmosMenu/") == 0;
        if (menuFile && !menuOk) continue;
        if (menuFile) g_menuExtracted = true;
        if (dest == "mods/KozmosDubDemo.asi" && Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf")) continue;
        bool userFile = (dest == "vodka/bindings.ini" || dest.find("kozmos/bindings/") == 0 ||
                         dest == "mods/ViceHook.ini" || dest == "mods/KozmosMenu/banner.png" ||
                         dest == "mods/KozmosCoop.ini" ||
                         dest == "mods/Florinida FR.ini" ||
                         dest == "mods/KozmosSpotify/config.ini" ||
                         dest.find("mods/KozmosSpotify/user/") == 0 ||
                         dest.find("mods/KozmosSpotify/cache/") == 0 ||
                         dest.find("mods/KozmosSpotify/CustomMusic/") == 0);
        if (userFile && Exists(out)) continue;
        if ((dest == "mods/KozmosCoop.asi" || dest == "mods/KozmosSpotify.asi") && !Exists(out) && Exists(out + L".off")) out += L".off";
        if (dest == "mods/Florinida FR.dll" && !Exists(out) && Exists(out + L".off")) out += L".off";
        size_t sz = 0;
        void* buf = mz_zip_reader_extract_to_heap(&za, i, &sz, 0);
        if (!buf) { err = std::wstring(T(L"Paketten \x00E7\x0131kar\x0131lamad\x0131: ")) + W(name); ok = false; break; }
        if (!WriteBytes(out, buf, sz)) {
            err = std::wstring(T(L"Yaz\x0131lamad\x0131: ")) + out + T(L" (oyun ya da launcher a\x00E7\x0131k olabilir)");
            ok = false;
        }
        mz_free(buf);
    }
    mz_zip_reader_end(&za);
    return ok;
}

// ------------------------------------------------------------------ config writers
static void WriteIfMissing(const std::wstring& p, const std::string& s) {
    if (!Exists(p)) WriteText(p, s);
}
static void WriteConfigs() {
    const std::wstring& d = g_installDir;
    int t = g_rows[R_TIER].sel;
    bool nv = Val(R_VENDOR) == "nvidia";
    bool rtx = IsNvidiaRtx();
    unsigned long long v = g_hw.vramMB;
    std::string up = rtx ? "dlss" : "xess";
    std::string fgen = rtx ? "dlss" : "xess";
    static const char* upMode[4] = {"performance", "balanced", "quality", "quality"};
    std::string tex = v < 4000 ? "2 levels down" : (v < 6000 || t == 0) ? "1 level down" : "full";
    std::string fg = Val(R_FG);
    bool hiFg = (fg == "3x" || fg == "4x");
    const kzsf::Safe safe = kzsf::Profile(g_scHw);  // donanima gore VRAM / RAM akis korumasi
    std::string sb = safe.stream;
    if (safe.texDown && tex == "full") tex = "1 level down";

    // kurulu Kozmos surumu (launcher > GUNCELLEME paket bilgisi ve sag alt etiket)
    MkDirs(d + L"\\kozmos\\state");
    WriteText(d + L"\\kozmos\\state\\kozmos-surum.txt", U8(KOZMOS_VERSION));
    DeleteFileW((d + L"\\kozmos\\state\\paket-son.txt").c_str());  // kurulum, onceki paketin geri alma kaydini gecersiz kilar
    // oyun klasoru (UTF-8 BOM, launch betigi ve launcher boyle okur)
    WriteText(d + L"\\game-dir.txt", "\xEF\xBB\xBF" + U8(g_gameDir) + "\r\n");

    WriteIfMissing(d + L"\\options.ini",
        "; Kozmos Setup tarafindan olusturuldu. launch-vodka.ps1 her acilista okur.\r\n"
        "; frame_rate: 30, 40 ya da 60. stream_budget: default ya da MB (VRAM dolarsa dusur).\r\n"
        "frame_rate = " + Val(R_FPS) + "\r\nstream_budget = " + sb + "\r\n");

    std::string ps1 =
        "# Kozmos Setup tarafindan donanima gore olusturuldu (" + U8(g_hw.gpuName) + ", " + std::to_string(v) + " MB VRAM).\r\n"
        "# Grafik ayarlarini Kozmos -> AYARLAR ekranindan degistirmen onerilir.\r\n"
        "$env:LARP_MOUSE_CAMERA = 'direct'\r\n"
        "$env:LARP_VEHICLE_AUTO_CENTER = '0'\r\n"
        "$env:LARP_KEYBOARD_DRIVING = '1'\r\n"
        "$env:LARP_CONTROLS = 'mnk'\r\n"
        "$env:LARP_PROMPTS = 'keys'\r\n"
        "$env:LARP_MAP_MOUSE = '1'\r\n";
    if (nv) ps1 += "$env:LARP_DLSS_PRESET = 'K'\r\n";
    WriteIfMissing(d + L"\\user.ps1", ps1);

    static const char* tierName[4] = {"dusuk", "orta", "yuksek", "ultra"};
    std::string fx = hiFg ? "0" : (t >= 2 ? "1" : "0");
    std::string langCode = kzl::kCodes[kzl::g_lang];
    bool wantTr = (kzl::g_lang == kzl::L_TR);
    bool fullArchive = Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf");
    std::string dubModVal = fullArchive ? "full" : "demo";
    std::wstring kozIniP = d + L"\\kozmos\\kozmos.ini";
    if (Exists(kozIniP)) {
        std::string oldIni = ReadTextFile(kozIniP);
        if (!fullArchive && IniValueAny(oldIni, "dublaj_mod") == "full") dubModVal = "full";
        if (g_langChosen || IniValueAny(oldIni, "dil").empty()) oldIni = IniSetKey(oldIni, "genel", "dil", langCode);
        oldIni = IniSetKey(oldIni, "genel", "discord_url", kDefaultDiscordUrl);  // eski baglanti her zaman guncellenir
        oldIni = IniSetKey(oldIni, "ses", "altyazi", "auto");
        oldIni = IniSetKey(oldIni, "ses", "dublaj", "auto");
        oldIni = IniSetKey(oldIni, "ses", "dublaj_mod", dubModVal);
        if (IniValueAny(oldIni, "shader_hazirlik").empty()) oldIni = IniSetKey(oldIni, "motor", "shader_hazirlik", safe.prepare);
        WriteText(kozIniP, oldIni);
    } else {
        WriteText(kozIniP,
            "; Kozmos launcher ayarlari (Kozmos.exe -> AYARLAR yazar, launch-vodka.ps1 okur)\r\n"
            "[genel]\r\ndil=" + langCode + "\r\ndiscord_url=" + std::string(kDefaultDiscordUrl) + "\r\nayar_tusu=f12\r\n\r\n"
            "[ses]\r\naltyazi=auto\r\ndublaj=auto\r\ndublaj_mod=" + dubModVal + "\r\nui_ses=1\r\n\r\n"
            "[grafik]\r\nbasit_profil=otomatik\r\nkalite=" + std::string(tierName[t]) + "\r\ncozunurluk=" + Val(R_RES) + "\r\nekran=borderless\r\n"
            "alan_derinligi=" + fx + "\r\nisi_pusu=" + fx + "\r\nvinyet=0\r\n"
            "\r\n[baslat]\r\nkonsol=" + Val(R_CONSOLE) + "\r\nintro=1\r\n"
            "\r\n[kontrol]\r\ntus_profili=kozmos-ozel\r\n"
            "\r\n[amd]\r\namd_guvenli_baslangic=1\r\namd_glass_prepass=0\r\namd_alias_share=auto\r\namd_kills_go_on=rdna-exclusions\r\n"
            "\r\n[motor]\r\n; shader hazirligi: full (oyun icinde derleme takilmasi olmaz), balanced, fast\r\n"
            "shader_hazirlik=" + std::string(safe.prepare) + "\r\n\r\n"
            "[performans]\r\nperformans_profili = varsayilan\r\nkozmos_olcum = 0\r\n");
    }
    // tr_yama.ini altyazi senkronu (secilen dil Turkce ise otomatik etkin)
    {
        std::wstring trIniP = d + L"\\vodka\\tr_yama\\tr_yama.ini";
        if (Exists(trIniP)) {
            std::string trTxt = IniSetKey(ReadTextFile(trIniP), "tr_yama", "enabled", wantTr ? "1" : "0");
            WriteText(trIniP, trTxt);
        }
        std::wstring rpfOn = d + L"\\mods\\KozmosRpfMods.dll", rpfOff = d + L"\\mods\\KozmosRpfMods.dll.off";
        if (!wantTr && Exists(rpfOn)) MoveFileExW(rpfOn.c_str(), rpfOff.c_str(), MOVEFILE_REPLACE_EXISTING);
        else if (wantTr && Exists(rpfOff) && !Exists(rpfOn)) MoveFileExW(rpfOff.c_str(), rpfOn.c_str(), MOVEFILE_REPLACE_EXISTING);
    }

    WriteIfMissing(d + L"\\kozmos\\updater.ini",
        "; KozmosUpdater ayarlari\r\n[updater]\r\n"
        "; stable = sadece Kozmos ekibinin test edip onayladigi cekirdek surumu gelir\r\n"
        "channel=stable\r\nmanifest_url=\r\nauto_update=1\r\ncheck_interval_hours=6\r\nkeep_rollbacks=2\r\n"
        "\r\n[vodka]\r\nrepo=skuza-oss/vodka\r\nasset=vodka-win64.zip\r\n");

    // Kozmos Menu: kurulu surum kaydi ve varsayilan ayarlar (Turkce, Kozmos temasi, kar)
    if (g_menuExtracted) {
        DeleteFileW((d + L"\\kozmos\\state\\kerosene-installed.ini").c_str());
        WriteText(d + L"\\kozmos\\state\\kozmos-menu-installed.ini",
                  "[kozmos_menu]\r\nversion=" + std::string(kMenuVersion) + "\r\nzip_sha256=" + kMenuZipSha +
                  "\r\nkozmos_patch=" + std::to_string(kMenuKozmosPatch) + "\r\nkaynak=setup\r\n");
    }
    if (Exists(d + L"\\mods\\KozmosMenu\\settings.ini")) {
        std::string ms = ReadTextFile(d + L"\\mods\\KozmosMenu\\settings.ini");
        if (g_langChosen || IniValueAny(ms, "language").empty()) ms = IniSetKey(ms, "", "language", langCode);
        ms = IniSetKey(ms, "", "theme_file", "kozmos.ini");
        ms = IniSetKey(ms, "", "menu_key", "F4");
        ms = IniSetKey(ms, "", "noclip_key", "F1");
        ms = IniSetKey(ms, "", "ghost_key", "F11");
        ms = IniSetKey(ms, "", "clean_key", "none");
        ms = IniSetKey(ms, "", "first_person_key", "none");
        ms = IniSetKey(ms, "", "show_logo", "1");
        ms = IniSetKey(ms, "", "update_check", "0");
        WriteText(d + L"\\mods\\KozmosMenu\\settings.ini", ms);
    } else {
        WriteText(d + L"\\mods\\KozmosMenu\\settings.ini",
            "# Kozmos Menu ayarlari: menu kendisi yazar; oyun kapaliyken duzenlenebilir\r\n"
            "language=" + langCode + "\r\ntheme_file=kozmos.ini\r\nmenu_key=F4\r\nnoclip_key=F1\r\nghost_key=F11\r\nclean_key=none\r\nholiday_2026=1\r\nsnow2=1\r\nshow_logo=1\r\nupdate_check=0\r\nfirst_person_key=none\r\n");
    }

    // Kozmos Spotify: game_dir ve dil senkronu (kullanici hotkey / phone konumu korunur)
    {
        std::wstring spDir = d + L"\\mods\\KozmosSpotify";
        std::wstring spIni = spDir + L"\\config.ini";
        MkDirs(spDir);
        MkDirs(spDir + L"\\user");
        MkDirs(spDir + L"\\cache");
        MkDirs(spDir + L"\\CustomMusic");
        if (Exists(spIni)) {
            std::string sc = IniSetKey(ReadTextFile(spIni), "", "game_dir", U8(g_gameDir));
            if (g_langChosen || IniValueAny(sc, "language").empty()) sc = IniSetKey(sc, "", "language", langCode);
            WriteText(spIni, sc);
        } else {
            WriteText(spIni,
                "# Kozmos Spotify ayarlari\r\n"
                "game_dir=" + U8(g_gameDir) + "\r\n"
                "hotkey=Home\r\n"
                "language=" + langCode + "\r\n"
                "auto_resume=1\r\n"
                "auto_resume_radio=1\r\n"
                "phone_x=0\r\n"
                "phone_y=0\r\n"
                "phone_scale=1.000\r\n");
        }
    }

    // VODKA grafik ayarlari (F10 menusu ve KozmosSettings.h kTier[] ile birebir ayni 29 anahtarli Series X dengeli tablo)
    static const char* qk[29] = {
        "directional_shadow_quality", "local_shadow_quality", "global_illumination_quality",
        "lighting_quality", "mirror_quality", "particle_quality", "reflection_quality",
        "subsurface_scatter_quality", "pom_quality", "shadow_alpha_shadow_quality",
        "shadow_soft_shadows", "tessellation", "tree_quality", "imposter_quality",
        "volumetrics_quality", "volumetrics_lighting_quality", "water_quality",
        "water_lighting_quality", "decal_quality", "timecycle_quality", "bvh_quality",
        "rt_directional_shadows", "rt_local_shadows", "rt_dynamic_shadows",
        "directional_screen_space_shadow_quality", "world_height_shadow_quality",
        "grass_lod", "lod_scale", "vehicle_hd_count"};
    static const char* q2[4][29] = {
        {"low", "low", "low", "low", "low", "low", "low", "low", "low", "low",
         "medium", "low", "low", "low", "low", "low", "low", "medium", "low", "low",
         "low", "low", "low", "off", "0", "0", "0.5", "0.65", "2"},
        {"medium", "medium", "medium", "medium", "medium", "medium", "low", "medium", "medium", "medium",
         "medium", "medium", "medium", "medium", "medium", "medium", "medium", "medium", "medium", "medium",
         "low", "low", "low", "off", "0", "0", "0.85", "0.85", "3"},
        {"high", "high", "medium", "medium", "high", "medium", "low", "medium", "medium", "medium",
         "high", "high", "medium", "medium", "medium", "medium", "high", "high", "high", "medium",
         "medium", "low", "low", "off", "0", "0", "1", "1", "4"},
        {"high", "high", "high", "high", "high", "medium", "medium", "high", "medium", "high",
         "high", "high", "medium", "high", "high", "medium", "high", "high", "high", "high",
         "medium", "medium", "medium", "off", "0", "0", "1", "1", "4"}};
    std::string s =
        "; Kozmos Setup tarafindan donanima gore olusturuldu. Oyunda F10 ile ya da Kozmos -> AYARLAR ile degistirebilirsin.\r\n"
        "[picture]\r\ndisplay_mode = borderless\r\nframe_rate = " + Val(R_FPS) + "\r\n"
        "upscaler = " + up + "\r\nupscaler_mode = " + upMode[t] + "\r\nupscaler_sharpening = off\r\nupscaler_sharpener = rcas\r\n"
        "frame_generation = " + fg + "\r\nframe_generator = " + fgen + "\r\n"
        + std::string(nv ? "reflex = boost\r\n" : "")
        + std::string((safe.amd || !safe.allowNeural) ? "neural_rendering = off\r\n" : "")
        + "frame_warp = off\r\nrain_fix = off\r\ntexture_detail = " + tex + "\r\nmotion_blur = off\r\n"
        "\r\n[untested]\r\nvrs_enabled = off\r\n";
    for (int i = 0; i < 29; ++i) {
        const char* qv = q2[t][i];
        if (safe.rtLow && !strcmp(qk[i], "rt_dynamic_shadows")) qv = "off";
        else if (safe.rtLow && kzsf::IsRtKey(qk[i])) qv = "low";
        else if ((safe.amd || safe.lowVram) && !strcmp(qk[i], "tree_quality")) qv = "medium";
        s += std::string(qk[i]) + " = " + qv + "\r\n";
    }
    WriteIfMissing(d + L"\\data\\7952987A\\settings.ini", s);

    // tus duzeni: varsayilan Kozmos Ozel (yoksa GTA V Klasik); eski stok VODKA (AutoPadLayout = 1) varsa Kozmos Ozel'e gecir
    std::wstring bindPath = d + L"\\vodka\\bindings.ini";
    bool replaceStockBind = false;
    if (Exists(bindPath)) {
        std::string curBind = ReadTextFile(bindPath);
        if (curBind.find("AutoPadLayout = 1") != std::string::npos &&
            curBind.find("Kozmos Ozel") == std::string::npos) {
            CopyFileW(bindPath.c_str(), (bindPath + L".onceki.bak").c_str(), TRUE);
            replaceStockBind = true;
        }
    }
    if (!Exists(bindPath) || replaceStockBind) {
        if (Exists(d + L"\\kozmos\\bindings\\kozmos-ozel.ini"))
            CopyFileW((d + L"\\kozmos\\bindings\\kozmos-ozel.ini").c_str(), bindPath.c_str(), FALSE);
        else if (Exists(d + L"\\kozmos\\bindings\\gta5-klasik.ini"))
            CopyFileW((d + L"\\kozmos\\bindings\\gta5-klasik.ini").c_str(), bindPath.c_str(), FALSE);
    }
    MkDirs(d + L"\\mods");
    MkDirs(d + L"\\data\\7952987A\\saves");
    MkDirs(d + L"\\kozmos\\state");
    {
        std::wstring mtIni = d + L"\\kozmos\\state\\mod-toggles.ini";
        std::wstring polisMig = d + L"\\kozmos\\state\\polis-opsiyon-v113.ok";
        if (!Exists(mtIni)) {
            WriteText(mtIni, "[Mods]\r\npolice=0\r\nvehicles=0\r\ndublaj=1\r\naltyazi=1\r\nmenu=1\r\nspotify=1\r\ncoop=1\r\nkeys=1\r\n");
        } else if (!Exists(polisMig)) {
            WritePrivateProfileStringW(L"Mods", L"police", L"0", mtIni.c_str());
            WritePrivateProfileStringW(L"Mods", L"vehicles", L"0", mtIni.c_str());
        }
        WriteIfMissing(polisMig, "ok\r\n");
        WriteIfMissing(d + L"\\kozmos\\state\\fg-clean-v113.ok", "ok\r\n");
    }

    // MFG-Unlocker Backspace overlay kalici olarak devre disi (ToggleKey=254)
    if (IsDir(d + L"\\vodka\\mfg")) {
        std::wstring mfgIni = d + L"\\vodka\\mfg\\RTX40MFG-UI.ini";
        if (Exists(mfgIni)) {
            std::string mi = IniSetKey(ReadTextFile(mfgIni), "", "ToggleKey", "254");
            WriteText(mfgIni, mi);
        } else {
            WriteText(mfgIni, "ToggleKey=254\r\n");
        }
    }
    kzcln::SyncStagedPolisMod(d);
}

static void PatchMfgUnlockerNoBackspace(const std::wstring& mfgPath) {
    HANDLE h = CreateFileW(mfgPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz < 0x62C000u || sz > 32u * 1024u * 1024u) {
        CloseHandle(h);
        return;
    }
    std::vector<unsigned char> buf(sz);
    DWORD rd = 0;
    if (!ReadFile(h, buf.data(), sz, &rd, nullptr) || rd != sz) {
        CloseHandle(h);
        return;
    }
    bool dirty = false;
    // Site 1: file_off 0x62bf60 (g_ToggleKey): 08 00 00 00 -> FE 00 00 00
    const unsigned char s1Old[4] = {0x08, 0x00, 0x00, 0x00};
    const unsigned char s1New[4] = {0xFE, 0x00, 0x00, 0x00};
    // Site 2: file_off 0x115cc4 (mov r8d, 8): 41 B8 08 00 00 00 -> 41 B8 FE 00 00 00
    const unsigned char s2Old[6] = {0x41, 0xB8, 0x08, 0x00, 0x00, 0x00};
    const unsigned char s2New[6] = {0x41, 0xB8, 0xFE, 0x00, 0x00, 0x00};
    // Site 3: file_off 0x115d0c (mov [rip+...], edx): 89 15 4E 6C 51 00 -> 90 x6
    const unsigned char s3Old[6] = {0x89, 0x15, 0x4E, 0x6C, 0x51, 0x00};
    const unsigned char s3New[6] = {0x90, 0x90, 0x90, 0x90, 0x90, 0x90};
    if (memcmp(buf.data() + 0x62BF60, s1Old, 4) == 0 &&
        memcmp(buf.data() + 0x115CC4, s2Old, 6) == 0 &&
        memcmp(buf.data() + 0x115D0C, s3Old, 6) == 0) {
        memcpy(buf.data() + 0x62BF60, s1New, 4);
        memcpy(buf.data() + 0x115CC4, s2New, 6);
        memcpy(buf.data() + 0x115D0C, s3New, 6);
        dirty = true;
    }
    if (dirty) {
        SetFilePointer(h, 0, nullptr, FILE_BEGIN);
        DWORD wr = 0;
        WriteFile(h, buf.data(), sz, &wr, nullptr);
        Log("MFGUnlocker.dll Backspace overlay disabled (0xFE patch)");
    }
    CloseHandle(h);
}

static bool MakeShortcut(const std::wstring& lnk, const std::wstring& target, const std::wstring& icon, const std::wstring& cwd) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) return false;
    sl->SetPath(target.c_str());
    sl->SetWorkingDirectory(cwd.c_str());
    sl->SetIconLocation(icon.c_str(), 0);
    sl->SetDescription(L"Grand Theft Auto VI \x2022 Kozmos");
    IPersistFile* pf = nullptr;
    bool ok = false;
    if (SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))) {
        MkDirs(Parent(lnk));
        ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE));
        pf->Release();
    }
    sl->Release();
    return ok;
}
static std::wstring KnownFolder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring r;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) { r = p; CoTaskMemFree(p); }
    return r;
}

// ------------------------------------------------------------------ install worker
static void SetStep(int i, int st, const std::wstring& note = L"") {
    EnterCriticalSection(&g_cs);
    if (i >= 0 && i < (int)g_steps.size()) { g_steps[i].state = st; if (!note.empty()) g_steps[i].note = note; }
    LeaveCriticalSection(&g_cs);
    PostMessageW(g_hwnd, WM_KZ_STEP, 0, 0);
}
static DWORD WINAPI InstallThread(LPVOID) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const std::wstring& d = g_installDir;
    bool ok = true;
    std::wstring err;
    Log("=== Kurulum basladi: " + U8(d) + " oyun=" + U8(g_gameDir) + " vendor=" + Val(R_VENDOR) + " tier=" + std::to_string(g_rows[R_TIER].sel));

    SetStep(0, 1);
    MkDirs(d);
    if (!ExtractPayload(err)) { SetStep(0, 4, err); ok = false; }
    else SetStep(0, 2, g_menuExtracted ? std::wstring(T(L"Kozmos Men\u00FC dahil: oyunda F4 ile a\u00E7\u0131l\u0131r"))
                                       : std::wstring(T(L"Kozmos Men\x00FC'n\x00FCn daha yeni s\x00FCr\x00FCm\x00FC zaten kurulu, korundu")));

    if (ok) {
        SetStep(1, 1);
        // Kozmos Cekirdek pakette gelir: internetten indirilmez, Turkcesi yerlesiktir.
        bool core = Exists(d + L"\\vodka\\vodka.exe") && Exists(d + L"\\vodka\\kozmos-cekirdek.txt");
        if (core) {
            DeleteFileW((d + L"\\vodka\\vodka-launcher.exe").c_str());  // cekirdegin kendi launcher'i kullanilmaz
            DeleteFileW((d + L"\\vodka\\vodka.exe.tr.json").c_str());   // eski Turkce yama kaydi
            kzcln::CleanConflicts(d);
            SetStep(1, 2, T(L"Kozmos \x00C7" L"ekirdek v") + W(kVodkaVersion) + T(L" kuruldu"));
        } else {
            ok = false;
            err = T(L"Kozmos \x00C7" L"ekirdek dosyalar\x0131 kurulamad\x0131 (oyun a\x00E7\x0131k olabilir, kapat\x0131p tekrar dene)");
            SetStep(1, 4, err);
        }
    }
    if (ok) {
        SetStep(2, 1);
        std::wstring comps;
        std::string v = Val(R_VENDOR);
        if (v == "nvidia" && g_hw.rtxGen >= 50) {
            // RTX 50 serisi yerel MFG destekler; MFGUnlocker gereksizdir.
            comps = L"D3D12,DLSS,DLSSLATEWARP,Streamline,FSR,XeSS,SDL3";
        } else if (v == "nvidia" && g_hw.rtxGen >= 20) {
            // RTX 20/30/40 kare olusturma: MFG-Unlocker (cekirdek onerisi). DLSSINT8 onunla cakisir, kurulmaz.
            comps = L"D3D12,DLSS,DLSSLATEWARP,Streamline,MFG,FSR,XeSS,SDL3";
        } else if (v == "amd" || v == "intel") comps = L"D3D12,FSR,XeSS,SDL3";
        else comps = L"D3D12,FSR,XeSS,SDL3";
        std::wstring ps = L"\"" + KnownFolder(FOLDERID_System) + L"\\WindowsPowerShell\\v1.0\\powershell.exe\"";
        DWORD c = RunHidden(ps + L" -NoProfile -ExecutionPolicy Bypass -File \"" + d + L"\\vodka\\scripts\\get-runtimes.ps1\" -Destination \"" +
                            d + L"\\vodka\" -Components " + comps, d, 30 * 60 * 1000);
        if (c == 0) {
            std::wstring mfgDll = d + L"\\vodka\\mfg\\MFGUnlocker.dll";
            if (Exists(mfgDll)) PatchMfgUnlockerNoBackspace(mfgDll);
            SetStep(2, 2, comps);
        }
        else { ok = false; err = T(L"DLSS / FSR dosyalar\x0131 indirilemedi (log'a bak)"); SetStep(2, 4, err); }
    }
    if (ok) {
        SetStep(3, 1);
        WriteConfigs();
        SetStep(3, 2);
    }
    if (ok) {
        SetStep(4, 1);
        bool fullArchive = Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf");
        std::wstring rpfOn = d + L"\\mods\\KozmosRpfMods.dll", rpfOff = d + L"\\mods\\KozmosRpfMods.dll.off";
        std::wstring demoOutRpf = d + L"\\kozmos\\rpf\\pack\\story000\\story000.rpf";
        std::wstring vicerpf = d + L"\\kozmos\\tools\\vicerpf.exe";
        std::wstring namesDemo = d + L"\\kozmos\\tools\\names_demo.txt";
        std::wstring demoSrc = d + L"\\kozmos\\dublaj_demo";
        std::wstring demoVerFile = demoSrc + L"\\demo-version.txt";
        std::wstring demoStateFile = d + L"\\kozmos\\state\\dublaj-demo-built.txt";
        auto trimAscii = [](std::string s) {
            while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
            size_t i = 0; while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
            return s.substr(i);
        };
        std::string wantDemoVer = Exists(demoVerFile) ? trimAscii(ReadTextFile(demoVerFile)) : "";
        std::string haveDemoVer = Exists(demoStateFile) ? trimAscii(ReadTextFile(demoStateFile)) : "";
        bool demoUpToDate = Exists(demoOutRpf) && (wantDemoVer.empty() || haveDemoVer == wantDemoVer);
        if (kzl::g_lang != kzl::L_TR) {
            if (Exists(rpfOn)) MoveFileExW(rpfOn.c_str(), rpfOff.c_str(), MOVEFILE_REPLACE_EXISTING);
            SetStep(4, 2, T(L"Atland\u0131 (se\u00E7ilen dil T\u00FCrk\u00E7e de\u011Fil)"));
        } else if (fullArchive) {
            SetStep(4, 2, T(L"Mevcut tam T\u00FCrk\u00E7e dublaj ar\u015Fivi korundu"));
        } else if (demoUpToDate) {
            WriteText(d + L"\\mods\\KozmosRpfMods.ini", "game_dir=" + U8(g_gameDir) + "\r\nrpf_dir=" + U8(d + L"\\kozmos\\rpf") + "\r\n");
            if (Exists(rpfOff) && !Exists(rpfOn)) MoveFileExW(rpfOff.c_str(), rpfOn.c_str(), MOVEFILE_REPLACE_EXISTING);
            SetStep(4, 2, T(L"T\u00FCrk\u00E7e dublaj haz\u0131r (\u00E7at\u0131 & telefon sahnesine kadar)"));
        } else if (Exists(vicerpf) && IsDir(demoSrc)) {
            std::wstring probe = d;
            while (!probe.empty() && !IsDir(probe)) probe = Parent(probe);
            ULARGE_INTEGER freeB{};
            bool enoughSpace = !probe.empty() && GetDiskFreeSpaceExW((probe + L"\\").c_str(), &freeB, nullptr, nullptr) &&
                               freeB.QuadPart >= 22ull * 1024 * 1024 * 1024;
            if (!enoughSpace) {
                if (Exists(rpfOn)) MoveFileExW(rpfOn.c_str(), rpfOff.c_str(), MOVEFILE_REPLACE_EXISTING);
                SetStep(4, 3, T(L"Yetersiz disk alan\u0131 (dublaj i\u00E7in ~22 GB gerekir); T\u00FCrk\u00E7e altyaz\u0131 etkin"));
            } else {
                MkDirs(d + L"\\kozmos\\rpf");
                WriteText(d + L"\\mods\\KozmosRpfMods.ini", "game_dir=" + U8(g_gameDir) + "\r\nrpf_dir=" + U8(d + L"\\kozmos\\rpf") + "\r\n");
                if (Exists(rpfOff) && !Exists(rpfOn)) MoveFileExW(rpfOff.c_str(), rpfOn.c_str(), MOVEFILE_REPLACE_EXISTING);
                std::wstring cmd = L"\"" + vicerpf + L"\" mod pack --names \"" + namesDemo + L"\" -o \"" +
                                    d + L"\\kozmos\\rpf\" \"" + g_gameDir + L"\" \"" + demoSrc + L"\"";
                DWORD c = RunHidden(cmd, d, 20 * 60 * 1000);
                if (c == 0 && Exists(demoOutRpf)) {
                    if (!wantDemoVer.empty()) WriteText(demoStateFile, wantDemoVer + "\r\n");
                    SetStep(4, 2, T(L"T\u00FCrk\u00E7e dublaj haz\u0131r (\u00E7at\u0131 & telefon sahnesine kadar)"));
                } else {
                    if (Exists(rpfOn)) MoveFileExW(rpfOn.c_str(), rpfOff.c_str(), MOVEFILE_REPLACE_EXISTING);
                    SetStep(4, 3, T(L"Dublaj paketlenemedi (log'a bak); T\u00FCrk\u00E7e altyaz\u0131 etkin"));
                }
            }
        } else {
            SetStep(4, 3, T(L"Dublaj paketi bulunamad\u0131; T\u00FCrk\u00E7e altyaz\u0131 etkin"));
        }
    }
    if (ok) {
        // Eski hikaye kayitlari: bilgisayardaki diger GTA VI kayitlari profil olarak eklenir (kaynaklar yalnizca okunur)
        SetStep(5, 1);
        std::wstring dataDir = d + L"\\data\\7952987A", koz = dataDir + L"\\kozmos-saves", live = dataDir + L"\\saves";
        MkDirs(koz);
        std::vector<kzs::Found> fs = kzs::Scan(d, g_gameDir);
        kzs::MarkKnown(fs, koz, live);
        int added = 0;
        std::wstring newest;
        ULONGLONG newestT = 0;
        for (auto& f : fs) {
            if (f.known || f.kind == kzs::K_TRASH) continue;  // silinen profiller kurulumda geri getirilmez
            std::wstring nm = kzs::UniqueName(koz, kzs::ProfileNameFor(f));
            if (kzs::Import(f, dataDir, koz, nm)) {
                added++;
                Log("Hikaye kaydi eklendi: " + U8(nm) + " <- " + U8(f.dir));
                if (f.lastWrite > newestT) { newestT = f.lastWrite; newest = nm; }
            } else {
                Log("Hikaye kaydi eklenemedi: " + U8(f.dir));
            }
        }
        // hic profil yoksa bos bir "Ana Hikaye" hazir gelsin
        bool anyProfile = false;
        for (auto& p : kzs::SubDirs(koz)) if (!p.empty() && p[0] != L'_') anyProfile = true;
        if (!anyProfile) MkDirs(koz + L"\\Ana Hikaye");
        // Hazir %100 hikaye: herkese bir kez "Yuzde 100 Hikaye" profili olarak eklenir. Silinirse kurulum yeniden
        // eklemez (kozmos\state\yuzde100.txt); launcher'da YENI HIKAYE -> %100 HIKAYE ile yeniden olusturulabilir.
        {
            std::wstring b100 = d + L"\\kozmos\\hazir-hikayeler\\yuzde-100", mark = d + L"\\kozmos\\state\\yuzde100.txt";
            kzs::Found f100;
            if (!Exists(mark) && kzs::StoryInfo(b100, f100.slots, f100.lastWrite, f100.fp)) {
                f100.dir = b100;
                f100.kind = kzs::K_PICKED;
                bool have = false;
                for (auto& p : kzs::SubDirs(koz)) {
                    int sl; ULONGLONG t; uint64_t fp;
                    if (kzs::StoryInfo(koz + L"\\" + p, sl, t, fp) && fp == f100.fp) have = true;
                }
                std::wstring nm = kzs::UniqueName(koz, T(L"Y\x00FCzde 100 Hik\x00E2ye"));
                if (have || kzs::Import(f100, dataDir, koz, nm)) {
                    WriteText(mark, have ? "zaten vardi\r\n" : "eklendi: " + U8(nm) + "\r\n");
                    Log(have ? "Yuzde 100 hikaye zaten profillerde" : "Yuzde 100 hikaye eklendi: " + U8(nm));
                }
            }
        }
        // ilk kurulum: en yeni bulunan eski hikaye aktif olur, oyun kaldigi yerden devam eder; eski kayit yoksa
        // bos "Ana Hikaye" aktif olur (yeni oyuncu 1. gorevden baslar, %100 hikaye istege bagli)
        if (!Exists(koz + L"\\_active.txt") && !kzs::HasStory(live)) {
            if (!newest.empty()) {
                MkDirs(live);
                if (kzs::CopyTree(koz + L"\\" + newest, live)) WriteText(koz + L"\\_active.txt", U8(newest));
            } else if (IsDir(koz + L"\\Ana Hikaye")) {
                WriteText(koz + L"\\_active.txt", "Ana Hikaye");
            }
        }
        wchar_t nb[200] = {};
        if (added) swprintf(nb, 200, T(L"%d hik\x00E2ye kayd\x0131 bulundu, profil olarak eklendi"), added);
        SetStep(5, 2, added ? std::wstring(nb) : std::wstring(T(L"Ba\x015Fka hik\x00E2ye kayd\x0131 bulunamad\x0131.")));
    }
    if (ok) {
        if (Val(R_VENDOR) == "nvidia" && Val(R_NVPROF) == "1") {
            SetStep(6, 1);
            SHELLEXECUTEINFOW se{sizeof(se)};
            se.fMask = SEE_MASK_NOCLOSEPROCESS;
            se.hwnd = g_hwnd;
            se.lpVerb = L"runas";
            std::wstring exe = d + L"\\vodka\\vodka.exe";
            se.lpFile = exe.c_str();
            se.lpParameters = L"nvprofile";
            se.lpDirectory = d.c_str();
            se.nShow = SW_HIDE;
            DWORD code = 1;
            if (ShellExecuteExW(&se) && se.hProcess) {
                WaitForSingleObject(se.hProcess, 120000);
                GetExitCodeProcess(se.hProcess, &code);
                CloseHandle(se.hProcess);
            }
            Log("nvprofile exit " + std::to_string(code));
            SetStep(6, (code == 0 || code == 3) ? 2 : 3, (code == 0 || code == 3) ? L"" : T(L"Uygulanamad\x0131; oyun yine \x00E7" L"al\x0131\x015F\x0131r"));
        } else SetStep(6, 2, T(L"Atland\x0131"));
    }
    if (ok) {
        SetStep(7, 1);
        std::wstring exe = d + L"\\Kozmos.exe", ico = d + L"\\kozmos-gta6.ico";
        CopyFileW(ico.c_str(), (d + L"\\kozmos-logo.ico").c_str(), FALSE);
        if (Val(R_SHORTCUT) == "1") {
            // Kisayol simgesi dogrudan Kozmos.exe (0) kaynagindan okunur; eski isimli kisayollar temizlenir
            DeleteFileW((KnownFolder(FOLDERID_Programs) + L"\\Kozmos GTA VI.lnk").c_str());
            DeleteFileW((KnownFolder(FOLDERID_Programs) + L"\\Kozmos.lnk").c_str());
            DeleteFileW((KnownFolder(FOLDERID_Desktop) + L"\\Kozmos GTA VI.lnk").c_str());
            DeleteFileW((KnownFolder(FOLDERID_Desktop) + L"\\Kozmos.lnk").c_str());
            MakeShortcut(KnownFolder(FOLDERID_Programs) + L"\\Kozmos Launcher.lnk", exe, exe, d);
            MakeShortcut(KnownFolder(FOLDERID_Desktop) + L"\\Kozmos Launcher.lnk", exe, exe, d);
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
            SetStep(7, 2);
        } else SetStep(7, 2, T(L"Atland\x0131"));
    }
    Log(ok ? "=== Kurulum tamamlandi" : "=== Kurulum HATA: " + U8(err));
    g_failMsg = err;
    PostMessageW(g_hwnd, WM_KZ_DONE, ok ? 1 : 0, 0);
    CoUninitialize();
    return 0;
}
static void StartInstall() {
    g_logPath = g_installDir + L"\\kozmos\\logs\\setup.log";
    g_langOpen = false;
    g_steps = {{T(L"Kozmos dosyalar\x0131 kopyalan\x0131yor")},
               {T(L"Kozmos \x00C7" L"ekirdek v") + W(kVodkaVersion) + T(L" kuruluyor")},
               {T(L"DLSS / FSR / Streamline dosyalar\x0131 indiriliyor (internet h\x0131z\x0131na g\x00F6re 2-10 dk)")},
               {T(L"Ayarlar donan\x0131m\x0131na g\x00F6re yaz\x0131l\x0131yor")},
               {T(L"T\u00FCrk\u00E7e dublaj (Prolog Demo) haz\u0131rlan\u0131yor")},
               {T(L"Eski hik\x00E2ye kay\x0131tlar\x0131 aran\x0131yor")},
               {T(L"NVIDIA s\x00FCr\x00FC" L"c\x00FC ayar\x0131")},
               {T(L"K\x0131sayollar olu\x015Fturuluyor")}};
    g_page = P_INSTALL;
    SetTimer(g_hwnd, 1, 33, nullptr);
    HANDLE t = CreateThread(nullptr, 0, InstallThread, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
}

// ------------------------------------------------------------------ drawing
static void RoundPath(GraphicsPath& gp, REAL x, REAL y, REAL w, REAL h, REAL r) {
    REAL d = std::min({r * 2, w, h});
    gp.AddArc(x, y, d, d, 180, 90);
    gp.AddArc(x + w - d, y, d, d, 270, 90);
    gp.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    gp.AddArc(x, y + h - d, d, d, 90, 90);
    gp.CloseFigure();
}
static void Round(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL r, const Brush& b, const Pen* p = nullptr) {
    GraphicsPath gp;
    RoundPath(gp, x, y, w, h, r);
    g.FillPath(&b, &gp);
    if (p) g.DrawPath(p, &gp);
}
static void FillGrad(Graphics& g, REAL x, REAL y, REAL w, REAL h, bool vert, const Color* cols, const REAL* pos, int n) {
    PointF a = vert ? PointF(0, y - 2.0f) : PointF(x - 2.0f, 0), b = vert ? PointF(0, y + h + 2.0f) : PointF(x + w + 2.0f, 0);
    LinearGradientBrush br(a, b, cols[0], cols[n - 1]);
    br.SetInterpolationColors(cols, pos, n);
    g.FillRectangle(&br, x, y, w, h);
}
static void DrawCoverImage(Graphics& g, Image* img, REAL x, REAL y, REAL w, REAL h) {
    if (!img || img->GetLastStatus() != Ok) return;
    REAL iw = (REAL)img->GetWidth(), ih = (REAL)img->GetHeight();
    REAL sc = std::max(w / std::max(1.0f, iw), h / std::max(1.0f, ih));
    REAL dw = iw * sc, dh = ih * sc;
    GraphicsState st = g.Save();
    g.SetClip(RectF(x, y, w, h));
    g.DrawImage(img, x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh);
    g.Restore(st);
}
static void DrawWinCtrl(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, int kind, bool danger, bool enabled) {
    REAL s = g_s;
    float hv = enabled ? g_animUi.GetHover(id) : 0.0f;
    bool hov = enabled && (g_hover == id || hv > 0.1f);
    bool prs = enabled && g_pressed == id;
    REAL yy = y + (prs ? 1.0f * s : (-0.5f * hv * s));
    SolidBrush bg(!enabled ? Color(120, 20, 23, 31)
                           : (danger ? Color(255, static_cast<BYTE>(28 + 188 * hv), static_cast<BYTE>(31 + 26 * hv), static_cast<BYTE>(42 + 24 * hv))
                                     : Color(255, static_cast<BYTE>(24 + 14 * hv), static_cast<BYTE>(27 + 16 * hv), static_cast<BYTE>(36 + 18 * hv))));
    Pen bd(!enabled ? Color(255, 36, 40, 52)
                    : (danger ? Color(255, static_cast<BYTE>(44 + 186 * hv), static_cast<BYTE>(50 + 62 * hv), static_cast<BYTE>(64 + 62 * hv))
                              : Color(255, static_cast<BYTE>(44 + 26 * hv), static_cast<BYTE>(50 + 28 * hv), static_cast<BYTE>(64 + 32 * hv))), 1.0f * s);
    Round(g, x, yy, w, h, 7.0f * s, bg, &bd);
    Pen ip(enabled ? (hov ? Color(255, 255, 255, 255) : Color(220, 224, 230, 242)) : Color(100, 140, 148, 166), 1.55f * s);
    ip.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
    REAL cx = x + w * 0.5f, cy = yy + h * 0.5f, r = 5.0f * s;
    if (kind == 0) {
        g.DrawLine(&ip, cx - r, cy + 1.0f, cx + r, cy + 1.0f);
    } else if (kind == 1) {
        g.DrawRectangle(&ip, cx - r * 0.8f, cy - r * 0.8f, r * 1.6f, r * 1.6f);
    } else if (kind == 2) {
        REAL off = r * 0.25f;
        g.DrawRectangle(&ip, cx - r * 0.76f + off, cy - r * 0.76f - off, r * 1.3f, r * 1.3f);
        SolidBrush fill(Color(255, 20, 23, 31));
        g.FillRectangle(&fill, cx - r * 0.76f - off, cy - r * 0.76f + off, r * 1.3f, r * 1.3f);
        g.DrawRectangle(&ip, cx - r * 0.76f - off, cy - r * 0.76f + off, r * 1.3f, r * 1.3f);
    } else {
        g.DrawLine(&ip, cx - r * 0.76f, cy - r * 0.76f, cx + r * 0.76f, cy + r * 0.76f);
        g.DrawLine(&ip, cx + r * 0.76f, cy - r * 0.76f, cx - r * 0.76f, cy + r * 0.76f);
    }
    if (enabled) g_hits.push_back({id, RectF(x, y, w, h)});
}

static void DrawDiscordRailBtn(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const wchar_t* label) {
    REAL s = g_s;
    float hv = g_animUi.GetHover(id);
    bool prs = (g_pressed == id);
    REAL yy = y + (prs ? 1.0f * s : (-1.0f * hv * s));
    REAL rad = 8.0f * s;
    LinearGradientBrush bg(PointF(x, yy), PointF(x + w, yy + h),
                           Color(255, static_cast<BYTE>(88 + 18 * hv), static_cast<BYTE>(101 + 20 * hv), 242),
                           Color(255, static_cast<BYTE>(71 + 18 * hv), static_cast<BYTE>(82 + 18 * hv), 214));
    Pen rim(Color(static_cast<BYTE>(90 + 95 * hv), 160, 172, 255), 1.0f * s);
    Round(g, x, yy, w, h, rad, bg, &rim);

    FontFamily ff(L"Segoe UI");
    Font f(&ff, 9.4f * s, FontStyleBold, UnitPoint);
    StringFormat sf;
    sf.SetLineAlignment(StringAlignmentCenter);
    RectF m;
    g.MeasureString(label, -1, &f, PointF(0, 0), &m);
    REAL iconSz = 14.0f * s, gap = 8.0f * s;
    REAL totalW = iconSz * 1.24f + gap + m.Width;
    REAL sx = x + (w - totalW) * 0.5f;
    kzfx::DrawDiscordIcon(g, sx + iconSz * 0.62f, yy + h * 0.5f, iconSz,
                          Color(255, 255, 255, 255), Color(255, 88, 101, 242));
    SolidBrush tb(Color(255, 255, 255, 255));
    g.DrawString(label, -1, &f, RectF(sx + iconSz * 1.24f + gap, yy, m.Width + 8.0f * s, h), &sf, &tb);
    g_hits.push_back({id, RectF(x, y, w, h)});
}

static void Button(Graphics& g, int id, REAL x, REAL y, REAL w, REAL h, const wchar_t* text, bool primary, bool enabled = true) {
    REAL s = g_s;
    FontFamily ff(kzl::UiFont());
    Font f(&ff, 10.0f * s, FontStyleBold, UnitPoint);
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    float hv = enabled ? g_animUi.GetHover(id) : 0.0f;
    bool prs = enabled && g_pressed == id;
    REAL yy = y + (prs ? 1.0f * s : (-1.0f * hv * s));
    REAL rad = 8.0f * s;
    if (primary && enabled) {
        if (hv > 0.05f) {
            SolidBrush aura(Color(static_cast<BYTE>(34 * hv), 232, 118, 34));
            Round(g, x - 3.0f * s, yy - 2.0f * s, w + 6.0f * s, h + 6.0f * s, rad + 3.0f * s, aura);
        }
        Color c0(255, static_cast<BYTE>(std::min(255.0f, 232.0f + 16.0f * hv)), static_cast<BYTE>(std::min(255.0f, 118.0f + 18.0f * hv)), static_cast<BYTE>(std::min(255.0f, 34.0f + 12.0f * hv)));
        Color c1(255, static_cast<BYTE>(std::min(255.0f, 216.0f + 14.0f * hv)), static_cast<BYTE>(std::min(255.0f, 94.0f + 16.0f * hv)), static_cast<BYTE>(std::min(255.0f, 24.0f + 10.0f * hv)));
        LinearGradientBrush b(PointF(x, yy), PointF(x, yy + h), c0, c1);
        Pen rim(Color(255, 255, 168, 92), 1.0f * s);
        Round(g, x, yy, w, h, rad, b, &rim);
    } else {
        SolidBrush b(!enabled ? Color(255, 20, 23, 30)
                              : Color(255, static_cast<BYTE>(26 + 12 * hv), static_cast<BYTE>(30 + 13 * hv), static_cast<BYTE>(40 + 16 * hv)));
        Pen p(!enabled ? Color(255, 36, 41, 52)
                       : Color(255, static_cast<BYTE>(48 + 26 * hv), static_cast<BYTE>(55 + 28 * hv), static_cast<BYTE>(72 + 34 * hv)), 1.0f * s);
        Round(g, x, yy, w, h, rad, b, &p);
    }
    SolidBrush tb(enabled ? Color(255, 255, 255, 255) : Color(128, 150, 158, 178));
    g.DrawString(text, -1, &f, RectF(x, yy, w, h), &sf, &tb);
    if (enabled) g_hits.push_back({id, RectF(x, y, w, h)});
}

static void Draw(HDC hdc) {
    g_hits.clear();
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, g_W, g_H);
    HGDIOBJ old = SelectObject(mem, bmp);
    {
        Graphics g(mem);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        REAL s = g_s, W_ = (REAL)g_W, H_ = (REAL)g_H;
        REAL railW = std::min(300.0f * s, W_ * 0.27f);

        // arka plan tuvali (yeni Kozmos Launcher obsidyen temasi)
        LinearGradientBrush bg(PointF(0, 0), PointF(W_, H_), Color(255, 13, 15, 21), Color(255, 9, 10, 14));
        g.FillRectangle(&bg, 0.0f, 0.0f, W_, H_);
        Image* mainBg = (g_splash && g_splash->GetLastStatus() == Ok) ? g_splash : g_heroBg;
        if (mainBg) {
            DrawCoverImage(g, mainBg, railW, 0.0f, W_ - railW, H_);
            SolidBrush dim(Color(232, 11, 13, 18));
            g.FillRectangle(&dim, railW, 0.0f, W_ - railW, H_);
        }

        // sol vitrin seridi (koyu obsidyen + yumusak derinlik gecisi)
        {
            LinearGradientBrush railBg(PointF(0, 0), PointF(0, H_), Color(255, 18, 20, 28), Color(255, 13, 14, 20));
            g.FillRectangle(&railBg, 0.0f, 0.0f, railW, H_);
            SolidBrush divR(Color(255, 36, 41, 54));
            g.FillRectangle(&divR, railW - 1.0f, 0.0f, 1.0f, H_);
        }

        // ust ince Kozmos turuncu/altin vurgu cizgisi
        LinearGradientBrush glow(PointF(0, 0), PointF(W_, 0), Color(255, 235, 107, 36), Color(255, 223, 170, 98));
        g.FillRectangle(&glow, 0.0f, 0.0f, W_, 2.0f * s);

        FontFamily ff(kzl::UiFont()), ffb(L"Segoe UI"), sfb(kzl::g_lang == kzl::L_ZH ? L"Microsoft YaHei UI" : L"Segoe UI Semibold");
        Font logo(&ffb, 18.0f * s, FontStyleBold, UnitPoint);
        Font h1(&ff, 16.5f * s, FontStyleBold, UnitPoint);
        Font body(&sfb, std::max(9.6f, 10.0f * s), FontStyleRegular, UnitPoint);
        Font bodyB(&ff, 10.0f * s, FontStyleBold, UnitPoint);
        Font fSmall(&sfb, std::max(9.0f, 9.2f * s), FontStyleRegular, UnitPoint);
        Font opt(&ff, 9.1f * s, FontStyleBold, UnitPoint);
        SolidBrush white(Color(255, 244, 246, 250)), muted(Color(255, 176, 184, 200)), cyan(Color(255, 235, 168, 92)),
            pink(Color(255, 235, 107, 36)), green(Color(255, 74, 201, 134)), yellow(Color(255, 223, 170, 98));
        StringFormat sfc;
        sfc.SetAlignment(StringAlignmentCenter);
        sfc.SetLineAlignment(StringAlignmentCenter);

        // sol serit marka (K* amblem) & dikey 5 adim cizelgesi
        {
            REAL ex = 24 * s, ey = 22 * s, esz = 42 * s;
            if (g_introArt && g_introArt->GetLastStatus() == Ok) {
                UINT iwA = g_introArt->GetWidth(), ihA = g_introArt->GetHeight();
                UINT cropW = std::min(iwA, static_cast<UINT>(294));
                g.DrawImage(g_introArt, RectF(ex, ey, esz, esz), 0, 0, static_cast<REAL>(cropW), static_cast<REAL>(ihA), UnitPixel);
            } else {
                SolidBrush eb(Color(255, 232, 118, 34));
                Round(g, ex, ey, esz, esz, 9 * s, eb);
                g.DrawString(L"K", -1, &logo, RectF(ex, ey, esz, esz), &sfc, &white);
            }
            SolidBrush brandBr(Color(255, 244, 246, 250));
            g.DrawString(L"Kozmos", -1, &logo, PointF(ex + esz + 12 * s, ey + 1 * s), &brandBr);
            const wchar_t* sub = T(L"GTA VI \x2022 PC KURULUMU");
            g.DrawString(sub, -1, &fSmall, PointF(ex + esz + 13 * s, ey + 28 * s), &muted);

            static const wchar_t* stepNames[] = {L"Ba\x015Fla", L"Klas\x00F6rler", L"Kurulum", L"Bitti"};
            int cur = g_page == P_FAIL ? 2 : (int)g_page;
            REAL sx = 32 * s, sy0 = 122 * s, sGap = 58 * s;
            for (int i = 0; i < 4; ++i) {
                REAL sy = sy0 + i * sGap;
                bool done = i < cur, now = i == cur;
                if (i < 3) {
                    SolidBrush trk(done ? Color(220, 74, 201, 134) : Color(42, 255, 255, 255));
                    g.FillRectangle(&trk, sx + 10 * s, sy + 22 * s, 2.0f * s, sGap - 22 * s);
                }
                if (now) {
                    SolidBrush rowBg(Color(28, 232, 118, 34));
                    Pen rowBd(Color(95, 232, 118, 34), 1.0f * s);
                    Round(g, sx - 12 * s, sy - 8 * s, railW - 40 * s, 38 * s, 9 * s, rowBg, &rowBd);
                    LinearGradientBrush dot(PointF(sx, sy), PointF(sx, sy + 22 * s), Color(255, 232, 118, 34), Color(255, 216, 94, 24));
                    g.FillEllipse(&dot, sx, sy, 22 * s, 22 * s);
                    g.DrawString(std::to_wstring(i + 1).c_str(), -1, &fSmall, RectF(sx, sy, 22 * s, 22 * s), &sfc, &white);
                } else if (done) {
                    SolidBrush dot(Color(235, 42, 174, 114));
                    g.FillEllipse(&dot, sx, sy, 22 * s, 22 * s);
                    g.DrawString(L"\x2714", -1, &fSmall, RectF(sx, sy, 22 * s, 22 * s), &sfc, &white);
                } else {
                    SolidBrush dot(Color(255, 22, 26, 36));
                    Pen dp(Color(255, 54, 62, 80), 1.2f * s);
                    g.FillEllipse(&dot, sx, sy, 22 * s, 22 * s);
                    g.DrawEllipse(&dp, sx, sy, 22 * s, 22 * s);
                    g.DrawString(std::to_wstring(i + 1).c_str(), -1, &fSmall, RectF(sx, sy, 22 * s, 22 * s), &sfc, &muted);
                }
                g.DrawString(T(stepNames[i]), -1, now ? &bodyB : &body, PointF(sx + 34 * s, sy + 2 * s), now ? &white : (done ? &green : &muted));
            }

            // sol alt Discord + surum etiketi
            DrawDiscordRailBtn(g, H_DISCORD, 24 * s, H_ - 110 * s, railW - 48 * s, 38 * s, L"DISCORD");
            SolidBrush vBg(Color(255, 20, 24, 33));
            Pen vBd(Color(255, 38, 44, 58), 1.0f * s);
            Round(g, 24 * s, H_ - 62 * s, railW - 48 * s, 36 * s, 9 * s, vBg, &vBd);
            std::wstring vStr = L"KOZMOS v" + std::wstring(KOZMOS_VERSION) + L"  \x2022  " + T(L"\x00C7" L"ekirdek") + L" v" + W(kVodkaVersion);
            g.DrawString(vStr.c_str(), -1, &fSmall, RectF(24 * s, H_ - 62 * s, railW - 48 * s, 36 * s), &sfc, &muted);
        }

        // sag ust cubuk (dil + pencere dugmeleri)
        REAL rx0 = railW + 28 * s, rw = W_ - railW - 56 * s;
        bool langOk = g_page == P_WELCOME || g_page == P_FOLDERS;
        RectF langPill;
        if (langOk) {
            std::wstring lab = std::wstring(L"\x25CE  ") + kzl::kNames[kzl::g_lang] + L"  \x25BE";
            RectF lm;
            g.MeasureString(lab.c_str(), -1, &opt, PointF(0, 0), &lm);
            langPill = RectF(rx0, 16 * s, lm.Width + 24 * s, 28 * s);
            bool hv = g_hover == H_LANG || g_langOpen;
            SolidBrush lb(hv ? Color(255, 32, 37, 50) : Color(255, 22, 26, 35));
            Pen lp(hv ? Color(255, 235, 107, 36) : Color(255, 48, 55, 72), 1.0f * s);
            Round(g, langPill.X, langPill.Y, langPill.Width, langPill.Height, 8 * s, lb, &lp);
            g.DrawString(lab.c_str(), -1, &opt, langPill, &sfc, &white);
            g_hits.push_back({H_LANG, langPill});
        }
        {
            REAL cw = 32 * s, ch = 28 * s, cyW = 16 * s;
            REAL xClose = W_ - 20 * s - cw, xMax = xClose - 6 * s - cw, xMin = xMax - 6 * s - cw;
            DrawWinCtrl(g, H_MIN, xMin, cyW, cw, ch, 0, false, true);
            DrawWinCtrl(g, H_MAX, xMax, cyW, cw, ch, IsZoomed(g_hwnd) ? 2 : 1, false, true);
            DrawWinCtrl(g, H_CLOSE, xClose, cyW, cw, ch, 3, true, g_page != P_INSTALL);
        }

        // sag icerik koyu obsidyen kart paneli
        REAL px = rx0, py = 58 * s, pw = rw, ph = H_ - py - 32 * s;
        SolidBrush panel(Color(255, 18, 21, 29));
        Pen bp(Color(255, 36, 42, 56), 1.0f * s);
        Round(g, px, py, pw, ph, 12 * s, panel, &bp);
        REAL cx = px + 28 * s, cy = py + 24 * s, iw = pw - 56 * s;
        REAL btnY = py + ph - 60 * s;

        if (g_page == P_WELCOME) {
            // Hero Banner (GTA VI art_hero.jpg with dark left scrim)
            REAL heroH = 196.0f * s;
            {
                GraphicsPath hp;
                RoundPath(hp, cx, cy, iw, heroH, 12.0f * s);
                GraphicsState hst = g.Save();
                g.SetClip(&hp);
                if (g_heroBg && g_heroBg->GetLastStatus() == Ok) {
                    DrawCoverImage(g, g_heroBg, cx, cy, iw, heroH);
                } else {
                    LinearGradientBrush hfb(PointF(cx, cy), PointF(cx + iw, cy + heroH), Color(255, 26, 30, 42), Color(255, 16, 18, 26));
                    g.FillRectangle(&hfb, cx, cy, iw, heroH);
                }
                LinearGradientBrush scrim(PointF(cx, cy), PointF(cx + iw * 0.78f, cy), Color(248, 12, 14, 20), Color(40, 12, 14, 20));
                g.FillRectangle(&scrim, cx, cy, iw, heroH);
                LinearGradientBrush bscrim(PointF(cx, cy + heroH * 0.5f), PointF(cx, cy + heroH), Color(0, 12, 14, 20), Color(210, 12, 14, 20));
                g.FillRectangle(&bscrim, cx, cy, iw, heroH);
                g.Restore(hst);
                Pen hbd(Color(255, 48, 55, 72), 1.0f * s);
                g.DrawPath(&hbd, &hp);

                // Badge + headline inside hero
                SolidBrush pillB(Color(220, 232, 118, 34));
                Round(g, cx + 24 * s, cy + 28 * s, 148 * s, 24 * s, 12 * s, pillB);
                g.DrawString(T(L"KOZMOS KURULUM"), -1, &opt, RectF(cx + 24 * s, cy + 28 * s, 148 * s, 24 * s), &sfc, &white);
                Font heroTitle(&ff, 22.0f * s, FontStyleBold, UnitPoint);
                g.DrawString(T(L"GTA VI PC'ye Haz\u0131r"), -1, &heroTitle, PointF(cx + 24 * s, cy + 66 * s), &white);
                g.DrawString(T(L"Tek ad\u0131mda Kozmos \u00C7ekirdek, DLSS/FSR, T\u00FCrk\u00E7e dublaj ve donan\u0131m optimizasyonu."),
                             -1, &body, RectF(cx + 24 * s, cy + 108 * s, iw * 0.62f, 64 * s), nullptr, &muted);
            }

            // 2x2 Modern Feature Cards
            struct Feat { const wchar_t* title; const wchar_t* desc; Color dot; };
            const Feat feats[4] = {
                {T(L"Kozmos \u00C7ekirdek"), T(L"Pakete dahildir, internetten ayr\u0131ca indirilmez; T\u00FCrk\u00E7e aray\u00FCz yerle\u015Fiktir."), Color(255, 232, 118, 34)},
                {T(L"Grafik & FPS Motoru"), T(L"DLSS, XeSS, FSR ve kare olu\u015Fturma resmi kaynaklardan kurulup ayarlan\u0131r."), Color(255, 64, 168, 255)},
                {T(L"T\u00FCrk\u00E7e Deneyim"), T(L"Altyaz\u0131, Prolog dublaj, Polis Modu telsizi ve F3/F4 men\u00FCleri haz\u0131r gelir."), Color(255, 74, 201, 134)},
                {T(L"G\u00FCvenli Kurulum"), T(L"Oyun klas\u00F6r\u00FCne dokunulmaz, eski hik\u00E2ye kay\u0131tlar\u0131n otomatik korunur."), Color(255, 224, 168, 52)},
            };
            REAL fy0 = cy + heroH + 18 * s, fGap = 14 * s;
            REAL fw = (iw - fGap) * 0.5f, fh = 104 * s;
            for (int fi = 0; fi < 4; ++fi) {
                REAL fx = cx + (fi % 2) * (fw + fGap);
                REAL fy = fy0 + (fi / 2) * (fh + fGap);
                SolidBrush fbg(Color(255, 22, 26, 36));
                Pen fbd(Color(255, 40, 46, 62), 1.0f * s);
                Round(g, fx, fy, fw, fh, 10 * s, fbg, &fbd);
                SolidBrush fdot(feats[fi].dot);
                g.FillEllipse(&fdot, fx + 18 * s, fy + 22 * s, 9 * s, 9 * s);
                g.DrawString(feats[fi].title, -1, &bodyB, PointF(fx + 35 * s, fy + 15 * s), &white);
                g.DrawString(feats[fi].desc, -1, &fSmall, RectF(fx + 18 * s, fy + 44 * s, fw - 36 * s, 50 * s), nullptr, &muted);
            }

            // Bottom info strip
            REAL noteY = fy0 + (fh + fGap) * 2.0f + 4 * s;
            if (noteY + 42 * s < btnY) {
                SolidBrush nb(Color(255, 16, 20, 28));
                Pen np(Color(255, 36, 42, 56), 1.0f * s);
                Round(g, cx, noteY, iw, 44 * s, 9 * s, nb, &np);
                StringFormat sfNote; sfNote.SetLineAlignment(StringAlignmentCenter); sfNote.SetTrimming(StringTrimmingEllipsisCharacter);
                g.DrawString(T(L"Oyun dosyalar\u0131 pakette yoktur; kendi GTA VI klas\u00F6r\u00FCn gerekir. Y\u00F6netici izni gerekmez (NVIDIA ~400 MB, AMD/Intel ~50 MB indirir)."),
                             -1, &fSmall, RectF(cx + 16 * s, noteY, iw - 32 * s, 44 * s), &sfNote, &muted);
            }
            Button(g, H_NEXT, px + pw - 208 * s, btnY, 180 * s, 42 * s, T(L"BA\x015ELA"), true);
        } else if (g_page == P_FOLDERS) {
            g.DrawString(T(L"Klas\x00F6rler"), -1, &h1, PointF(cx, cy), &white);
            REAL y = cy + 44 * s;
            REAL fieldW = std::max(280 * s, iw - 304 * s);
            g.DrawString(T(L"GTA VI oyun klas\x00F6r\x00FC"), -1, &bodyB, PointF(cx, y), &white);
            g.DrawString(T(L"Foxhound.exe / game_scarlett_master.exe dosyas\x0131n\x0131n oldu\x011Fu klas\x00F6r (klas\x00F6r ad\x0131 \x00F6nemli de\x011Fil)"), -1, &fSmall, PointF(cx, y + 22 * s), &muted);
            SolidBrush fb(Color(255, 11, 14, 20));
            Pen fp(GameDirOk(g_gameDir) ? Color(255, 74, 201, 134) : Color(255, 58, 66, 84), 1.2f * s);
            Round(g, cx, y + 46 * s, fieldW, 40 * s, 8 * s, fb, &fp);
            { StringFormat sfl; sfl.SetLineAlignment(StringAlignmentCenter); sfl.SetTrimming(StringTrimmingEllipsisPath); sfl.SetFormatFlags(StringFormatFlagsNoWrap);
              g.DrawString(g_gameDir.empty() ? T(L"(se\x00E7ilmedi)") : g_gameDir.c_str(), -1, &body, RectF(cx + 12 * s, y + 46 * s, fieldW - 24 * s, 40 * s), &sfl, &white); }
            Button(g, H_PICK_GAME, cx + fieldW + 10 * s, y + 46 * s, 142 * s, 40 * s, T(L"KLAS\x00D6R SE\x00C7"), false);
            Button(g, H_AUTO_GAME, cx + fieldW + 162 * s, y + 46 * s, 142 * s, 40 * s, T(L"OTOMAT\x0130K BUL"), false);
            if (!g_gameDir.empty())
                g.DrawString(GameDirOk(g_gameDir) ? T(L"\x2714 Oyun bulundu") : T(L"\x2716 Bu klas\x00F6rde Foxhound.exe veya game_scarlett_master.exe yok"), -1, &fSmall,
                             PointF(cx, y + 92 * s), GameDirOk(g_gameDir) ? &green : &pink);

            y += 126 * s;
            g.DrawString(T(L"Kurulum klas\x00F6r\x00FC"), -1, &bodyB, PointF(cx, y), &white);
            g.DrawString(T(L"Kozmos, \x00E7" L"ekirdek, ayarlar, kay\x0131tlar ve shader \x00F6nbelle\x011Fi buraya kurulur (en az 6 GB bo\x015F alan)"), -1, &fSmall, PointF(cx, y + 22 * s), &muted);
            std::wstring prob = InstallProblem();
            Pen ip(prob.empty() ? Color(255, 74, 201, 134) : Color(255, 58, 66, 84), 1.2f * s);
            Round(g, cx, y + 46 * s, fieldW, 40 * s, 8 * s, fb, &ip);
            { StringFormat sfl; sfl.SetLineAlignment(StringAlignmentCenter); sfl.SetTrimming(StringTrimmingEllipsisPath); sfl.SetFormatFlags(StringFormatFlagsNoWrap);
              g.DrawString(g_installDir.c_str(), -1, &body, RectF(cx + 12 * s, y + 46 * s, fieldW - 24 * s, 40 * s), &sfl, &white); }
            Button(g, H_PICK_INSTALL, cx + fieldW + 10 * s, y + 46 * s, 142 * s, 40 * s, T(L"DE\x011E\x0130\x015ET\x0130R"), false);
            g_existingInstall = Exists(g_installDir + L"\\Kozmos.exe");
            if (!prob.empty()) g.DrawString((L"\x2716 " + prob).c_str(), -1, &fSmall, PointF(cx, y + 92 * s), &pink);
            else if (g_existingInstall)
                g.DrawString(T(L"\x2714 Mevcut Kozmos kurulumu bulundu: g\x00FCncellenecek, kay\x0131tlar\x0131n ve ayarlar\x0131n korunacak"), -1, &fSmall, PointF(cx, y + 92 * s), &yellow);
            else g.DrawString(T(L"\x2714 Uygun"), -1, &fSmall, PointF(cx, y + 92 * s), &green);

            // Auto-config hardware summary card (graphics settings moved to Launcher -> Ayarlar)
            y += 128 * s;
            {
                REAL cH = 74 * s;
                SolidBrush cBg(Color(255, 16, 19, 27));
                Pen cBd(Color(255, 40, 46, 62), 1.0f * s);
                Round(g, cx, y, iw, cH, 10 * s, cBg, &cBd);
                SolidBrush cDot(Color(255, 232, 118, 34));
                g.FillEllipse(&cDot, cx + 16 * s, y + 20 * s, 8 * s, 8 * s);
                wchar_t hwSum[320] = {};
                swprintf(hwSum, 320, L"%ls  \u2022  %llu GB VRAM  \u2022  %llu GB RAM  \u2022  %d/100",
                         g_hw.gpuName.c_str(), (g_hw.vramMB + 512) / 1024, (g_hw.ramMB + 512) / 1024, g_rec.total);
                StringFormat sfHW; sfHW.SetTrimming(StringTrimmingEllipsisCharacter); sfHW.SetFormatFlags(StringFormatFlagsNoWrap);
                g.DrawString(hwSum, -1, &bodyB, RectF(cx + 32 * s, y + 13 * s, iw - 48 * s, 22 * s), &sfHW, &white);
                g.DrawString(T(L"Optimum grafik ayarlar\u0131 donan\u0131m\u0131na g\u00F6re otomatik uygulan\u0131r; kurulum sonras\u0131 Launcher \u2192 Ayarlar'dan d\u00FCzenleyebilirsin."),
                             -1, &fSmall, RectF(cx + 32 * s, y + 39 * s, iw - 48 * s, 26 * s), nullptr, &muted);
                y += cH + 12 * s;
            }

            // Clean toggle switch helper
            auto drawToggleRow = [&](int hitId, const wchar_t* title, const wchar_t* sub, bool isOn) {
                REAL rH = 52 * s;
                SolidBrush rBg(Color(255, 20, 24, 33));
                Pen rBd(Color(255, 37, 43, 56), 1.0f * s);
                Round(g, cx, y, iw, rH, 9 * s, rBg, &rBd);
                g.DrawString(title, -1, &bodyB, PointF(cx + 16 * s, y + 8 * s), &white);
                g.DrawString(sub, -1, &fSmall, PointF(cx + 16 * s, y + 29 * s), &muted);
                REAL swW = 48 * s, swH = 26 * s;
                REAL swX = cx + iw - 16 * s - swW, swY = y + (rH - swH) * 0.5f;
                SolidBrush swBg(isOn ? Color(255, 232, 118, 34) : Color(255, 40, 46, 60));
                Pen swBd(isOn ? Color(255, 255, 168, 92) : Color(255, 62, 70, 88), 1.0f * s);
                Round(g, swX, swY, swW, swH, swH * 0.5f, swBg, &swBd);
                REAL kn = 18 * s;
                REAL knX = isOn ? (swX + swW - kn - 4 * s) : (swX + 4 * s);
                SolidBrush knBr(Color(255, 250, 252, 255));
                g.FillEllipse(&knBr, knX, swY + 4 * s, kn, kn);
                g_hits.push_back({hitId, RectF(cx, y, iw, rH)});
                y += rH + 9 * s;
            };

            drawToggleRow(H_TOG_SHORTCUT, T(L"Masa\u00FCst\u00FC + Ba\u015Flat k\u0131sayolu"),
                          T(L"Kozmos Launcher k\u0131sayollar\u0131n\u0131 otomatik olu\u015Ftur"), Val(R_SHORTCUT) == "1");
            if (g_hw.vendor == 0x10DE) {
                drawToggleRow(H_TOG_NVPROF, T(L"NVIDIA s\u00FCr\u00FCc\u00FC profili (y\u00F6netici)"),
                              T(L"Shader \u00F6nbellek ve d\u00FC\u015F\u00FCk gecikme profili uygular"), Val(R_NVPROF) == "1");
            }
            if (kzl::g_lang == kzl::L_TR && y + 18 * s <= btnY) {
                g.DrawString(T(L"T\u00FCrk\u00E7e se\u00E7ili: T\u00FCrk\u00E7e altyaz\u0131 ve Prolog T\u00FCrk\u00E7e dublaj (hapishane sahnesine kadar) otomatik kurulur (~22 GB bo\u015F alan gerekir)."),
                             -1, &fSmall, PointF(cx, y + 2 * s), &cyan);
            }

            Button(g, H_BACK, px + pw - 392 * s, btnY, 172 * s, 42 * s, T(L"GER\x0130"), false);
            Button(g, H_START, px + pw - 208 * s, btnY, 180 * s, 42 * s, g_existingInstall ? T(L"G\x00DCNCELLE") : T(L"KUR"), true, GameDirOk(g_gameDir) && prob.empty());
        } else if (g_page == P_INSTALL || g_page == P_DONE || g_page == P_FAIL) {
            const wchar_t* title = g_page == P_INSTALL ? T(L"Kuruluyor...") : g_page == P_DONE ? T(L"Kurulum tamamland\x0131!") : T(L"Kurulum tamamlanamad\x0131");
            g.DrawString(title, -1, &h1, PointF(cx, cy), g_page == P_FAIL ? &pink : &white);
            REAL y = cy + 52 * s;
            EnterCriticalSection(&g_cs);
            std::vector<Step> steps = g_steps;
            LeaveCriticalSection(&g_cs);
            for (auto& st : steps) {
                const wchar_t* icon = st.state == 2 ? L"\x2714" : st.state == 1 ? L"\x25CF" : st.state == 3 ? L"!" : st.state == 4 ? L"\x2716" : L"\x25CB";
                SolidBrush* ib = st.state == 2 ? &green : st.state == 1 ? &pink : st.state == 3 ? &yellow : st.state == 4 ? &pink : &muted;
                g.DrawString(icon, -1, &bodyB, PointF(cx, y), ib);
                g.DrawString(st.name.c_str(), -1, &body, PointF(cx + 28 * s, y), st.state == 0 ? &muted : &white);
                if (!st.note.empty()) g.DrawString(st.note.c_str(), -1, &fSmall, PointF(cx + 28 * s, y + 20 * s), st.state == 4 ? &pink : &muted);
                y += 43 * s;
            }
            if (g_page == P_INSTALL) {
                REAL tx = cx, ty = py + ph - 48 * s, tw = iw, th = 10 * s;
                SolidBrush trk(Color(255, 26, 30, 42));
                Round(g, tx, ty, tw, th, 5.0f * s, trk);
                REAL bw = 150 * s, pos = tx + g_anim * (tw + bw) - bw;
                REAL d0 = std::max(tx, pos), d1 = std::min(tx + tw, pos + bw);
                if (d1 > d0) {
                    LinearGradientBrush br(PointF(tx, ty), PointF(tx + tw, ty), Color(255, 235, 107, 36), Color(255, 223, 170, 98));
                    Round(g, d0, ty, d1 - d0, th, 5.0f * s, br);
                }
                g.DrawString(T(L"Bu birka\x00E7 dakika s\x00FCrebilir. Pencereyi kapatma."), -1, &fSmall, PointF(tx, ty - 26 * s), &muted);
            } else if (g_page == P_DONE) {
                g.DrawString(T(L"G\x00FCncel launcher s\x00FCr\x00FCmleri, T\x00FCrk\x00E7" L"e dublaj duyurular\x0131 ve proje deste\x011Fi i\x00E7in Discord: discord.gg/xC7tJPDtSa"),
                             -1, &fSmall, PointF(cx, btnY - 78 * s), &cyan);
                g.DrawString(T(L"\x0130lk a\x00E7\x0131l\x0131\x015Fta oyun shader'lar\x0131 bir kez derler (30-60 dk s\x00FCrebilir, \x00FCstte ilerleme \x00E7ubu\x011Fu olur). Kapatma, sonraki a\x00E7\x0131l\x0131\x015Flar h\x0131zl\x0131" L"d\x0131r."),
                             -1, &fSmall, RectF(cx, btnY - 52 * s, iw, 44 * s), nullptr, &yellow);
                Button(g, H_OPEN_LOG, px + pw - 574 * s, btnY, 174 * s, 42 * s, T(L"KURULUM KLAS\x00D6R\x00DC"), false);
                Button(g, H_CLOSE, px + pw - 388 * s, btnY, 168 * s, 42 * s, T(L"KAPAT"), false);
                Button(g, H_LAUNCH, px + pw - 208 * s, btnY, 180 * s, 42 * s, T(L"KOZMOS'U BA\x015ELAT"), true);
            } else {
                g.DrawString(g_failMsg.c_str(), -1, &body, RectF(cx, btnY - 56 * s, iw, 48 * s), nullptr, &pink);
                Button(g, H_OPEN_LOG, px + pw - 574 * s, btnY, 174 * s, 42 * s, T(L"LOG KLAS\x00D6R\x00DC"), false);
                Button(g, H_CLOSE, px + pw - 388 * s, btnY, 168 * s, 42 * s, T(L"KAPAT"), false);
                Button(g, H_RETRY, px + pw - 208 * s, btnY, 180 * s, 42 * s, T(L"TEKRAR DENE"), true);
            }
        }
        if (!g_toast.empty() && GetTickCount64() < g_toastUntil)
            g.DrawString(g_toast.c_str(), -1, &bodyB, PointF(px + 28 * s, py + ph - 98 * s), &pink);
        g.DrawString(T(L"Kozmos topluluk projesi \x2022 Oyun dosyas\x0131 i\x00E7" L"ermez"), -1, &fSmall, PointF(rx0, H_ - 22 * s), &muted);

        // dil listesi (en ustte)
        if (langOk && g_langOpen) {
            REAL ih = 32 * s, lw = std::max(210 * s, langPill.Width), lx = langPill.X, ly = langPill.GetBottom() + 6 * s;
            REAL lh = ih * kzl::L__COUNT + 44 * s;
            SolidBrush dbg(Color(252, 16, 19, 27));
            Pen dp(Color(255, 58, 66, 84), 1.2f * s);
            Round(g, lx, ly, lw, lh, 10 * s, dbg, &dp);
            g.DrawString(L"Dil / Language", -1, &fSmall, PointF(lx + 14 * s, ly + 10 * s), &muted);
            FontFamily zf(L"Microsoft YaHei UI");
            Font zfont(&zf, 10.0f * s, FontStyleRegular, UnitPoint);
            for (int i = 0; i < kzl::L__COUNT; ++i) {
                RectF ir(lx + 6 * s, ly + 34 * s + i * ih, lw - 12 * s, ih - 2 * s);
                bool cur = i == kzl::g_lang, hv = g_hover == H_LANG_BASE + i;
                if (cur || hv) {
                    SolidBrush hb(cur ? Color(255, 235, 107, 36) : Color(255, 32, 37, 49));
                    Round(g, ir.X, ir.Y, ir.Width, ir.Height, 7 * s, hb);
                }
                StringFormat sfl;
                sfl.SetLineAlignment(StringAlignmentCenter);
                Font* nf = (i == kzl::L_ZH) ? &zfont : &body;
                g.DrawString(kzl::kNames[i], -1, nf, RectF(ir.X + 12 * s, ir.Y, ir.Width - 36 * s, ir.Height), &sfl, &white);
                if (cur) g.DrawString(L"\x2714", -1, &bodyB, RectF(ir.GetRight() - 28 * s, ir.Y, 22 * s, ir.Height), &sfl, &white);
                g_hits.push_back({H_LANG_BASE + i, ir});
            }
        }
        if (g_introActive) {
            float it = static_cast<float>(GetTickCount64() - g_introStartTick) / static_cast<float>(kIntroMs);
            if (it >= 1.0f) {
                g_introActive = false;
            } else {
                g_hits.clear();
                kzfx::DrawIntroSplash(g, g_introArt, W_, H_, s, it, T(L"Atlamak i\x00E7in t\x0131kla"));
            }
        }
    }
    BitBlt(hdc, 0, 0, g_W, g_H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
}

static int HitAt(int x, int y) {
    for (auto it = g_hits.rbegin(); it != g_hits.rend(); ++it)
        if (it->r.Contains((REAL)x, (REAL)y)) return it->id;
    return 0;
}

static void OnClick(int id) {
    if (id == H_START || id == H_LAUNCH) kzfx::SfxConfirm();
    else if (id) kzfx::SfxClick();
    if (id == H_MIN) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    if (id == H_MAX) { ShowWindow(g_hwnd, IsZoomed(g_hwnd) ? SW_RESTORE : SW_MAXIMIZE); return; }
    if (id == H_CLOSE) { if (g_page != P_INSTALL) DestroyWindow(g_hwnd); return; }
    if (id == H_DISCORD) {
        ShellExecuteW(g_hwnd, L"open", W(kDefaultDiscordUrl).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    if (id == H_LANG) { g_langOpen = !g_langOpen; return; }
    if (id >= H_LANG_BASE && id < H_LANG_BASE + kzl::L__COUNT) {
        SetSetupLang(id - H_LANG_BASE, true);
        g_langOpen = false;
        return;
    }
    if (g_page == P_WELCOME && id == H_NEXT) { g_page = P_FOLDERS; return; }
    if (g_page == P_FOLDERS) {
        if (id == H_PICK_GAME) {
            std::wstring p = PickFolder(T(L"GTA VI oyun klas\x00F6r\x00FCn\x00FC se\x00E7"), g_gameDir);
            if (!p.empty()) { g_gameDir = p; LoadSplash(); if (!GameDirOk(p)) Toast(T(L"Bu klas\x00F6rde Foxhound.exe veya game_scarlett_master.exe yok")); }
        } else if (id == H_AUTO_GAME) {
            SetCursor(LoadCursorW(nullptr, IDC_WAIT));
            std::wstring p = AutoFindGame();
            if (p.empty()) Toast(T(L"Otomatik bulunamad\x0131, KLAS\x00D6R SE\x00C7 ile g\x00F6ster"));
            else { g_gameDir = p; LoadSplash(); Toast(std::wstring(T(L"Oyun bulundu: ")) + p); }
        } else if (id == H_PICK_INSTALL) {
            std::wstring p = PickFolder(T(L"Kozmos'un kurulaca\x011F\x0131 klas\x00F6r\x00FC se\x00E7"), Parent(g_installDir));
            if (!p.empty()) {
                // bos olmayan bir klasor secildiyse icine "KozmosGTA6" alt klasoru ac
                bool hasKozmos = Exists(p + L"\\Kozmos.exe");
                g_installDir = hasKozmos ? p : p + L"\\KozmosGTA6";
            }
        } else if (id == H_TOG_SHORTCUT) {
            g_rows[R_SHORTCUT].sel = (g_rows[R_SHORTCUT].sel == 0) ? 1 : 0;
        } else if (id == H_TOG_NVPROF) {
            g_rows[R_NVPROF].sel = (g_rows[R_NVPROF].sel == 0) ? 1 : 0;
        } else if (id == H_BACK) g_page = P_WELCOME;
        else if (id == H_START && GameDirOk(g_gameDir) && InstallProblem().empty()) StartInstall();
        return;
    }
    if (g_page == P_DONE && id == H_LAUNCH) {
        ShellExecuteW(g_hwnd, L"open", (g_installDir + L"\\Kozmos.exe").c_str(), nullptr, g_installDir.c_str(), SW_SHOWNORMAL);
        DestroyWindow(g_hwnd);
        return;
    }
    if ((g_page == P_DONE || g_page == P_FAIL) && id == H_OPEN_LOG) {
        std::wstring f = g_page == P_FAIL ? g_installDir + L"\\kozmos\\logs" : g_installDir;
        ShellExecuteW(g_hwnd, L"open", f.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return;
    }
    if (g_page == P_FAIL && id == H_RETRY) { g_page = P_FOLDERS; return; }
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_NCACTIVATE:
        return TRUE;
    case WM_NCCALCSIZE: {
        if (wp == TRUE) {
            if (IsZoomed(h)) {
                NCCALCSIZE_PARAMS* nc = reinterpret_cast<NCCALCSIZE_PARAMS*>(lp);
                int pad = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(92);
                nc->rgrc[0].left += pad;
                nc->rgrc[0].top += pad;
                nc->rgrc[0].right -= pad;
                nc->rgrc[0].bottom -= pad;
            }
            return 0;
        }
        break;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(lp);
        mm->ptMinTrackSize = {980, 640};
        HMONITOR hm = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        if (GetMonitorInfoW(hm, &mi)) {
            mm->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
            mm->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
            mm->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
            mm->ptMaxSize.y = mi.rcWork.bottom - mi.rcMonitor.top;
        }
        return 0;
    }
    case WM_SIZE: {
        if (wp != SIZE_MINIMIZED) {
            int nw = LOWORD(lp), nh = HIWORD(lp);
            if (nw > 200 && nh > 200) {
                g_W = nw;
                g_H = nh;
                g_s = std::min((REAL)g_W / 1200.0f, (REAL)g_H / 740.0f);
                if (g_s < 0.78f) g_s = 0.78f;
                if (g_s > 1.45f) g_s = 1.45f;
                InvalidateRect(h, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        Draw(dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: {
        LRESULT r = DefWindowProcW(h, m, wp, lp);
        if (r == HTCLIENT && !g_langOpen) {
            POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(h, &pt);
            if (!IsZoomed(h)) {
                const int b = 7;
                bool left = pt.x < b, right = pt.x >= g_W - b, top = pt.y < b, bot = pt.y >= g_H - b;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bot && left) return HTBOTTOMLEFT;
                if (bot && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bot) return HTBOTTOM;
            }
            if (pt.y < (LONG)(62 * g_s) && HitAt(pt.x, pt.y) == 0) return HTCAPTION;
        }
        return r;
    }
    case WM_MOUSEMOVE: {
        if (g_introActive) return 0;
        int id = HitAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (id != g_hover) {
            if (id != 0) kzfx::SfxHover();
            g_hover = id;
            SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
            StartUiAnim(h);
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (g_introActive) { g_introActive = false; kzfx::SfxClick(); StartUiAnim(h); InvalidateRect(h, nullptr, FALSE); return 0; }
        g_pressed = HitAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        if (g_introActive) return 0;
        int id = HitAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        // dil listesi aciksa disariya tiklamak sadece listeyi kapatir
        if (g_langOpen && id != H_LANG && !(id >= H_LANG_BASE && id < H_LANG_BASE + kzl::L__COUNT)) {
            g_langOpen = false;
            g_pressed = 0;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (id && id == g_pressed) OnClick(id);
        g_pressed = 0;
        if (IsWindow(h)) InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_TIMER:
        if (wp == 2) {
            bool keep = false;
            if (g_introActive) {
                if (GetTickCount64() - g_introStartTick >= kIntroMs) g_introActive = false;
                else keep = true;
            }
            if (g_animUi.StepHover(g_introActive ? 0 : g_hover, 0.016f)) keep = true;
            if (!keep) KillTimer(h, 2);
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        g_anim += 0.012f;
        if (g_anim > 1) g_anim -= 1;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (g_introActive) { g_introActive = false; kzfx::SfxClick(); StartUiAnim(h); InvalidateRect(h, nullptr, FALSE); return 0; }
        if (wp == VK_ESCAPE && g_langOpen) { g_langOpen = false; InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_KZ_STEP: InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_KZ_DONE:
        KillTimer(h, 1);
        kzfx::SfxConfirm();
        g_page = wp ? P_DONE : P_FAIL;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_CLOSE:
        if (g_page == P_INSTALL) return 0;
        break;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    InitializeCriticalSection(&g_cs);
    GdiplusStartupInput gi;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &gi, nullptr);

    g_heroBg = LoadBitmapFromResource(200);
    g_railArt = LoadBitmapFromResource(201);
    g_introArt = LoadBitmapFromResource(202);

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int waW = wa.right - wa.left, waH = wa.bottom - wa.top;
    HDC sdc = GetDC(nullptr);
    float dpiS = sdc ? (GetDeviceCaps(sdc, LOGPIXELSY) / 96.0f) : 1.0f;
    if (sdc) ReleaseDC(nullptr, sdc);
    if (dpiS < 1.0f) dpiS = 1.0f;
    g_W = (int)(1200.0f * dpiS);
    g_H = (int)(740.0f * dpiS);
    if (g_W > (int)(waW * 0.92f)) { REAL k = (waW * 0.92f) / g_W; g_W = (int)(g_W * k); g_H = (int)(g_H * k); }
    if (g_H > (int)(waH * 0.92f)) { REAL k = (waH * 0.92f) / g_H; g_W = (int)(g_W * k); g_H = (int)(g_H * k); }
    g_W = std::max(980, g_W);
    g_H = std::max(640, g_H);
    g_s = std::min((REAL)g_W / 1200.0f, (REAL)g_H / 740.0f);
    if (g_s < 0.78f) g_s = 0.78f;
    if (g_s > 1.45f) g_s = 1.45f;

    g_installDir = KnownFolder(FOLDERID_LocalAppData) + L"\\KozmosGTA6";
    kzfx::InitAudio();
    DetectHw();
    BuildRows();
    InitSetupLang();

    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    wc.hIconSm = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0);
    wc.lpszClassName = L"KozmosSetupWnd";
    RegisterClassExW(&wc);
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, T(kAppTitle),
                             WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_CLIPCHILDREN,
                             wa.left + (waW - g_W) / 2, wa.top + (waH - g_H) / 2, g_W, g_H, nullptr, nullptr, hi, nullptr);
    ApplyWindowChrome(g_hwnd);
    ShowWindow(g_hwnd, SW_SHOW);
    g_introActive = true;
    g_introStartTick = GetTickCount64();
    StartUiAnim(g_hwnd);
    kzfx::SfxIntro();
    UpdateWindow(g_hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_splash) delete g_splash;
    if (g_heroBg) delete g_heroBg;
    if (g_railArt) delete g_railArt;
    if (g_introArt) delete g_introArt;
    GdiplusShutdown(tok);
    CoUninitialize();
    return 0;
}
