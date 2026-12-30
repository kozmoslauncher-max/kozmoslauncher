#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cwchar>
#include <string>
#include <vector>
#include <algorithm>
#include <memory>
#include <cstdlib>
#include "KozmosLang.h"
#include "KozmosSaves.h"  // hikaye kayitlarini bulma / ice aktarma / yedek
#include "KozmosCrash.h"  // oyun cokunce "neden kapandi" karti
#include "KozmosOnline.h" // Kozmos Online / TR RP (FasterMP / SixM p11)
#include "kz_fx.h"

using namespace Gdiplus;

enum UiState {
    UI_SELECT = 0,
    UI_NEW_NAME = 1,
    UI_CONFIRM_DEL = 2,
    UI_LOADING = 3,
    UI_WATCHING_GAME = 4,
    UI_SETTINGS = 5,
    UI_IMPORT = 6,  // KAYIT BUL: bulunan hikaye kayitlari
    UI_PRELAUNCH_WARN = 7,  // <36 GB commit uyarisi
    UI_PREPARING_SHADERS = 8  // Steam tarzi shader on-derleme ekrani
};

struct ProfileInfo {
    std::wstring name;
    std::wstring subText;
    ULONGLONG lastWrite = 0;
    bool isEmpty = false;
    bool isActive = false;
};

struct HitZone {
    int id;
    RectF rect;
};

enum HitId {
    HIT_NONE = 0,
    HIT_BTN_CONT = 10,
    HIT_BTN_NEW = 11,
    HIT_BTN_DEL = 12,
    HIT_BTN_EXIT = 13,
    HIT_BTN_SETTINGS = 14,
    HIT_BTN_LANG = 15,
    HIT_BTN_FIND = 16,
    HIT_BTN_DISCORD = 17,
    HIT_BTN_SAVES_DIR = 18,
    HIT_BTN_SUPPORT = 19,
    HIT_WIN_MIN = 40,
    HIT_WIN_MAX = 41,
    HIT_WIN_CLOSE = 42,
    HIT_IMP_CLOSE = 22,
    HIT_IMP_ALL = 23,
    HIT_IMP_PICK = 24,
    HIT_CAR_PREV = 25,  // profil seridi: onceki / sonraki sayfa
    HIT_CAR_NEXT = 26,
    HIT_NEW_FRESH = 27,  // yeni hikaye: sifirdan
    HIT_NEW_100 = 28,    // yeni hikaye: %100 tamamlanmis kayitla
    HIT_BTN_UPDATE = 29, // ust cubuk: surum ve tek tikla guncelleme rozeti
    HIT_PRELAUNCH_FIX = 30,
    HIT_PRELAUNCH_SKIP = 31,
    HIT_BTN_PROFILE_MODE = 32,
    HIT_BTN_GITHUB = 33,
    HIT_NAV_ANASAYFA = 59,
    HIT_NAV_HOME = 60,
    HIT_NAV_COMMUNITY = 58,
    HIT_NAV_SAVES = 61,
    HIT_NAV_MODS = 62,
    HIT_HOME_OPEN_MODS = 63,
    HIT_HOME_OPEN_GAME_DIR = 64,
    HIT_SAVES_BACKUP = 65,
    HIT_SAVES_RESTORE = 66,
    HIT_HOME_TOGGLE_POLICE = 67,
    HIT_HOME_TOGGLE_VEHICLES = 68,
    HIT_HOME_TOGGLE_PERF = 69,
    HIT_HOME_YT_VIDEO = 70,
    HIT_HOME_YT_CHANNEL = 71,
    HIT_BTN_PLAY_MENU = 72,
    HIT_PLAY_NOW = 73,
    HIT_PLAY_PREP_RUN = 74,
    HIT_PLAY_PREP_ONLY = 75,
    HIT_PREP_CANCEL = 76,
    HIT_BTN_UPD_POP = 77,
    HIT_UPD_POP_BG = 78,
    HIT_UPD_POP_CHECK = 79,
    HIT_UPD_POP_APPLY = 80,
    HIT_UPD_POP_RESTART = 81,
    HIT_UPD_POP_SETTINGS = 82,
    HIT_HOME_TOGGLE_DUBLAJ = 83,
    HIT_MOD_CARD_BASE = 8000,
    HIT_MOD_TOGGLE_BASE = 8300,
    HIT_MOD_TOGGLE_SEL = 8200,
    HIT_MOD_ADD_BTN = 8201,
    HIT_MOD_REFRESH_BTN = 8202,
    HIT_MOD_FOLDER_BTN = 8203,
    HIT_MOD_HS_INSTALL = 8204,
    HIT_MOD_HS_ZIP = 8205,
    HIT_MOD_HS_PAGE = 8206,
    HIT_MOD_HS_REMOVE = 8207,
    HIT_IMP_ROW_BASE = 7000,
    HIT_LANG_BASE = 5000,  // dil listesi satirlari (kartlardan once ele alinir)
    HIT_BTN_MODAL_OK = 20,
    HIT_BTN_MODAL_CANCEL = 21,
    HIT_CARD_BASE = 100,
    HIT_COM_REFRESH = 9001,
    HIT_COM_TAB_LOGIN = 9002,
    HIT_COM_TAB_REG = 9003,
    HIT_COM_IN_USER = 9004,
    HIT_COM_IN_PASS = 9005,
    HIT_COM_AUTH_GO = 9006,
    HIT_COM_LOGOUT = 9007,
    HIT_COM_IN_POST = 9008,
    HIT_COM_POST_GO = 9009,
    HIT_COM_LIKE_BASE = 9100,
    HIT_COM_DEL_BASE = 9200,
    HIT_COM_TRANS_BASE = 9300,
    HIT_COM_REPLY_OPEN_BASE = 9400,
    HIT_COM_REPLY_IN = 9500,
    HIT_COM_REPLY_SEND = 9501,
    HIT_COM_REPLY_CANCEL = 9502,
    HIT_COM_REPLY_DEL_BASE = 9600,
    HIT_NAV_ONLINE = 9700,
    HIT_ONL_PLAY = 9701,
    HIT_ONL_SRV_TOGGLE = 9702,
    HIT_ONL_SRV_DIR = 9703,
    HIT_ONL_WHO_HOME = 9704,
    HIT_ONL_WHO_FRIENDS = 9705,
    HIT_ONL_WHO_ALL = 9706
};

static std::wstring ReadGameDirFromBase(const std::wstring& baseDir) {
    std::wstring fallback;
    std::wstring cfgPath = baseDir + L"\\game-dir.txt";
    HANDLE h = CreateFileW(cfgPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return fallback;

    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > 4096) {
        CloseHandle(h);
        return fallback;
    }
    std::string raw(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &raw[0], sz, &rd, nullptr);
    CloseHandle(h);
    raw.resize(rd);

    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF) {
        raw.erase(0, 3);
    }
    while (!raw.empty() && (raw.back() == '\r' || raw.back() == '\n' || raw.back() == ' ' || raw.back() == '\t' || raw.back() == '"')) {
        raw.pop_back();
    }
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t' || raw.front() == '"')) {
        raw.erase(0, 1);
    }
    if (raw.empty()) return fallback;

    int wlen = MultiByteToWideChar(CP_UTF8, 0, raw.c_str(), static_cast<int>(raw.size()), nullptr, 0);
    if (wlen <= 0) return fallback;
    std::wstring wdir(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, raw.c_str(), static_cast<int>(raw.size()), &wdir[0], wlen);
    while (!wdir.empty() && (wdir.back() == L'\\' || wdir.back() == L'/')) {
        wdir.pop_back();
    }
    return wdir.empty() ? fallback : wdir;
}

static HICON g_iconBig = nullptr;
static HICON g_iconSmall = nullptr;
static HANDLE g_singleMutex = nullptr;
static void ReleaseSingleInstanceMutex() {
    if (g_singleMutex) {
        CloseHandle(g_singleMutex);
        g_singleMutex = nullptr;
    }
}
static Image* g_heroImg = nullptr;
static Image* g_introImg = nullptr;
static Image* g_ytThumbImg = nullptr;
static Image* g_splashImg = nullptr;
static Image* g_logoImg = nullptr;
static Bitmap* g_heroCache = nullptr;
static int g_heroCacheW = 0, g_heroCacheH = 0;
static Bitmap* g_ytCache = nullptr;
static int g_ytCacheW = 0, g_ytCacheH = 0;

static void FreeRenderCaches() {
    if (g_heroCache) { delete g_heroCache; g_heroCache = nullptr; g_heroCacheW = 0; g_heroCacheH = 0; }
    if (g_ytCache) { delete g_ytCache; g_ytCache = nullptr; g_ytCacheW = 0; g_ytCacheH = 0; }
}

static void EnsureHeroCache(int w, int h) {
    if (w <= 4 || h <= 4) return;
    if (g_heroCache && g_heroCacheW == w && g_heroCacheH == h) return;
    if (g_heroCache) { delete g_heroCache; g_heroCache = nullptr; }
    g_heroCache = new Bitmap(w, h, PixelFormat32bppPARGB);
    g_heroCacheW = w;
    g_heroCacheH = h;
    Graphics cg(g_heroCache);
    cg.SetSmoothingMode(SmoothingModeAntiAlias);
    cg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    cg.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    REAL pw = static_cast<REAL>(w), heroH = static_cast<REAL>(h);
    if (g_heroImg) {
        REAL iw = static_cast<REAL>(g_heroImg->GetWidth());
        REAL ih = static_cast<REAL>(g_heroImg->GetHeight());
        if (iw > 0.0f && ih > 0.0f) {
            REAL sc = std::max(pw / iw, heroH / ih);
            REAL dw = iw * sc, dh = ih * sc;
            REAL dx = (pw - dw) * 0.85f;
            REAL dy = (heroH - dh) * 0.50f;
            cg.DrawImage(g_heroImg, RectF(dx, dy, dw, dh), 0.0f, 0.0f, iw, ih, UnitPixel);
        }
    } else {
        SolidBrush fbHero(Color(255, 14, 17, 24));
        cg.FillRectangle(&fbHero, 0.0f, 0.0f, pw, heroH);
    }
    LinearGradientBrush scrimL(PointF(0.0f, 0.0f), PointF(pw * 0.56f, 0.0f),
                               Color(246, 10, 12, 18), Color(16, 10, 12, 18));
    cg.FillRectangle(&scrimL, 0.0f, 0.0f, pw * 0.56f, heroH);
    LinearGradientBrush scrimB(PointF(0.0f, heroH * 0.58f), PointF(0.0f, heroH),
                               Color(0, 10, 12, 18), Color(175, 10, 12, 18));
    cg.FillRectangle(&scrimB, 0.0f, heroH * 0.58f, pw, heroH * 0.42f);
}

static void EnsureYtCache(int w, int h) {
    if (w <= 4 || h <= 4) return;
    if (g_ytCache && g_ytCacheW == w && g_ytCacheH == h) return;
    if (g_ytCache) { delete g_ytCache; g_ytCache = nullptr; }
    g_ytCache = new Bitmap(w, h, PixelFormat32bppPARGB);
    g_ytCacheW = w;
    g_ytCacheH = h;
    Graphics cg(g_ytCache);
    cg.SetSmoothingMode(SmoothingModeAntiAlias);
    cg.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    REAL rw = static_cast<REAL>(w), rh = static_cast<REAL>(h);
    if (g_ytThumbImg) {
        REAL iw = static_cast<REAL>(g_ytThumbImg->GetWidth());
        REAL ih = static_cast<REAL>(g_ytThumbImg->GetHeight());
        REAL sc = std::max(rw / iw, rh / ih);
        REAL dw = iw * sc, dh = ih * sc;
        cg.DrawImage(g_ytThumbImg, RectF((rw - dw) * 0.5f, (rh - dh) * 0.5f, dw, dh), 0.0f, 0.0f, iw, ih, UnitPixel);
    } else {
        SolidBrush fb(Color(255, 22, 26, 36));
        cg.FillRectangle(&fb, 0.0f, 0.0f, rw, rh);
    }
    LinearGradientBrush vig(PointF(0.0f, rh * 0.35f), PointF(0.0f, rh),
                            Color(30, 8, 10, 15), Color(225, 8, 10, 15));
    cg.FillRectangle(&vig, 0.0f, rh * 0.35f, rw, rh * 0.65f);
}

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

// Pre-rendered screen-sized caches for 0-lag BitBlt
static HDC     g_bgMenuDc = nullptr;
static HBITMAP g_bgMenuBmp = nullptr;
static HDC     g_bgLoadDc = nullptr;
static HBITMAP g_bgLoadBmp = nullptr;
static HDC     g_backDc = nullptr;
static HBITMAP g_backBmp = nullptr;

static HANDLE g_launcherProc = nullptr;
static FILETIME g_launchTime{};  // play.log bu oyunun mu, eski mi
static ULONGLONG g_startTick = 0;
static ULONGLONG g_firstGameWndTick = 0;
static ULONGLONG g_enteredGameTick = 0;
static DWORD g_foundPid = 0;
static HWND g_foundLarpWnd = nullptr;
static HWND g_mainHwnd = nullptr;
static bool g_sentSpaceFallback = false;
static bool g_refocusedGame = false;
static float g_animPhase = 0.0f;
static int g_tickCount = 0;

static UiState g_uiState = UI_SELECT;
static int g_scrW = 1920;
static int g_scrH = 1080;
static int g_fixedW = 1420;
static int g_fixedH = 840;
static REAL g_scale = 1.0f;

static std::wstring g_baseDir;
static std::wstring g_savesLiveDir;
static std::wstring g_kozSavesDir;
static std::wstring g_activeFile;
static std::wstring g_playLogErr;
static std::wstring g_activeProfile;
static std::wstring g_toastMsg;
static ULONGLONG g_toastExpireTick = 0;
static std::wstring g_loadText = L"Y\u00FCkleniyor...";
static std::wstring g_loadSuffix;
static bool g_loadDismissReq = false;
static bool g_langOpen = false;  // dil secici acik
static bool g_playMenuOpen = false;
static bool g_updPopOpen = false;
static constexpr UINT WM_KZ_PREP_PROGRESS = WM_APP + 21;
static constexpr UINT WM_KZ_PREP_DONE = WM_APP + 22;

struct ShaderPrepState {
    CRITICAL_SECTION cs{};
    bool csInit = false;
    bool active = false;
    bool launchAfter = false;
    bool cancelReq = false;
    int done = 0;
    int total = 0;
    int filesScanned = 0;
    int uniqueShaders = 0;
    double ratePerSec = 0.0;
    int etaSec = -1;
    std::wstring phaseText;
    std::wstring detailText;
    std::vector<float> rateHistory;
    HANDLE hProc = nullptr;
    HANDLE hThread = nullptr;

    void EnsureLock() {
        if (!csInit) {
            InitializeCriticalSection(&cs);
            csInit = true;
        }
    }
};
static ShaderPrepState g_prep;
static int g_pendingLaunchIdx = -1;
static bool g_prelaunchDismissed = false;
static bool g_prelaunchFixing = false;
static unsigned long long g_prelaunchRamGB = 0, g_prelaunchCommitGB = 0;
static int g_prelaunchIdx = 0;

static std::vector<ProfileInfo> g_profiles;
static int g_selectedIdx = 0;
static int g_scrollOffset = 0;
static int g_cardsVis = 5;  // altta ayni anda gorunen profil karti sayisi (ekran genisligine gore)
static void EnsureSelVisible() {
    int total = static_cast<int>(g_profiles.size());
    if (g_selectedIdx < g_scrollOffset) g_scrollOffset = g_selectedIdx;
    if (g_selectedIdx >= g_scrollOffset + g_cardsVis) g_scrollOffset = g_selectedIdx - g_cardsVis + 1;
    g_scrollOffset = std::max(0, std::min(g_scrollOffset, std::max(0, total - g_cardsVis)));
}
static int g_hoverId = HIT_NONE;
static int g_pressedId = HIT_NONE;
static kzfx::AnimState g_animUi;
static bool g_introActive = true;
static ULONGLONG g_introStartTick = 0;
static constexpr ULONGLONG kIntroMs = 2200;
static LARGE_INTEGER g_animPrevQpc{}, g_animFreqQpc{};
static bool g_timerHiRes = false;
static void StopHiResTimer() {
    if (g_timerHiRes) {
        timeEndPeriod(1);
        g_timerHiRes = false;
    }
}
static void StartUiAnim(HWND hwnd) {
    if (!hwnd) return;
    if (g_animFreqQpc.QuadPart == 0) QueryPerformanceFrequency(&g_animFreqQpc);
    if (!g_timerHiRes) {
        timeBeginPeriod(1);
        g_timerHiRes = true;
    }
    QueryPerformanceCounter(&g_animPrevQpc);
    SetTimer(hwnd, 4, 10, nullptr);
}
static std::vector<HitZone> g_hitZones;
static std::vector<std::pair<long long, long long>> g_replyDelMap;
static std::wstring g_newNameBuf;
static DWORD g_lastClickTick = 0;
static int g_lastClickIdx = -1;

// KAYIT BUL: bilgisayardaki diger hikaye kayitlari (arka planda taranir, kaynaklara yazilmaz)
#define WM_KZ_SCAN_DONE (WM_APP + 40)
struct ScanJob {
    HWND hwnd;
    std::wstring base, game, picked;
    bool autoOpen;
    std::vector<kzs::Found> res;
};
static std::vector<kzs::Found> g_found;
static bool g_scanBusy = false;
static int g_importScroll = 0;
static int g_importVis = 5;
static std::wstring g_backupRoot;
// Hazir %100 hikaye (kurulum paketinde: kozmos\\hazir-hikayeler\\yuzde-100). Yeni Hikaye penceresinde secilebilir.
static bool g_newFrom100 = false;
static int g_has100 = -1;
static std::wstring Bundle100() { return g_baseDir + L"\\kozmos\\hazir-hikayeler\\yuzde-100"; }
static bool Has100() {
    if (g_has100 < 0) g_has100 = kzs::HasStory(Bundle100()) ? 1 : 0;
    return g_has100 == 1;
}  // data\7952987A\kozmos-backup (donen yedekler + silinen profiller)

struct EnumCtx {
    DWORD pid;
    HWND hwnd;
};

static BOOL CALLBACK FindMainWndProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumCtx*>(lParam);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == ctx->pid && IsWindowVisible(hwnd) && GetWindow(hwnd, GW_OWNER) == nullptr) {
        RECT r = {};
        if (GetWindowRect(hwnd, &r) && (r.right - r.left) > 100 && (r.bottom - r.top) > 100) {
            ctx->hwnd = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

static HWND FindWindowForPid(DWORD pid) {
    if (!pid) return nullptr;
    EnumCtx ctx{pid, nullptr};
    EnumWindows(FindMainWndProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.hwnd;
}

static DWORD FindLarpPid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD found = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"vodka.exe") == 0 || _wcsicmp(pe.szExeFile, L"larp.exe") == 0) {
                found = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

static void ApplyIconsToWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    DWORD_PTR res = 0;
    if (g_iconBig) {
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_iconBig), SMTO_ABORTIFHUNG, 250, &res);
        SetClassLongPtrW(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(g_iconBig));
    }
    if (g_iconSmall) {
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_iconSmall), SMTO_ABORTIFHUNG, 250, &res);
        SetClassLongPtrW(hwnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(g_iconSmall));
    }
}

static void SendLeftClickFallback() {
    INPUT inps[2]{};
    inps[0].type = INPUT_MOUSE;
    inps[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inps[1].type = INPUT_MOUSE;
    inps[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, inps, sizeof(INPUT));
}

static void FocusGameWindowDirectly(HWND gameWnd, DWORD gamePid) {
    if (!gameWnd || !IsWindow(gameWnd)) return;
    AllowSetForegroundWindow(gamePid);

    DWORD curTid = GetCurrentThreadId();
    DWORD gameTid = GetWindowThreadProcessId(gameWnd, nullptr);
    bool attached = false;
    if (gameTid != 0 && gameTid != curTid) {
        attached = (AttachThreadInput(curTid, gameTid, TRUE) != FALSE);
    }

    if (IsIconic(gameWnd)) {
        ShowWindow(gameWnd, SW_SHOWNOACTIVATE);
    } else {
        ShowWindow(gameWnd, SW_SHOW);
    }
    BringWindowToTop(gameWnd);
    SetForegroundWindow(gameWnd);
    SetActiveWindow(gameWnd);
    SetFocus(gameWnd);

    if (attached) {
        AttachThreadInput(curTid, gameTid, FALSE);
    }

    RECT r{};
    if (GetWindowRect(gameWnd, &r) && (r.right - r.left) > 100 && (r.bottom - r.top) > 100) {
        SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2);
    }
    if (GetForegroundWindow() != gameWnd) {
        SendLeftClickFallback();
        SetForegroundWindow(gameWnd);
    }
}

static void SendVirtualKeyPulse(WORD vk) {
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    INPUT downInp{};
    downInp.type = INPUT_KEYBOARD;
    downInp.ki.wVk = vk;
    downInp.ki.wScan = static_cast<WORD>(scan);

    INPUT upInp{};
    upInp.type = INPUT_KEYBOARD;
    upInp.ki.wVk = vk;
    upInp.ki.wScan = static_cast<WORD>(scan);
    upInp.ki.dwFlags = KEYEVENTF_KEYUP;

    SendInput(1, &downInp, sizeof(INPUT));
    Sleep(45);
    SendInput(1, &upInp, sizeof(INPUT));
}

static bool InspectPlayLogErr(int& outBeingMade, int& outDraws) {
    outBeingMade = -1;
    outDraws = 0;
    HANDLE h = CreateFileW(
        g_playLogErr.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (h == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fsz{};
    if (!GetFileSizeEx(h, &fsz) || fsz.QuadPart <= 0) {
        CloseHandle(h);
        return false;
    }
    LONGLONG toRead = std::min<LONGLONG>(8192, fsz.QuadPart);
    LARGE_INTEGER offset{};
    offset.QuadPart = fsz.QuadPart - toRead;
    SetFilePointerEx(h, offset, nullptr, FILE_BEGIN);

    std::string tail(static_cast<size_t>(toRead), '\0');
    DWORD read = 0;
    ReadFile(h, &tail[0], static_cast<DWORD>(toRead), &read, nullptr);
    CloseHandle(h);
    tail.resize(read);

    // Parse last " draws/frame"
    size_t dp = tail.rfind(" draws/frame");
    if (dp != std::string::npos && dp > 0) {
        size_t s = dp;
        while (s > 0 && tail[s - 1] >= '0' && tail[s - 1] <= '9') --s;
        if (s < dp) outDraws = std::atoi(tail.substr(s, dp - s).c_str());
    }

    // Parse last "without a host pipeline (<N> being made)"
    size_t bp = tail.rfind(" being made)");
    if (bp != std::string::npos && bp > 0) {
        size_t s = bp;
        while (s > 0 && tail[s - 1] >= '0' && tail[s - 1] <= '9') --s;
        if (s < bp) {
            outBeingMade = std::atoi(tail.substr(s, bp - s).c_str());
            return true;
        }
    }
    return false;
}

static void EnsureDirTree(const std::wstring& path) {
    if (path.empty()) return;
    size_t pos = 0;
    while ((pos = path.find(L'\\', pos + 1)) != std::wstring::npos) {
        std::wstring sub = path.substr(0, pos);
        if (sub.size() > 2) CreateDirectoryW(sub.c_str(), nullptr);
    }
    CreateDirectoryW(path.c_str(), nullptr);
}

static bool DirHasAnyFile(const std::wstring& dir) {
    if (GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return false;
    bool has = false;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (DirHasAnyFile(dir + L"\\" + fd.cFileName)) { has = true; break; }
        } else {
            has = true; break;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return has;
}

static ULONGLONG GetLatestWriteTime(const std::wstring& dir) {
    ULONGLONG newest = 0;
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        ULONGLONG t = (static_cast<ULONGLONG>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ULONGLONG sub = GetLatestWriteTime(dir + L"\\" + fd.cFileName);
            if (sub > newest) newest = sub;
        } else {
            if (t > newest) newest = t;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return newest;
}

static bool ClearDirContents(const std::wstring& dir) {
    if (GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES) return true;
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return true;
    bool ok = true;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring item = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!ClearDirContents(item)) ok = false;
            SetFileAttributesW(item.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (!RemoveDirectoryW(item.c_str())) ok = false;
        } else {
            SetFileAttributesW(item.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (!DeleteFileW(item.c_str())) ok = false;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return ok;
}

static bool DeleteDirRecursive(const std::wstring& dir) {
    if (GetFileAttributesW(dir.c_str()) == INVALID_FILE_ATTRIBUTES) return true;
    bool ok = ClearDirContents(dir);
    SetFileAttributesW(dir.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!RemoveDirectoryW(dir.c_str())) ok = false;
    return ok;
}

static bool CopyDirRecursive(const std::wstring& src, const std::wstring& dst) {
    EnsureDirTree(dst);
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((src + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring sItem = src + L"\\" + fd.cFileName;
        std::wstring dItem = dst + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!CopyDirRecursive(sItem, dItem)) ok = false;
        } else {
            if (!CopyFileW(sItem.c_str(), dItem.c_str(), FALSE)) ok = false;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return ok;
}

static std::wstring ReadActiveProfile() {
    HANDLE h = CreateFileW(g_activeFile.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return L"";
    char buf[512] = {};
    DWORD read = 0;
    ReadFile(h, buf, sizeof(buf) - 1, &read, nullptr);
    CloseHandle(h);
    if (read == 0) return L"";
    int off = (read >= 3 && static_cast<unsigned char>(buf[0]) == 0xEF && static_cast<unsigned char>(buf[1]) == 0xBB && static_cast<unsigned char>(buf[2]) == 0xBF) ? 3 : 0;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, buf + off, static_cast<int>(read - off), nullptr, 0);
    if (wlen <= 0) return L"";
    std::wstring res(wlen, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, buf + off, static_cast<int>(read - off), &res[0], wlen);
    while (!res.empty() && (res.back() == L'\r' || res.back() == L'\n' || res.back() == L' ' || res.back() == L'\t')) {
        res.pop_back();
    }
    return res;
}

static void WriteActiveProfile(const std::wstring& name) {
    EnsureDirTree(g_kozSavesDir);
    int len = WideCharToMultiByte(CP_UTF8, 0, name.c_str(), static_cast<int>(name.size()), nullptr, 0, nullptr, nullptr);
    std::string utf8(len > 0 ? len : 0, '\0');
    if (len > 0) WideCharToMultiByte(CP_UTF8, 0, name.c_str(), static_cast<int>(name.size()), &utf8[0], len, nullptr, nullptr);
    HANDLE h = CreateFileW(g_activeFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (!utf8.empty()) WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        CloseHandle(h);
    }
    g_activeProfile = name;
}

// Canli kaydi aktif profile kopyalar. Once gecici klasore kopyalanir, sonra yer degistirilir: yarim kalan bir
// kopya profili bozamaz. Basarili olunca degisen profilin donen yedegi alinir (kozmos-backup, son 5).
static bool SyncLiveToProfile(const std::wstring& profileName) {
    if (profileName.empty()) return true;
    if (!DirHasAnyFile(g_savesLiveDir)) return true;
    std::wstring dst = g_kozSavesDir + L"\\" + profileName;
    // profil klasoru disaridan silinmisse yeniden olustur: canlidaki ilerleme sahipsiz kalmasin
    if (GetFileAttributesW(dst.c_str()) == INVALID_FILE_ATTRIBUTES) EnsureDirTree(dst);
    std::wstring tmp = g_baseDir + L"\\data\\7952987A\\kozmos-tmp\\sync", old = tmp + L"-eski";
    kzs::DeleteTree(tmp);
    kzs::DeleteTree(old);
    if (!CopyDirRecursive(g_savesLiveDir, tmp)) { kzs::DeleteTree(tmp); return false; }
    bool ok = true;
    if (MoveFileExW(dst.c_str(), old.c_str(), 0)) {
        if (!MoveFileExW(tmp.c_str(), dst.c_str(), 0)) {
            MoveFileExW(old.c_str(), dst.c_str(), 0);  // eski haline geri koy
            ok = false;
        }
    } else {
        ok = CopyDirRecursive(tmp, dst);  // profil klasoru kullanimda: yerinde kopyala
    }
    kzs::DeleteTree(tmp);
    kzs::DeleteTree(old);
    if (ok && !g_backupRoot.empty()) kzs::Backup(dst, g_backupRoot, profileName);
    return ok;
}

static std::wstring FormatFileTimeTr(ULONGLONG ftVal) {
    if (ftVal == 0) return T(L"Yeni Hik\u00E2ye (1. G\u00F6revden Ba\u015Flar)");
    FILETIME ft{static_cast<DWORD>(ftVal & 0xFFFFFFFFULL), static_cast<DWORD>(ftVal >> 32)};
    FILETIME lft{};
    SYSTEMTIME st{};
    FileTimeToLocalFileTime(&ft, &lft);
    FileTimeToSystemTime(&lft, &st);
    wchar_t buf[64] = {};
    wsprintfW(buf, T(L"Son oyun: %02d.%02d.%04d  %02d:%02d"), st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
    return buf;
}

static void LoadProfiles(const std::wstring& selectName = L"") {
    g_profiles.clear();
    EnsureDirTree(g_kozSavesDir);
    g_activeProfile = ReadActiveProfile();

    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW((g_kozSavesDir + L"\\*").c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            ProfileInfo pi;
            pi.name = fd.cFileName;
            std::wstring dir = g_kozSavesDir + L"\\" + pi.name;
            pi.isEmpty = !DirHasAnyFile(dir);
            pi.lastWrite = pi.isEmpty ? 0 : GetLatestWriteTime(dir);
            pi.subText = pi.isEmpty ? T(L"Yeni Hik\u00E2ye (1. G\u00F6revden Ba\u015Flar)") : FormatFileTimeTr(pi.lastWrite);
            pi.isActive = (!g_activeProfile.empty() && _wcsicmp(pi.name.c_str(), g_activeProfile.c_str()) == 0);
            g_profiles.push_back(pi);
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    if (g_profiles.empty() && DirHasAnyFile(g_savesLiveDir)) {
        std::wstring defName = L"Ana Hikaye";
        CopyDirRecursive(g_savesLiveDir, g_kozSavesDir + L"\\" + defName);
        WriteActiveProfile(defName);
        LoadProfiles(defName);
        return;
    }

    std::sort(g_profiles.begin(), g_profiles.end(), [](const ProfileInfo& a, const ProfileInfo& b) {
        if (a.isActive != b.isActive) return a.isActive > b.isActive;
        if (a.lastWrite != b.lastWrite) return a.lastWrite > b.lastWrite;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });

    if (g_activeProfile.empty() && !g_profiles.empty()) {
        g_profiles[0].isActive = true;
        WriteActiveProfile(g_profiles[0].name);
    }

    g_selectedIdx = 0;
    if (!selectName.empty()) {
        for (int i = 0; i < static_cast<int>(g_profiles.size()); ++i) {
            if (_wcsicmp(g_profiles[i].name.c_str(), selectName.c_str()) == 0) {
                g_selectedIdx = i;
                break;
            }
        }
    }
    g_scrollOffset = 0;
    EnsureSelVisible();
}

static void ShowToast(const std::wstring& msg) {
    g_toastMsg = msg;
    g_toastExpireTick = GetTickCount64() + 3000;
}

static void AddRoundRectPath(GraphicsPath& gp, REAL x, REAL y, REAL w, REAL h, REAL r) {
    REAL d = r * 2.0f;
    if (d > w) d = w;
    if (d > h) d = h;
    gp.AddArc(x, y, d, d, 180.0f, 90.0f);
    gp.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    gp.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    gp.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    gp.CloseFigure();
}

static void DrawRoundFilled(Graphics& g, REAL x, REAL y, REAL w, REAL h, REAL r, const Brush& br, const Pen* pen = nullptr) {
    GraphicsPath gp;
    AddRoundRectPath(gp, x, y, w, h, r);
    g.FillPath(&br, &gp);
    if (pen) g.DrawPath(pen, &gp);
}

#include "kz_ui_draw.inc"  // Kozmos gorunumu: renkler, dugmeler, yazi yardimcilari
#include "kz_scene.inc"    // arka plan onbellegi

static void CompleteGameHandoff(HWND hwnd, HWND larpWnd, DWORD larpPid) {
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    g_foundPid = larpPid;
    g_foundLarpWnd = larpWnd;
    ApplyIconsToWindow(larpWnd);

    // Hide Kozmos IMMEDIATELY so it never sits in front of the game window
    ShowWindow(hwnd, SW_HIDE);
    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, (ex & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW);

    // Hand foreground focus + cursor cleanly to the game window
    FocusGameWindowDirectly(larpWnd, larpPid);

    g_enteredGameTick = GetTickCount64();
    g_sentSpaceFallback = true;
    g_loadDismissReq = false;
    g_uiState = UI_WATCHING_GAME;
    KillTimer(hwnd, 1);
    SetTimer(hwnd, 1, 500, nullptr);
}

static bool PollPlayLogBootStatus(const std::wstring& logPath, const FILETIME& launchTime,
                                  std::wstring& outStatusKey, std::wstring& outSuffix, bool& outVisuallyReady) {
    outVisuallyReady = false;
    outSuffix.clear();
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &fad)) return false;
    if (CompareFileTime(&fad.ftLastWriteTime, &launchTime) < 0) return false;

    HANDLE h = CreateFileW(logPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    constexpr LONGLONG kTail = 16384;
    if (sz.QuadPart > kTail) {
        LARGE_INTEGER off{};
        off.QuadPart = sz.QuadPart - kTail;
        SetFilePointerEx(h, off, nullptr, FILE_BEGIN);
    }
    DWORD want = static_cast<DWORD>(sz.QuadPart > kTail ? kTail : (sz.QuadPart > 0 ? sz.QuadPart : 0));
    std::string tail;
    if (want > 0) {
        tail.resize(want);
        DWORD rd = 0;
        if (!ReadFile(h, &tail[0], want, &rd, nullptr)) rd = 0;
        tail.resize(rd);
    }
    CloseHandle(h);
    if (tail.empty()) return false;

    if (tail.find("startup queue drained") != std::string::npos ||
        tail.find("render phases are built") != std::string::npos ||
        tail.find("DLSS: feature made") != std::string::npos) {
        outVisuallyReady = true;
        outStatusKey = L"Oyun haz\u0131rlan\u0131yor...";
        return true;
    }

    // Check if scene draws >= 6 (account picker / splash / world active)
    size_t dfPos = tail.rfind(" draws/frame");
    if (dfPos != std::string::npos && dfPos > 12) {
        size_t s = dfPos;
        while (s > 0 && tail[s - 1] >= '0' && tail[s - 1] <= '9') --s;
        if (s < dfPos) {
            int draws = atoi(tail.c_str() + s);
            if (draws >= 6) {
                outVisuallyReady = true;
                outStatusKey = L"Oyun haz\u0131rlan\u0131yor...";
                return true;
            }
        }
    }

    // Check shader pipeline countdown
    size_t bmPos = tail.rfind(" being made)");
    if (bmPos != std::string::npos && bmPos > 8) {
        size_t s = bmPos;
        while (s > 0 && tail[s - 1] >= '0' && tail[s - 1] <= '9') --s;
        if (s < bmPos) {
            int rem = atoi(tail.c_str() + s);
            if (rem > 0) {
                outStatusKey = L"Shader \u00F6nbelle\u011Fi do\u011Frulan\u0131yor...";
                outSuffix = L" (" + std::to_wstring(rem) + L")";
                return true;
            }
        }
    }

    if (tail.find("selected hardware adapter") != std::string::npos &&
        tail.find("Streamline: on") == std::string::npos) {
        outStatusKey = L"Grafik s\u00FCr\u00FCc\u00FCs\u00FC ve DLSS haz\u0131rlan\u0131yor...";
        return true;
    }

    outStatusKey = L"Oyun motoru ba\u015Flat\u0131l\u0131yor...";
    return true;
}

static bool g_launchOnlineMode = false;
static void ReadLaunchPrefs(bool& seriesS, bool& intro);
static void EnsureDublajDemoUpToDate();
static void LaunchWithProfile(HWND hwnd, int profileIdx) {
    if (profileIdx >= 0 && profileIdx < static_cast<int>(g_profiles.size())) {
        const std::wstring targetName = g_profiles[profileIdx].name;
        std::wstring srcDir = g_kozSavesDir + L"\\" + targetName;
        if (_wcsicmp(targetName.c_str(), g_activeProfile.c_str()) != 0) {
            // once mevcut ilerleme profiline kaydedilir; kaydedilemezse hicbir sey silinmez
            if (!SyncLiveToProfile(g_activeProfile)) {
                ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
                InvalidateRect(hwnd, nullptr, FALSE);
                return;
            }
            EnsureDirTree(g_savesLiveDir);
            ClearDirContents(g_savesLiveDir);
            if (DirHasAnyFile(srcDir) && !CopyDirRecursive(srcDir, g_savesLiveDir)) {
                ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
                InvalidateRect(hwnd, nullptr, FALSE);
                return;
            }
            WriteActiveProfile(targetName);
        } else if (g_profiles[profileIdx].isEmpty) {
            // ayni profil ve klasoru bos: canlidaki ilerleme bu profile ait (henuz kopyalanmamis), silinmez
            SyncLiveToProfile(g_activeProfile);
        } else if (!DirHasAnyFile(g_savesLiveDir)) {
            // aktif profilin canli kopyasi yok (ice aktarilan / ilk secilen): kaldigi yerden devam etsin
            EnsureDirTree(g_savesLiveDir);
            CopyDirRecursive(srcDir, g_savesLiveDir);
        }
    }

    g_uiState = UI_LOADING;
    g_loadText = L"Oyun motoru ba\u015Flat\u0131l\u0131yor...";
    g_loadSuffix.clear();
    g_loadDismissReq = false;
    g_hoverId = HIT_NONE;
    g_pressedId = HIT_NONE;
    InvalidateRect(hwnd, nullptr, FALSE);
    UpdateWindow(hwnd);

    std::wstring asiNew = g_baseDir + L"\\mods\\KozmosKeys.asi.new";
    std::wstring asiDst = g_baseDir + L"\\mods\\KozmosKeys.asi";
    if (GetFileAttributesW(asiNew.c_str()) != INVALID_FILE_ATTRIBUTES) {
        MoveFileExW(asiNew.c_str(), asiDst.c_str(), MOVEFILE_REPLACE_EXISTING);
    }

    std::wstring vodkaLaunch = g_baseDir + L"\\vodka\\launch-vodka.ps1";
    bool useVodka = (GetFileAttributesW(vodkaLaunch.c_str()) != INVALID_FILE_ATTRIBUTES);
    std::wstring launchPs1 = useVodka ? vodkaLaunch : (g_baseDir + L"\\bin\\launch.ps1");
    bool prefSeriesS = false, prefIntro = true;
    ReadLaunchPrefs(prefSeriesS, prefIntro);
    const wchar_t* consoleSwitch = useVodka ? (prefSeriesS ? L"-SeriesS" : L"-SeriesX") : L"-SeriesS";
    // Include -Intro so the official GTA VI intro animation plays cleanly
    bool isOnlineLaunch = g_launchOnlineMode;
    g_launchOnlineMode = false;
    if (!isOnlineLaunch) {
        EnsureDublajDemoUpToDate();
    }
    wchar_t cmdLine[1024] = {};
    wsprintfW(
        cmdLine,
        L"\"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe\" -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%s\" %s%s%s",
        launchPs1.c_str(),
        consoleSwitch,
        prefIntro ? L" -Intro" : L"",
        isOnlineLaunch ? L" -Online" : L""
    );

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (isOnlineLaunch) {
        SetEnvironmentVariableW(L"SIXM_LAUNCH_JOIN", L"1");
        SetEnvironmentVariableW(L"VODKA_PLAY_ONLINE", L"1");
    }
    BOOL created = CreateProcessW(nullptr, cmdLine, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, g_baseDir.c_str(), &si, &pi);
    if (isOnlineLaunch) {
        SetEnvironmentVariableW(L"SIXM_LAUNCH_JOIN", nullptr);
        SetEnvironmentVariableW(L"VODKA_PLAY_ONLINE", nullptr);
    }
    if (!created) {
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        MessageBoxW(hwnd, L"PowerShell ba\u015Flat\u0131lamad\u0131!", L"KOZMOS \u2022 GTA VI", MB_OK | MB_ICONERROR);
        DestroyWindow(hwnd);
        return;
    }
    CloseHandle(pi.hThread);
    g_launcherProc = pi.hProcess;
    GetSystemTimeAsFileTime(&g_launchTime);
    g_startTick = GetTickCount64();
    g_firstGameWndTick = 0;
    g_refocusedGame = false;
    SetTimer(hwnd, 1, 33, nullptr);
}

static void CreateAndStartNewProfile(HWND hwnd) {
    std::wstring cleaned = g_newNameBuf;
    while (!cleaned.empty() && cleaned.front() == L' ') cleaned.erase(cleaned.begin());
    while (!cleaned.empty() && cleaned.back() == L' ') cleaned.pop_back();
    bool from100 = g_newFrom100 && Has100();
    if (cleaned.empty() && from100) cleaned = kzs::UniqueName(g_kozSavesDir, T(L"Y\u00FCzde 100 Hik\u00E2ye"));
    if (cleaned.empty()) {
        ShowToast(T(L"L\u00FCtfen bir hik\u00E2ye ad\u0131 yaz!"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    for (const auto& p : g_profiles) {
        if (_wcsicmp(p.name.c_str(), cleaned.c_str()) == 0) {
            ShowToast(T(L"Bu isimde bir kay\u0131t zaten var!"));
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
    }

    if (!SyncLiveToProfile(g_activeProfile)) {
        ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    std::wstring newDir = g_kozSavesDir + L"\\" + cleaned;
    EnsureDirTree(newDir);
    if (from100 && !kzs::CopyTree(Bundle100(), newDir)) {
        kzs::DeleteTree(newDir);
        ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    EnsureDirTree(g_savesLiveDir);
    ClearDirContents(g_savesLiveDir);
    WriteActiveProfile(cleaned);
    LoadProfiles(cleaned);
    LaunchWithProfile(hwnd, 0);
}

static void ConfirmDeleteProfile(HWND hwnd) {
    if (g_selectedIdx < 0 || g_selectedIdx >= static_cast<int>(g_profiles.size())) {
        g_uiState = UI_SELECT;
        return;
    }
    if (g_profiles.size() <= 1) {
        g_uiState = UI_SELECT;
        ShowToast(T(L"Son kalan hik\u00E2ye profili silinemez."));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    const std::wstring delName = g_profiles[g_selectedIdx].name;
    bool wasActive = (_wcsicmp(delName.c_str(), g_activeProfile.c_str()) == 0);
    // silinen profil cop kutusuna tasinir (kozmos-backup\_silinen); KAYIT BUL ile geri getirilebilir
    if ((wasActive && !SyncLiveToProfile(delName)) || !kzs::Trash(g_kozSavesDir + L"\\" + delName, g_backupRoot, delName)) {
        g_uiState = UI_SELECT;
        ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    if (wasActive) {
        ClearDirContents(g_savesLiveDir);
        g_activeProfile.clear();
    }
    LoadProfiles();
    if (wasActive && !g_profiles.empty()) {
        WriteActiveProfile(g_profiles[0].name);
        std::wstring src = g_kozSavesDir + L"\\" + g_profiles[0].name;
        if (DirHasAnyFile(src)) CopyDirRecursive(src, g_savesLiveDir);
        LoadProfiles(g_profiles[0].name);
    }
    g_uiState = UI_SELECT;
    ShowToast(T(L"Silindi: ") + delName);
    InvalidateRect(hwnd, nullptr, FALSE);
}

// ------------------------------------------------------------------ KAYIT BUL
static DWORD WINAPI ScanThread(LPVOID p) {
    ScanJob* j = static_cast<ScanJob*>(p);
    j->res = j->picked.empty() ? kzs::Scan(j->base, j->game) : kzs::ScanFolder(j->picked, j->base);
    kzs::MarkKnown(j->res, g_kozSavesDir, g_savesLiveDir);
    PostMessageW(j->hwnd, WM_KZ_SCAN_DONE, 0, reinterpret_cast<LPARAM>(j));
    return 0;
}
static void StartScan(HWND hwnd, const std::wstring& picked, bool autoOpen) {
    if (g_scanBusy) return;
    ScanJob* j = new ScanJob{hwnd, g_baseDir, ReadGameDirFromBase(g_baseDir), picked, autoOpen, {}};
    g_scanBusy = true;
    HANDLE t = CreateThread(nullptr, 0, ScanThread, j, 0, nullptr);
    if (t) CloseHandle(t);
    else { g_scanBusy = false; delete j; }
}
static std::wstring SeenFile() { return g_baseDir + L"\\kozmos\\state\\kayit-bul.txt"; }
static int UnknownCount() {
    int n = 0;
    for (auto& f : g_found) if (!f.known && f.kind != kzs::K_TRASH) n++;
    return n;
}
// Daha once gosterilmemis yeni bir kayit var mi (varsa liste acilista bir kez kendiliginden acilir)
static bool HasUnseen() {
    std::string seen = kzs::ReadSmall(SeenFile());
    for (auto& f : g_found)
        if (!f.known && f.kind != kzs::K_TRASH && seen.find(kzs::Hex(f.fp)) == std::string::npos) return true;
    return false;
}
static void MarkSeen() {
    std::string seen = kzs::ReadSmall(SeenFile());
    for (auto& f : g_found)
        if (!f.known && seen.find(kzs::Hex(f.fp)) == std::string::npos) seen += kzs::Hex(f.fp) + "\n";
    while (seen.size() > 3400) {  // en eskiler atilir (satir satir)
        size_t nl = seen.find('\n');
        seen.erase(0, nl == std::string::npos ? seen.size() : nl + 1);
    }
    kzs::WriteSmall(SeenFile(), seen);
}
static void CloseImport() {
    MarkSeen();
    g_uiState = UI_SELECT;
    g_hoverId = HIT_NONE;
}
static bool ImportFound(int i, bool quiet = false) {
    if (i < 0 || i >= static_cast<int>(g_found.size()) || g_found[i].known) return false;
    kzs::Found& f = g_found[i];
    std::wstring nm = kzs::UniqueName(g_kozSavesDir, kzs::ProfileNameFor(f));
    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    bool ok = kzs::Import(f, g_baseDir + L"\\data\\7952987A", g_kozSavesDir, nm);
    if (ok) {
        f.known = true;
        LoadProfiles(nm);
        if (!quiet) ShowToast(T(L"Eklendi: ") + nm);
    } else if (!quiet) {
        ShowToast(T(L"Eklenemedi (dosyalar kopyalanamad\u0131)"));
    }
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    return ok;
}

static int Find100ProfileIdx() {
    uint64_t bFp = 0;
    int bSlots = 0;
    ULONGLONG bT = 0;
    bool haveB = kzs::StoryInfo(Bundle100(), bSlots, bT, bFp);
    for (int i = 0; i < static_cast<int>(g_profiles.size()); ++i) {
        const std::wstring& nm = g_profiles[i].name;
        if (_wcsicmp(nm.c_str(), L"Yuzde 100 Hikaye") == 0 ||
            _wcsicmp(nm.c_str(), L"Y\u00FCzde 100 Hik\u00E2ye") == 0 ||
            _wcsicmp(nm.c_str(), L"%100 Hik\u00E2ye") == 0) {
            return i;
        }
        if (haveB) {
            int pSlots = 0;
            ULONGLONG pT = 0;
            uint64_t pFp = 0;
            if (kzs::StoryInfo(g_kozSavesDir + L"\\" + nm, pSlots, pT, pFp) && pFp == bFp) return i;
        }
    }
    return -1;
}
static void Install100Profile() {
    if (!Has100()) {
        ShowToast(T(L"%100 haz\u0131r kay\u0131t paketi bulunamad\u0131."));
        return;
    }
    if (Find100ProfileIdx() >= 0) {
        ShowToast(T(L"%100 Hik\u00E2ye zaten profillerinde y\u00FCkl\u00FC."));
        return;
    }
    kzs::Found f100;
    if (!kzs::StoryInfo(Bundle100(), f100.slots, f100.lastWrite, f100.fp)) {
        ShowToast(T(L"%100 haz\u0131r kay\u0131t paketi okunamad\u0131."));
        return;
    }
    f100.dir = Bundle100();
    f100.kind = kzs::K_PICKED;
    std::wstring nm = kzs::UniqueName(g_kozSavesDir, T(L"Y\u00FCzde 100 Hik\u00E2ye"));
    SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    bool ok = kzs::Import(f100, g_baseDir + L"\\data\\7952987A", g_kozSavesDir, nm);
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    if (ok) {
        LoadProfiles(nm);
        ShowToast(T(L"%100 Hik\u00E2ye y\u00FCklendi \u2714"));
    } else {
        ShowToast(T(L"Eklenemedi (dosyalar kopyalanamad\u0131)"));
    }
}
static void Remove100Profile() {
    int idx = Find100ProfileIdx();
    if (idx < 0 || idx >= static_cast<int>(g_profiles.size())) return;
    if (g_profiles.size() <= 1) {
        ShowToast(T(L"Son kalan hik\u00E2ye profili kald\u0131r\u0131lamaz."));
        return;
    }
    const std::wstring delName = g_profiles[idx].name;
    bool wasActive = (_wcsicmp(delName.c_str(), g_activeProfile.c_str()) == 0);
    if ((wasActive && !SyncLiveToProfile(delName)) || !kzs::Trash(g_kozSavesDir + L"\\" + delName, g_backupRoot, delName)) {
        ShowToast(T(L"Kay\u0131t kopyalanamad\u0131; kaybolmas\u0131n diye i\u015Flem durduruldu"));
        return;
    }
    if (wasActive) {
        ClearDirContents(g_savesLiveDir);
        g_activeProfile.clear();
    }
    LoadProfiles();
    if (wasActive && !g_profiles.empty()) {
        WriteActiveProfile(g_profiles[0].name);
        std::wstring src = g_kozSavesDir + L"\\" + g_profiles[0].name;
        if (DirHasAnyFile(src)) CopyDirRecursive(src, g_savesLiveDir);
        LoadProfiles(g_profiles[0].name);
    }
    ShowToast(T(L"%100 Hik\u00E2ye kald\u0131r\u0131ld\u0131"));
}

#include "KozmosSettings.h"
#include "KozmosCommunity.h"

// Oyun sifir olmayan kodla kapandiysa neden kapandigini gosteren kart (KozmosCrash.h).
static void ShowCrashCard(DWORD exitCode, bool startedOk) {
    std::wstring log = g_baseDir + L"\\logs\\play.log";
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    bool fresh = GetFileAttributesExW(log.c_str(), GetFileExInfoStandard, &fa) &&
                 CompareFileTime(&fa.ftLastWriteTime, &g_launchTime) >= 0;
    kzc::Report r = kzc::Analyze(exitCode, fresh ? log : std::wstring());
    if (!startedOk && r.id == L"unknown") {
        r.cause = T(L"Oyun ba\u015Flat\u0131lamad\u0131.");
    }
    kzc::ShowDialog(nullptr, r, log, kz::W(kz::KozmosCoreVersion()));
}

// ------------------------------------------------------------------ dil
static void InitLanguage(const std::wstring& base) {
    std::string k = kz::ReadAll(base + L"\\kozmos\\kozmos.ini");
    int l = kzl::FromCode(kz::IniGet(k, "dil"));
    if (l < 0) l = kzl::FromCode(kz::IniGet(kz::ReadAll(base + L"\\mods\\KozmosMenu\\settings.ini"), "language"));
    if (l < 0) l = kzl::L_TR;
    kzl::SetLang(l);
}
// Secilen dil: kozmos.ini [genel] dil=, Kozmos Menu settings.ini, otomatik altyazi ve dublaj senkronu
enum NavPage { NAV_ANASAYFA = 0, NAV_HOME = 1, NAV_ONLINE = 2, NAV_TOPLULUK = 3, NAV_SAVES = 4, NAV_MODS = 5 };
static NavPage g_navPage = NAV_HOME;
static int g_savesScroll = 0;

static void OpenDiscordUrl(HWND hwnd) {
    ShellExecuteW(hwnd, L"open", kz::W(kz::kDefaultDiscordUrl).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
static void OpenGithubUrl(HWND hwnd) {
    ShellExecuteW(hwnd, L"open", L"https://github.com/kozmoslauncher-max/kozmoslauncher", nullptr, nullptr, SW_SHOWNORMAL);
}
static void OpenYoutubeVideoUrl(HWND hwnd) {
    ShellExecuteW(hwnd, L"open", L"https://www.youtube.com/watch?v=N_wPW6cdJAY", nullptr, nullptr, SW_SHOWNORMAL);
}
static void OpenYoutubeChannelUrl(HWND hwnd) {
    ShellExecuteW(hwnd, L"open", L"https://www.youtube.com/@kozmoslaunchers", nullptr, nullptr, SW_SHOWNORMAL);
}

struct PrepJob {
    HWND hwnd;
    std::wstring baseDir;
    std::wstring gameDir;
    bool seriesS;
    bool isAmd;
    std::string prepareMode;  // "full" or "balanced"
};

static DWORD WINAPI ShaderPrepThread(LPVOID param) {
    std::unique_ptr<PrepJob> job(static_cast<PrepJob*>(param));
    std::wstring vodkaExe = job->baseDir + L"\\vodka\\vodka.exe";
    if (GetFileAttributesW(vodkaExe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        PostMessageW(job->hwnd, WM_KZ_PREP_DONE, 2, 0);
        return 2;
    }

    // Inheritable anonymous pipe for combined stdout + stderr
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRd = nullptr, hWr = nullptr;
    if (!CreatePipe(&hRd, &hWr, &sa, 0)) {
        PostMessageW(job->hwnd, WM_KZ_PREP_DONE, 3, 0);
        return 3;
    }
    SetHandleInformation(hRd, HANDLE_FLAG_INHERIT, 0);

    SetEnvironmentVariableW(L"LARP_CACHE_DIR", (job->baseDir + L"\\cache-vodka").c_str());
    SetEnvironmentVariableW(L"LARP_DATA_DIR", (job->baseDir + L"\\data").c_str());
    SetEnvironmentVariableW(L"LARP_MODS_DIR", (job->baseDir + L"\\mods").c_str());
    SetEnvironmentVariableW(L"LARP_SHADER_REPLACE", (job->baseDir + L"\\vodka\\shader-replace").c_str());

    // Mirror settings.ini postfx flags so prepare-shaders produces the exact same cache identity as vodka run
    std::string settingsRaw = kz::ReadAll(job->baseDir + L"\\data\\7952987A\\settings.ini");
    auto mirrorPostfx = [&](const char* iniKey, const wchar_t* envKey) {
        std::string v = kz::Lower(kz::Trim(kz::IniGet(settingsRaw, iniKey)));
        if (v == "off" || v == "0" || v == "false") SetEnvironmentVariableW(envKey, L"0");
        else if (v == "on" || v == "1" || v == "true") SetEnvironmentVariableW(envKey, L"1");
        else SetEnvironmentVariableW(envKey, nullptr);
    };
    mirrorPostfx("depth_of_field", L"LARP_DEPTH_OF_FIELD");
    mirrorPostfx("vignette", L"LARP_VIGNETTE");
    mirrorPostfx("dark_edges", L"LARP_DARK_EDGES");
    mirrorPostfx("heat_haze", L"LARP_HEAT_HAZE");

    if (job->isAmd) {
        std::string kozRaw = kz::ReadAll(job->baseDir + L"\\kozmos\\kozmos.ini");
        std::string glassVal = kz::Lower(kz::Trim(kz::IniGet(kozRaw, "amd_glass_prepass", "0")));
        std::string rdnaVal = kz::Lower(kz::Trim(kz::IniGet(kozRaw, "amd_kills_go_on", "rdna-exclusions")));
        SetEnvironmentVariableW(L"LARP_AMD_GLASS_PREPASS", glassVal == "1" ? L"1" : L"0");
        if (!rdnaVal.empty() && rdnaVal != "default") {
            SetEnvironmentVariableW(L"LARP_KILLS_GO_ON", kz::W(rdnaVal).c_str());
        }
    }

    std::wstring modeW = (job->prepareMode == "full") ? L"full" : L"balanced";
    wchar_t cmdLine[1536] = {};
    wsprintfW(cmdLine, L"\"%s\" prepare-shaders --prepare-mode %s --console %s \"%s\"",
              vodkaExe.c_str(), modeW.c_str(), job->seriesS ? L"series-s" : L"series-x", job->gameDir.c_str());

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWr;
    si.hStdError = hWr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, cmdLine, nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                             nullptr, job->baseDir.c_str(), &si, &pi);
    CloseHandle(hWr);
    if (!ok) {
        CloseHandle(hRd);
        PostMessageW(job->hwnd, WM_KZ_PREP_DONE, 4, 0);
        return 4;
    }
    CloseHandle(pi.hThread);
    EnterCriticalSection(&g_prep.cs);
    g_prep.hProc = pi.hProcess;
    LeaveCriticalSection(&g_prep.cs);

    std::string pending;
    char chunk[2048];
    DWORD rd = 0;
    ULONGLONG lastSampleTick = GetTickCount64();
    int lastSampleDone = 0;

    auto stripAnsi = [](const std::string& raw) -> std::string {
        std::string out;
        out.reserve(raw.size());
        for (size_t i = 0; i < raw.size(); ++i) {
            if (raw[i] == '\x1b' && i + 1 < raw.size() && raw[i + 1] == '[') {
                i += 2;
                while (i < raw.size() && !((raw[i] >= 'A' && raw[i] <= 'Z') || (raw[i] >= 'a' && raw[i] <= 'z'))) ++i;
                continue;
            }
            out.push_back(raw[i]);
        }
        return out;
    };

    auto processLine = [&](const std::string& rawLine) {
        std::string line = stripAnsi(rawLine);
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.erase(line.begin());
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
        if (line.empty()) return;
        size_t fsPos = line.find("files scanned:");
        if (fsPos != std::string::npos) {
            int fSc = 0, uSh = 0, proc = 0;
            if (sscanf(line.c_str() + fsPos, "files scanned: %d, unique shaders: %d, processed: %d", &fSc, &uSh, &proc) == 3) {
                EnterCriticalSection(&g_prep.cs);
                g_prep.phaseText = L"Oyun dosyalar\u0131 taran\u0131yor...";
                g_prep.filesScanned = fSc;
                g_prep.uniqueShaders = uSh;
                g_prep.done = proc;
                g_prep.total = uSh;
                wchar_t det[128]{};
                swprintf(det, 128, L"%d dosya tarand\u0131  \u2022  %d benzersiz shader", fSc, uSh);
                g_prep.detailText = det;
                LeaveCriticalSection(&g_prep.cs);
                PostMessageW(job->hwnd, WM_KZ_PREP_PROGRESS, 0, 0);
                return;
            }
        }
        size_t prPos = line.find("PROGRESS ");
        if (prPos != std::string::npos) {
            int d = 0, t = 0;
            if (sscanf(line.c_str() + prPos, "PROGRESS %d/%d", &d, &t) == 2 && t > 0) {
                ULONGLONG now = GetTickCount64();
                double dtSec = static_cast<double>(now - lastSampleTick) / 1000.0;
                EnterCriticalSection(&g_prep.cs);
                g_prep.phaseText = L"Shader'lar derleniyor...";
                g_prep.done = d;
                g_prep.total = t;
                if (dtSec >= 0.18 && d >= lastSampleDone) {
                    double inst = static_cast<double>(d - lastSampleDone) / dtSec;
                    if (g_prep.ratePerSec <= 0.05) g_prep.ratePerSec = inst;
                    else g_prep.ratePerSec = g_prep.ratePerSec * 0.65 + inst * 0.35;
                    g_prep.rateHistory.push_back(static_cast<float>(std::max(0.1, inst)));
                    if (g_prep.rateHistory.size() > 48) g_prep.rateHistory.erase(g_prep.rateHistory.begin());
                    lastSampleTick = now;
                    lastSampleDone = d;
                }
                if (g_prep.total > g_prep.done && g_prep.ratePerSec > 0.1) {
                    g_prep.etaSec = static_cast<int>((g_prep.total - g_prep.done) / g_prep.ratePerSec);
                } else {
                    g_prep.etaSec = (g_prep.done >= g_prep.total) ? 0 : -1;
                }
                wchar_t det[128]{};
                swprintf(det, 128, L"%d / %d shader", d, t);
                g_prep.detailText = det;
                LeaveCriticalSection(&g_prep.cs);
                PostMessageW(job->hwnd, WM_KZ_PREP_PROGRESS, 0, 0);
                return;
            }
        }
        if (line.rfind("prepared ", 0) == 0) {
            EnterCriticalSection(&g_prep.cs);
            g_prep.phaseText = L"Tamamlan\u0131yor...";
            g_prep.detailText = kz::W(line);
            LeaveCriticalSection(&g_prep.cs);
            PostMessageW(job->hwnd, WM_KZ_PREP_PROGRESS, 0, 0);
        }
    };

    while (ReadFile(hRd, chunk, sizeof(chunk), &rd, nullptr) && rd > 0) {
        pending.append(chunk, rd);
        size_t pos = 0;
        while ((pos = pending.find_first_of("\r\n")) != std::string::npos) {
            std::string line = pending.substr(0, pos);
            processLine(line);
            size_t nextPos = pos + 1;
            while (nextPos < pending.size() && (pending[nextPos] == '\r' || pending[nextPos] == '\n')) ++nextPos;
            pending.erase(0, nextPos);
        }
    }
    if (!pending.empty()) processLine(pending);
    CloseHandle(hRd);

    WaitForSingleObject(pi.hProcess, 5000);
    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    EnterCriticalSection(&g_prep.cs);
    bool wasCancel = g_prep.cancelReq;
    g_prep.hProc = nullptr;
    LeaveCriticalSection(&g_prep.cs);
    CloseHandle(pi.hProcess);

    PostMessageW(job->hwnd, WM_KZ_PREP_DONE, exitCode, wasCancel ? 1 : 0);
    return exitCode;
}

static void StartShaderPrep(HWND hwnd, bool launchAfter) {
    g_prep.EnsureLock();
    EnterCriticalSection(&g_prep.cs);
    if (g_prep.active) {
        LeaveCriticalSection(&g_prep.cs);
        return;
    }
    g_prep.active = true;
    g_prep.launchAfter = launchAfter;
    g_prep.cancelReq = false;
    g_prep.done = 0;
    g_prep.total = 0;
    g_prep.filesScanned = 0;
    g_prep.uniqueShaders = 0;
    g_prep.ratePerSec = 0.0;
    g_prep.etaSec = -1;
    g_prep.phaseText = L"Oyun dosyalar\u0131 taran\u0131yor...";
    g_prep.detailText = L"Shader konteynerleri haz\u0131rlan\u0131yor";
    g_prep.rateHistory.clear();
    g_prep.hProc = nullptr;
    LeaveCriticalSection(&g_prep.cs);

    bool seriesS = false, intro = true;
    ReadLaunchPrefs(seriesS, intro);
    kzsc::Hw hw = kz::S.hwDone ? kz::S.hw : kzsc::Hw{};
    if (!kz::S.hwDone) kzsc::Detect(hw);
    kzsf::Safe sf = kzsf::Profile(hw);
    std::string prepMode = (sf.amd || sf.lowRam) ? "balanced" : "full";
    EnterCriticalSection(&g_prep.cs);
    g_prep.phaseText = (prepMode == "full")
        ? L"Oyun dosyalar\u0131 taran\u0131yor (Tam Mod)..."
        : L"Oyun dosyalar\u0131 taran\u0131yor (Dengeli Mod)...";
    LeaveCriticalSection(&g_prep.cs);
    PrepJob* job = new PrepJob{hwnd, g_baseDir, ReadGameDirFromBase(g_baseDir), seriesS, sf.amd, prepMode};
    HANDLE ht = CreateThread(nullptr, 0, ShaderPrepThread, job, 0, nullptr);
    if (!ht) {
        delete job;
        EnterCriticalSection(&g_prep.cs);
        g_prep.active = false;
        LeaveCriticalSection(&g_prep.cs);
        ShowToast(T(L"Shader haz\u0131rlama i\u015Flemi ba\u015Flat\u0131lamad\u0131"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    EnterCriticalSection(&g_prep.cs);
    g_prep.hThread = ht;
    LeaveCriticalSection(&g_prep.cs);

    g_playMenuOpen = false;
    g_updPopOpen = false;
    g_langOpen = false;
    g_uiState = UI_SELECT;
    g_navPage = NAV_HOME;
    g_hoverId = HIT_NONE;
    StartUiAnim(hwnd);
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void CancelShaderPrep(HWND hwnd) {
    g_prep.EnsureLock();
    EnterCriticalSection(&g_prep.cs);
    g_prep.cancelReq = true;
    HANDLE hp = g_prep.hProc;
    g_prep.phaseText = L"\u0130ptal ediliyor...";
    LeaveCriticalSection(&g_prep.cs);
    if (hp) TerminateProcess(hp, 9);
    InvalidateRect(hwnd, nullptr, FALSE);
}
static void SaveLanguage(int l) {
    std::wstring p = g_baseDir + L"\\kozmos\\kozmos.ini";
    std::string k = kz::ReadAll(p);
    kz::IniSet(k, "dil", kzl::kCodes[l], "genel", false);
    kz::WriteAll(p, k);
    std::wstring ks = g_baseDir + L"\\mods\\KozmosMenu\\settings.ini";
    if (kz::Exists(ks)) {
        std::string s = kz::ReadAll(ks);
        kz::IniSet(s, "language", kzl::kCodes[l], "", false);
        kz::WriteAll(ks, s);
    } else if (kz::IsDir(g_baseDir + L"\\mods\\KozmosMenu")) {
        std::string s = "language=" + std::string(kzl::kCodes[l]) + "\r\ntheme_file=kozmos.ini\r\n";
        kz::WriteAll(ks, s);
    }
    // Keep user's explicit MODLAR Dublaj/Altyazi toggles and KozmosRpfMods.dll untouched!
}
static void ChangeLanguage(HWND hwnd, int l) {
    g_langOpen = false;
    if (l == kzl::g_lang) { InvalidateRect(hwnd, nullptr, FALSE); return; }
    kzl::SetLang(l);
    SaveLanguage(l);
    for (HDC* d : {&g_bgMenuDc, &g_bgLoadDc, &g_backDc}) if (*d) { DeleteDC(*d); *d = nullptr; }
    for (HBITMAP* b : {&g_bgMenuBmp, &g_bgLoadBmp, &g_backBmp}) if (*b) { DeleteObject(*b); *b = nullptr; }
    FreeRenderCaches();
    BuildBgCaches(hwnd);
    kz::Load(g_baseDir);
    kz::RefreshMods();
    std::wstring sel = (g_selectedIdx >= 0 && g_selectedIdx < (int)g_profiles.size()) ? g_profiles[g_selectedIdx].name : L"";
    LoadProfiles(sel);
    ShowToast(T(L"Dil de\u011Fi\u015Fti: Kozmos Men\u00FC de bu dili kullanacak (oyunu yeniden ba\u015Flat\u0131nca)"));
    InvalidateRect(hwnd, nullptr, FALSE);
}

static void UpdateScaleAndCaches(HWND hwnd, int w, int h) {
    g_scrW = std::max(640, w);
    g_scrH = std::max(480, h);
    g_scale = std::min(static_cast<REAL>(g_scrW) / 1440.0f, static_cast<REAL>(g_scrH) / 860.0f);
    if (g_scale < 0.72f) g_scale = 0.72f;
    if (g_scale > 1.45f) g_scale = 1.45f;
    for (HDC* d : {&g_bgMenuDc, &g_bgLoadDc, &g_backDc}) if (*d) { DeleteDC(*d); *d = nullptr; }
    for (HBITMAP* b : {&g_bgMenuBmp, &g_bgLoadBmp, &g_backBmp}) if (*b) { DeleteObject(*b); *b = nullptr; }
    FreeRenderCaches();
    BuildBgCaches(hwnd);
}

// Otomatik guncelleme aciksa ve yeni surum varsa once cekirdegi guncelle, sonra oyunu baslat
static void EnsureDublajDemoUpToDate();
static void LaunchOrUpdateGame(HWND hwnd, int idx) {
    std::string u = kz::ReadAll(g_baseDir + L"\\kozmos\\updater.ini");
    bool autoUpd = kz::IniGet(u, "auto_update", "0") == "1";
    if (autoUpd && kz::S.updAvailable && !kz::S.updBusy && kz::Exists(kz::S.p.updExe)) {
        g_pendingLaunchIdx = idx;
        g_loadText = T(L"Kozmos \u00C7" L"ekirdek v") + kz::S.updTarget + T(L" kuruluyor...");
        g_uiState = UI_LOADING;
        g_hoverId = HIT_NONE;
        SetTimer(hwnd, 1, 33, nullptr);
        if (kz::RunUpdater(hwnd, L"update", 200, T(L"Kozmos \u00C7" L"ekirdek g\u00FCncelleniyor..."))) {
            InvalidateRect(hwnd, nullptr, FALSE);
            return;
        }
        g_pendingLaunchIdx = -1;
    }
    g_loadText = T(L"Y\u00FCkleniyor...");
    LaunchWithProfile(hwnd, idx);
}
static void StartGame(HWND hwnd, int idx) {
    if (!g_prelaunchDismissed && kzd::NeedsPrelaunchCommitWarn(g_prelaunchRamGB, g_prelaunchCommitGB)) {
        g_prelaunchIdx = idx;
        g_prelaunchFixing = false;
        g_uiState = UI_PRELAUNCH_WARN;
        g_hoverId = HIT_NONE;
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    LaunchOrUpdateGame(hwnd, idx);
}
static void EnsureDublajDemoUpToDate() {
    if (kzl::g_lang != kzl::L_TR) return;
    if (kz::Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf")) return;
    std::wstring verFile = g_baseDir + L"\\kozmos\\dublaj_demo\\demo-version.txt";
    if (!kz::Exists(verFile)) return;
    std::string wantVer = kz::Trim(kz::ReadAll(verFile));
    if (wantVer.empty()) return;
    std::wstring stateFile = g_baseDir + L"\\kozmos\\state\\dublaj-demo-built.txt";
    std::string haveVer = kz::Trim(kz::ReadAll(stateFile));
    std::wstring demoOutRpf = g_baseDir + L"\\kozmos\\rpf\\pack\\story000\\story000.rpf";
    if (haveVer == wantVer && kz::Exists(demoOutRpf)) return;

    std::wstring vicerpf = g_baseDir + L"\\kozmos\\tools\\vicerpf.exe";
    std::wstring namesDemo = g_baseDir + L"\\kozmos\\tools\\names_demo.txt";
    std::wstring demoSrc = g_baseDir + L"\\kozmos\\dublaj_demo";
    std::wstring gameDir = kz::W(kz::Trim(kz::ReadAll(g_baseDir + L"\\game-dir.txt")));
    if (!kz::Exists(vicerpf) || !kz::Exists(namesDemo) || !kz::IsDir(demoSrc) || gameDir.empty() || !kz::IsDir(gameDir)) return;

    ULARGE_INTEGER freeB{};
    std::wstring probe = g_baseDir.substr(0, 3);
    if (!GetDiskFreeSpaceExW(probe.c_str(), &freeB, nullptr, nullptr) || freeB.QuadPart < 22ull * 1024 * 1024 * 1024) return;

    EnsureDirTree(g_baseDir + L"\\kozmos\\rpf");
    EnsureDirTree(g_baseDir + L"\\kozmos\\state");
    kz::WriteAll(g_baseDir + L"\\mods\\KozmosRpfMods.ini", "game_dir=" + kz::U8(gameDir) + "\r\nrpf_dir=" + kz::U8(g_baseDir + L"\\kozmos\\rpf") + "\r\n");

    std::wstring cmd = L"\"" + vicerpf + L"\" mod pack --names \"" + namesDemo + L"\" -o \"" +
                       g_baseDir + L"\\kozmos\\rpf\" \"" + gameDir + L"\" \"" + demoSrc + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    if (CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, g_baseDir.c_str(), &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 20 * 60 * 1000);
        DWORD ec = 1;
        GetExitCodeProcess(pi.hProcess, &ec);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (ec == 0 && kz::Exists(demoOutRpf)) {
            kz::WriteAll(stateFile, wantVer + "\r\n");
        }
    }
}

static void StartOnlineGame(HWND hwnd) {
    kzon::Refresh(g_baseDir);
    if (!kzon::S.clientReady) {
        ShowToast(T(L"FasterMP istemci dosyalar\u0131 bulunamad\u0131 (kozmos\\online\\client)."));
        InvalidateRect(hwnd, nullptr, FALSE);
        return;
    }
    kzon::PrepareKozmosOnlineJoin();
    g_launchOnlineMode = true;
    LaunchWithProfile(hwnd, -1);
}

// kozmos.ini [baslat] konsol / intro
static void ReadLaunchPrefs(bool& seriesS, bool& intro) {
    std::string k = kz::ReadAll(g_baseDir + L"\\kozmos\\kozmos.ini");
    seriesS = (kz::IniGet(k, "konsol", "series-x") == "series-s");
    intro = (kz::IniGet(k, "intro", "1") != "0");
}

#include "kz_drawscene.inc"  // ana ekran, yukleme, pencereler

static int HitTestAt(int x, int y) {
    REAL fx = static_cast<REAL>(x);
    REAL fy = static_cast<REAL>(y);
    for (auto it = g_hitZones.rbegin(); it != g_hitZones.rend(); ++it) {
        if (it->rect.Contains(fx, fy)) return it->id;
    }
    return HIT_NONE;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_NCACTIVATE:
        return TRUE;
    case WM_NCCALCSIZE: {
        if (wp == TRUE) return 0;
        break;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(lp);
        mm->ptMinTrackSize = {g_fixedW, g_fixedH};
        mm->ptMaxTrackSize = {g_fixedW, g_fixedH};
        mm->ptMaxSize = {g_fixedW, g_fixedH};
        return 0;
    }
    case WM_WINDOWPOSCHANGING: {
        WINDOWPOS* wpPos = reinterpret_cast<WINDOWPOS*>(lp);
        if (wpPos && !(wpPos->flags & SWP_NOSIZE) && !IsIconic(hwnd) && g_fixedW > 0 && g_fixedH > 0) {
            wpPos->cx = g_fixedW;
            wpPos->cy = g_fixedH;
        }
        return 0;
    }
    case WM_NCLBUTTONDBLCLK:
        return 0;
    case WM_SYSCOMMAND: {
        UINT cmd = static_cast<UINT>(wp) & 0xFFF0u;
        if (cmd == SC_MAXIMIZE || cmd == SC_SIZE) return 0;
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_SIZE: {
        if (wp != SIZE_MINIMIZED) {
            int nw = LOWORD(lp), nh = HIWORD(lp);
            if (nw > 100 && nh > 100 && (nw != g_scrW || nh != g_scrH || !g_backDc)) {
                UpdateScaleAndCaches(hwnd, nw, nh);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_NCHITTEST: {
        LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
        if (r != HTCLIENT || g_uiState == UI_LOADING || g_uiState == UI_WATCHING_GAME) return r;
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(hwnd, &pt);
        if (pt.y < static_cast<LONG>(60.0f * g_scale) && HitTestAt(pt.x, pt.y) == HIT_NONE) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        DrawScene(hwnd, hdc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE: {
        if (g_uiState == UI_LOADING || g_uiState == UI_WATCHING_GAME || g_introActive) return 0;
        int nid = HitTestAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        if (nid != g_hoverId) {
            if (nid != HIT_NONE) kzfx::SfxHover();
            g_hoverId = nid;
            SetCursor(LoadCursorW(nullptr, nid != HIT_NONE ? IDC_HAND : IDC_ARROW));
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (g_uiState == UI_SETTINGS && kz::S.bindCapture >= 0 && kz::S.bindCapture < (int)kz::S.binds.size()) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            if (d != 0) {
                kz::AssignCapturedKey(kz::S.bindCapture, d > 0 ? "WheelUp" : "WheelDown");
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (g_uiState == UI_SETTINGS && kz::S.tab == kz::T_KONTROL && kz::S.ctrlView == 0) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int totalRows = kz::S.bindTotalRows > 0 ? kz::S.bindTotalRows : static_cast<int>((kz::S.binds.size() + 1) / 2);
            int mx = std::max(0, totalRows - kz::S.bindVisRows);
            int step = (d < 0) ? 1 : -1;
            kz::S.bindScroll = std::max(0, std::min(mx, kz::S.bindScroll + step));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_SETTINGS && kz::S.tabScrollMax > 0) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int step = (d < 0) ? 1 : -1;
            kz::S.tabScroll = std::max(0, std::min(kz::S.tabScrollMax, kz::S.tabScroll + step * 56));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_IMPORT) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int mx = std::max(0, static_cast<int>(g_found.size()) - g_importVis);
            if (d < 0 && g_importScroll < mx) ++g_importScroll;
            else if (d > 0 && g_importScroll > 0) --g_importScroll;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_SELECT && g_navPage == NAV_MODS && kz::S.modScrollMax > 0) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int step = (d < 0) ? 1 : -1;
            kz::S.modScroll = std::max(0, std::min(kz::S.modScrollMax, kz::S.modScroll + step * 52));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK && kzcom::S.scrollMax > 0) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int step = (d < 0) ? 1 : -1;
            kzcom::S.scrollY = std::max(0, std::min(kzcom::S.scrollMax, kzcom::S.scrollY + step * 68));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_SELECT && g_navPage == NAV_SAVES) {
            int d = GET_WHEEL_DELTA_WPARAM(wp);
            int rows = (static_cast<int>(g_profiles.size()) + 1) / 2;
            int mx = std::max(0, rows - 4);
            if (d < 0 && g_savesScroll < mx) ++g_savesScroll;
            else if (d > 0 && g_savesScroll > 0) --g_savesScroll;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState != UI_SELECT || static_cast<int>(g_profiles.size()) <= g_cardsVis) return 0;
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta < 0 && g_scrollOffset + g_cardsVis < static_cast<int>(g_profiles.size())) ++g_scrollOffset;
        else if (delta > 0 && g_scrollOffset > 0) --g_scrollOffset;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (g_introActive) {
            g_introActive = false;
            kzfx::SfxClick();
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_LOADING) {
            if (g_foundLarpWnd && IsWindow(g_foundLarpWnd)) g_loadDismissReq = true;
            return 0;
        }
        if (g_uiState == UI_WATCHING_GAME) return 0;
        g_pressedId = HitTestAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN: {
        if (g_uiState == UI_SETTINGS && kz::S.bindCapture >= 0 && kz::S.bindCapture < (int)kz::S.binds.size()) {
            std::string mk = (msg == WM_RBUTTONDOWN) ? "Mouse2"
                           : (msg == WM_MBUTTONDOWN) ? "Mouse3"
                           : (GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? "Mouse4" : "Mouse5");
            kz::AssignCapturedKey(kz::S.bindCapture, mk);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (msg == WM_RBUTTONDOWN && g_uiState == UI_SETTINGS && kz::S.tab == kz::T_KONTROL && kz::S.ctrlView == 0) {
            int hit = HitTestAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
            if (hit >= HIT_KZ_BIND_BASE && hit < HIT_KZ_MOD_BASE) {
                int bi = hit - HIT_KZ_BIND_BASE;
                if (bi >= 0 && bi < (int)kz::S.binds.size() && !kz::S.binds[bi].readOnly) {
                    kz::ResetSingleBind(bi);
                    ShowToast(T(L"Tu\u015F varsay\u0131lana d\u00F6nd\u00FCr\u00FCld\u00FC \u2014 KAYDET ile uygula"));
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
        }
        break;
    }
    case WM_LBUTTONUP: {
        if (g_uiState == UI_LOADING || g_uiState == UI_WATCHING_GAME || g_introActive) return 0;
        int rel = HitTestAt(GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        int act = (rel == g_pressedId) ? rel : HIT_NONE;
        g_pressedId = HIT_NONE;
        if (act != HIT_NONE && act != HIT_WIN_CLOSE && act != HIT_BTN_EXIT) {
            if (act == HIT_BTN_CONT || act == HIT_PLAY_NOW || act == HIT_BTN_MODAL_OK || act == HIT_KZ_SAVE || act == HIT_KZ_SYS_APPLY || (g_uiState == UI_IMPORT && act == HIT_IMP_ALL))
                kzfx::SfxConfirm();
            else
                kzfx::SfxClick();
        }
        if (act == HIT_WIN_MIN) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
        if (act == HIT_WIN_CLOSE) {
            kzfx::SfxClose();
            ShowWindow(hwnd, SW_HIDE);
            kzfx::ShutdownAudio(true);
            DestroyWindow(hwnd);
            return 0;
        }
        if (act == HIT_BTN_DISCORD) { OpenDiscordUrl(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_BTN_GITHUB) { OpenGithubUrl(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_HOME_YT_VIDEO) { OpenYoutubeVideoUrl(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_HOME_YT_CHANNEL) { OpenYoutubeChannelUrl(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_BTN_PLAY_MENU) {
            g_playMenuOpen = !g_playMenuOpen;
            g_langOpen = false;
            g_updPopOpen = false;
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_PLAY_NOW) {
            g_playMenuOpen = false;
            if (g_prep.active) {
                ShowToast(T(L"Shader'lar haz\u0131rlan\u0131yor, l\u00FCtfen bitmesini bekle..."));
                StartUiAnim(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            StartUiAnim(hwnd);
            StartGame(hwnd, g_selectedIdx);
            return 0;
        }
        if (act == HIT_PLAY_PREP_RUN) {
            g_playMenuOpen = false;
            StartUiAnim(hwnd);
            StartShaderPrep(hwnd, true);
            return 0;
        }
        if (act == HIT_PLAY_PREP_ONLY) {
            g_playMenuOpen = false;
            StartUiAnim(hwnd);
            StartShaderPrep(hwnd, false);
            return 0;
        }
        if (act == HIT_PREP_CANCEL) {
            CancelShaderPrep(hwnd);
            return 0;
        }
        if (act == HIT_BTN_UPD_POP) {
            g_updPopOpen = !g_updPopOpen;
            g_langOpen = false;
            g_playMenuOpen = false;
            if (g_updPopOpen && !kz::S.ghChecked && !kz::S.ghBusy) {
                kz::DoAction(hwnd, kz::A_GH_CHECK);
            }
            if (g_updPopOpen) SetTimer(hwnd, 3, 250, nullptr);
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_UPD_POP_BG) return 0;
        if (act == HIT_UPD_POP_CHECK) {
            kz::DoAction(hwnd, kz::A_GH_CHECK);
            SetTimer(hwnd, 3, 250, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_UPD_POP_APPLY) {
            kz::DoAction(hwnd, kz::A_GH_UPDATE);
            SetTimer(hwnd, 3, 250, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_UPD_POP_RESTART) {
            kz::DoAction(hwnd, kz::A_PKG_RESTART);
            return 0;
        }
        if (act == HIT_UPD_POP_SETTINGS) {
            g_updPopOpen = false;
            kz::Load(g_baseDir);
            kz::S.tab = kz::T_GUNCEL;
            kz::S.focusRow = -1; kz::S.tabScroll = 0; kz::S.tabScrollMax = 0;
            g_uiState = UI_SETTINGS;
            g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition();
            StartUiAnim(hwnd);
            SetTimer(hwnd, 3, 500, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_BTN_LANG) {
            g_langOpen = !g_langOpen;
            g_playMenuOpen = false;
            g_updPopOpen = false;
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act >= HIT_LANG_BASE && act < HIT_LANG_BASE + kzl::L__COUNT) { ChangeLanguage(hwnd, act - HIT_LANG_BASE); return 0; }
        if (act >= HIT_LANG_BASE && act < HIT_LANG_BASE + 120) return 0;
        if (g_langOpen && act != HIT_BTN_LANG) { g_langOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_updPopOpen && act != HIT_BTN_UPD_POP) { g_updPopOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_playMenuOpen && act != HIT_BTN_PLAY_MENU) { g_playMenuOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_NAV_ANASAYFA || act == HIT_NAV_HOME || act == HIT_NAV_ONLINE || act == HIT_NAV_COMMUNITY || act == HIT_NAV_SAVES || act == HIT_NAV_MODS) {
            KillTimer(hwnd, 3);
            g_uiState = UI_SELECT;
            g_navPage = (act == HIT_NAV_ANASAYFA) ? NAV_ANASAYFA
                      : (act == HIT_NAV_HOME) ? NAV_HOME
                      : (act == HIT_NAV_ONLINE) ? NAV_ONLINE
                      : (act == HIT_NAV_COMMUNITY) ? NAV_TOPLULUK
                      : (act == HIT_NAV_SAVES ? NAV_SAVES : NAV_MODS);
            if (g_navPage == NAV_MODS) { kz::Load(g_baseDir); kz::RefreshMods(); }
            if (g_navPage == NAV_ONLINE) {
                kzon::Refresh(g_baseDir);
                SetTimer(hwnd, 3, 1800, nullptr);
            }
            if (g_navPage == NAV_TOPLULUK) {
                ULONGLONG nowT = GetTickCount64();
                if (!kzcom::S.fetchedOnce || nowT - kzcom::S.lastFetchTick > 20000) {
                    kzcom::StartFetchFeed(hwnd);
                }
                SetTimer(hwnd, 2, 450, nullptr);
            } else {
                kzcom::S.focusField = 0;
            }
            g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition();
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_ONL_PLAY || act == HIT_ONL_SRV_TOGGLE || act == HIT_ONL_SRV_DIR ||
            act == HIT_ONL_WHO_HOME || act == HIT_ONL_WHO_FRIENDS || act == HIT_ONL_WHO_ALL) {
            if (act == HIT_ONL_PLAY) {
                if (g_prep.active) {
                    ShowToast(T(L"Shader'lar haz\u0131rlan\u0131yor, l\u00FCtfen bitmesini bekle..."));
                } else {
                    StartOnlineGame(hwnd);
                }
            } else if (act == HIT_ONL_SRV_TOGGLE) {
                if (kzon::S.serverRunning) kzon::StopServer(g_baseDir);
                else kzon::StartServer(g_baseDir);
                if (!kzon::S.statusMsg.empty()) ShowToast(kzon::S.statusMsg);
            } else if (act == HIT_ONL_SRV_DIR) {
                kzon::OpenServerDir(hwnd, g_baseDir);
            } else if (act == HIT_ONL_WHO_HOME || act == HIT_ONL_WHO_FRIENDS || act == HIT_ONL_WHO_ALL) {
                int wm = (act == HIT_ONL_WHO_HOME) ? 0 : (act == HIT_ONL_WHO_FRIENDS ? 1 : 2);
                kzon::SetWhoMode(g_baseDir, wm);
                if (!kzon::S.statusMsg.empty()) ShowToast(kzon::S.statusMsg);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act >= HIT_KZ_TAB_BASE && act < HIT_KZ_TAB_BASE + kz::T__COUNT && g_uiState == UI_SELECT) {
            kz::Load(g_baseDir);
            kz::S.tab = static_cast<kz::Tab>(act - HIT_KZ_TAB_BASE);
            kz::S.focusRow = -1; kz::S.tabScroll = 0; kz::S.tabScrollMax = 0;
            g_uiState = UI_SETTINGS;
            g_hoverId = HIT_NONE;
            SetTimer(hwnd, 3, 500, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_BTN_SETTINGS) {
            kz::Load(g_baseDir);
            kz::S.tab = (g_uiState == UI_SETTINGS && kz::S.tab != kz::T_DESTEK) ? kz::S.tab : kz::T_GRAFIK;
            kz::S.focusRow = -1; kz::S.tabScroll = 0; kz::S.tabScrollMax = 0;
            g_uiState = UI_SETTINGS;
            g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition();
            StartUiAnim(hwnd);
            SetTimer(hwnd, 3, 500, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_BTN_SUPPORT) {
            kz::Load(g_baseDir);
            kz::S.tab = kz::T_DESTEK;
            g_uiState = UI_SETTINGS;
            g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition();
            StartUiAnim(hwnd);
            SetTimer(hwnd, 3, 500, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (act == HIT_HOME_OPEN_MODS) {
            kz::Load(g_baseDir); kz::RefreshMods();
            g_uiState = UI_SELECT; g_navPage = NAV_MODS; g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition(); StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_HOME_OPEN_GAME_DIR) {
            kz::DoAction(hwnd, kz::A_OPEN_FOLDER); return 0;
        }
        if (act == HIT_HOME_TOGGLE_POLICE) {
            kz::Load(g_baseDir); kz::RefreshMods(); kz::ToggleModByName(L"Florinida FR");
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_HOME_TOGGLE_VEHICLES) {
            kz::Load(g_baseDir); kz::RefreshMods(); kz::ToggleModByName(L"@VehiclesMod");
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_HOME_TOGGLE_PERF) {
            kz::Load(g_baseDir); kz::S.sysMode = (kz::S.sysMode == 1) ? 0 : 1; ApplyRecommended(false);
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_HOME_TOGGLE_DUBLAJ) {
            kz::Load(g_baseDir); kz::RefreshMods(); kz::ToggleModByName(L"@TurkishDub");
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_SAVES_BACKUP) { kz::Load(g_baseDir); kz::DoAction(hwnd, kz::A_SAVES_BACKUP); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_SAVES_RESTORE) { kz::Load(g_baseDir); kz::DoAction(hwnd, kz::A_SAVES_RESTORE); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act >= HIT_MOD_TOGGLE_BASE && act < HIT_MOD_TOGGLE_BASE + 128) {
            int slot = act - HIT_MOD_TOGGLE_BASE;
            kz::S.modSel = slot;
            kz::ToggleMod(slot);
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act >= HIT_MOD_CARD_BASE && act < HIT_MOD_CARD_BASE + 128) {
            kz::S.modSel = act - HIT_MOD_CARD_BASE;
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        if (act == HIT_MOD_TOGGLE_SEL) { kz::ToggleMod(kz::S.modSel); StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_MOD_ADD_BTN) { kz::DoAction(hwnd, kz::A_MOD_ADD); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_MOD_REFRESH_BTN) { kz::DoAction(hwnd, kz::A_MOD_REFRESH); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_MOD_FOLDER_BTN) { kz::DoAction(hwnd, kz::A_MODS_FOLDER); return 0; }
        if (act == HIT_MOD_HS_INSTALL) { kz::DoAction(hwnd, kz::A_HS_INSTALL); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_MOD_HS_ZIP) { kz::DoAction(hwnd, kz::A_HS_ZIP); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (act == HIT_MOD_HS_PAGE) { kz::DoAction(hwnd, kz::A_HS_PAGE); return 0; }
        if (act == HIT_MOD_HS_REMOVE) { kz::DoAction(hwnd, kz::A_HS_REMOVE); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK) {
            if (act == HIT_COM_REFRESH) {
                kzcom::StartFetchFeed(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_TAB_LOGIN || act == HIT_COM_TAB_REG) {
                kzcom::S.regMode = (act == HIT_COM_TAB_REG);
                kzcom::S.statusMsg.clear();
                kzcom::S.focusField = 1;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_IN_USER) {
                kzcom::S.focusField = 1;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_IN_PASS) {
                kzcom::S.focusField = 2;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_AUTH_GO) {
                kzcom::StartAuth(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_LOGOUT) {
                kzcom::StartLogout(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_IN_POST) {
                kzcom::S.focusField = 3;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_POST_GO) {
                kzcom::StartPost(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act >= HIT_COM_LIKE_BASE && act < HIT_COM_DEL_BASE) {
                int idx = act - HIT_COM_LIKE_BASE;
                if (idx >= 0 && idx < static_cast<int>(kzcom::S.posts.size())) {
                    if (!kzcom::S.loggedIn) {
                        ShowToast(T(L"Be\u011Fenmek i\u00E7in sa\u011Fdan giri\u015F yap."));
                    } else {
                        kzcom::StartToggleLike(hwnd, kzcom::S.posts[idx].id);
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act >= HIT_COM_DEL_BASE && act < HIT_COM_DEL_BASE + 100) {
                int idx = act - HIT_COM_DEL_BASE;
                if (idx >= 0 && idx < static_cast<int>(kzcom::S.posts.size()) && kzcom::S.posts[idx].mine) {
                    kzcom::StartDeletePost(hwnd, kzcom::S.posts[idx].id);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act >= HIT_COM_TRANS_BASE && act < HIT_COM_TRANS_BASE + 100) {
                int idx = act - HIT_COM_TRANS_BASE;
                if (idx >= 0 && idx < static_cast<int>(kzcom::S.posts.size())) {
                    kzcom::StartTranslatePost(hwnd, kzcom::S.posts[idx].id, kzl::kCodes[kzl::g_lang]);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act >= HIT_COM_REPLY_OPEN_BASE && act < HIT_COM_REPLY_OPEN_BASE + 100) {
                int idx = act - HIT_COM_REPLY_OPEN_BASE;
                if (idx >= 0 && idx < static_cast<int>(kzcom::S.posts.size())) {
                    if (!kzcom::S.loggedIn) {
                        ShowToast(T(L"Yan\u0131t yazmak i\u00E7in sa\u011Fdan giri\u015F yap."));
                    } else {
                        long long pid = kzcom::S.posts[idx].id;
                        if (kzcom::S.replyTargetPostId == pid) {
                            kzcom::S.replyTargetPostId = 0;
                            kzcom::S.inReply.clear();
                            if (kzcom::S.focusField == 4) kzcom::S.focusField = 0;
                        } else {
                            kzcom::S.replyTargetPostId = pid;
                            kzcom::S.inReply.clear();
                            kzcom::S.focusField = 4;
                            SetTimer(hwnd, 2, 450, nullptr);
                        }
                    }
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act == HIT_COM_REPLY_IN) {
                kzcom::S.focusField = 4;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act == HIT_COM_REPLY_SEND) {
                if (kzcom::S.replyTargetPostId > 0) {
                    kzcom::StartReply(hwnd, kzcom::S.replyTargetPostId);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act == HIT_COM_REPLY_CANCEL) {
                kzcom::S.replyTargetPostId = 0;
                kzcom::S.inReply.clear();
                if (kzcom::S.focusField == 4) kzcom::S.focusField = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (act >= HIT_COM_REPLY_DEL_BASE && act < HIT_COM_REPLY_DEL_BASE + 500) {
                int rIdx = act - HIT_COM_REPLY_DEL_BASE;
                if (rIdx >= 0 && rIdx < static_cast<int>(g_replyDelMap.size())) {
                    auto pr = g_replyDelMap[static_cast<size_t>(rIdx)];
                    kzcom::StartDeleteReply(hwnd, pr.second, pr.first);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (act == HIT_NONE && kzcom::S.focusField != 0) {
                kzcom::S.focusField = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        if (act == HIT_NONE) {
            if (g_uiState == UI_SETTINGS && (kz::S.focusRow >= 0 || kz::S.bindCapture >= 0)) {
                kz::S.focusRow = -1;
                kz::S.bindCapture = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            if (g_langOpen) { g_langOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); }
            if (g_updPopOpen) { g_updPopOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); }
            if (g_playMenuOpen) { g_playMenuOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        }

        if (g_uiState == UI_SETTINGS) {
            if (kz::S.bindCapture >= 0 && kz::S.bindCapture < (int)kz::S.binds.size() &&
                act == HIT_KZ_BIND_BASE + kz::S.bindCapture) {
                kz::AssignCapturedKey(kz::S.bindCapture, "Mouse1");
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (SettingsClick(hwnd, act)) {
                KillTimer(hwnd, 3);
                g_uiState = UI_SELECT;
                g_hoverId = HIT_NONE;
                g_animUi.TriggerPageTransition();
            }
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_IMPORT) {
            if (act == HIT_IMP_CLOSE) {
                g_uiState = UI_SELECT;
                g_hoverId = HIT_NONE;
            } else if (act == HIT_IMP_ALL) {
                Install100Profile();
            } else if (act == HIT_IMP_PICK) {
                Remove100Profile();
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_NEW_NAME) {
            if (act == HIT_NEW_FRESH || act == HIT_NEW_100) { g_newFrom100 = (act == HIT_NEW_100); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (act == HIT_BTN_MODAL_OK) CreateAndStartNewProfile(hwnd);
            else if (act == HIT_BTN_MODAL_CANCEL) { KillTimer(hwnd, 2); g_uiState = UI_SELECT; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        }
        if (g_uiState == UI_PRELAUNCH_WARN) {
            if (!g_prelaunchFixing && act == HIT_PRELAUNCH_FIX) {
                g_prelaunchFixing = true;
                kzd::Start(hwnd, g_baseDir, kzd::OP_PRELAUNCH_FIX);
            } else if (!g_prelaunchFixing && (act == HIT_PRELAUNCH_SKIP || act == HIT_BTN_MODAL_CANCEL)) {
                g_prelaunchDismissed = true;
                g_uiState = UI_SELECT;
                LaunchOrUpdateGame(hwnd, g_prelaunchIdx);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_CONFIRM_DEL) {
            if (act == HIT_BTN_MODAL_OK) ConfirmDeleteProfile(hwnd);
            else if (act == HIT_BTN_MODAL_CANCEL) { g_uiState = UI_SELECT; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        }

        if (act == HIT_BTN_EXIT) {
            kzfx::SfxClose();
            ShowWindow(hwnd, SW_HIDE);
            kzfx::ShutdownAudio(true);
            DestroyWindow(hwnd);
        } else if (act == HIT_BTN_CONT) {
            g_playMenuOpen = false;
            if (g_prep.active) {
                ShowToast(T(L"Shader'lar haz\u0131rlan\u0131yor, l\u00FCtfen bitmesini bekle..."));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                StartGame(hwnd, g_selectedIdx);
            }
        } else if (act == HIT_BTN_PROFILE_MODE) {
            kz::Load(g_baseDir);
            kz::S.tab = kz::T_GRAFIK;
            g_uiState = UI_SETTINGS;
            g_hoverId = HIT_NONE;
            g_animUi.TriggerPageTransition();
            StartUiAnim(hwnd);
            SetTimer(hwnd, 3, 500, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (act == HIT_BTN_UPDATE) {
            if (kz::S.pkgRestart) {
                std::wstring exe = g_baseDir + L"\\Kozmos.exe";
                ReleaseSingleInstanceMutex();
                if ((INT_PTR)ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, g_baseDir.c_str(), SW_SHOWNORMAL) > 32) DestroyWindow(hwnd);
            } else {
                g_updPopOpen = true;
                g_langOpen = false;
                g_playMenuOpen = false;
                if (!kz::S.ghChecked && !kz::S.ghBusy) kz::DoAction(hwnd, kz::A_GH_CHECK);
                SetTimer(hwnd, 3, 250, nullptr);
                StartUiAnim(hwnd);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (act == HIT_CAR_PREV || act == HIT_CAR_NEXT) {
            int total = static_cast<int>(g_profiles.size());
            g_scrollOffset += (act == HIT_CAR_NEXT ? g_cardsVis : -g_cardsVis);
            g_scrollOffset = std::max(0, std::min(g_scrollOffset, std::max(0, total - g_cardsVis)));
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (act == HIT_BTN_SAVES_DIR) {
            EnsureDirTree(g_kozSavesDir);
            ShellExecuteW(hwnd, L"open", g_kozSavesDir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        } else if (act == HIT_BTN_FIND) {
            g_uiState = UI_IMPORT;
            g_hoverId = HIT_NONE;
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (act == HIT_BTN_NEW) {
            g_newNameBuf.clear();
            g_newFrom100 = false;
            g_uiState = UI_NEW_NAME;
            SetTimer(hwnd, 2, 450, nullptr);
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (act == HIT_BTN_DEL) {
            if (g_profiles.size() <= 1) {
                ShowToast(T(L"Son kalan hik\u00E2ye profili silinemez."));
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                g_uiState = UI_CONFIRM_DEL;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (act >= HIT_CARD_BASE) {
            int idx = act - HIT_CARD_BASE;
            if (idx >= 0 && idx < static_cast<int>(g_profiles.size())) {
                g_selectedIdx = idx;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_CHAR: {
        if (g_uiState == UI_SETTINGS) {
            SettingsChar(static_cast<wchar_t>(wp));
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK && kzcom::S.focusField != 0) {
            wchar_t ch = static_cast<wchar_t>(wp);
            std::wstring* target = nullptr;
            size_t maxLen = 0;
            if (kzcom::S.focusField == 1 && !kzcom::S.loggedIn) { target = &kzcom::S.inUser; maxLen = 20; }
            else if (kzcom::S.focusField == 2 && !kzcom::S.loggedIn) { target = &kzcom::S.inPass; maxLen = 64; }
            else if (kzcom::S.focusField == 3 && kzcom::S.loggedIn) { target = &kzcom::S.inPost; maxLen = 280; }
            else if (kzcom::S.focusField == 4 && kzcom::S.loggedIn && kzcom::S.replyTargetPostId > 0) { target = &kzcom::S.inReply; maxLen = 240; }
            if (target) {
                if (ch == L'\b') {
                    if (!target->empty()) target->pop_back();
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (ch == 22) {
                    kzcom::AppendClipboardTo(hwnd, *target, maxLen);
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else if (ch >= 32 && target->size() < maxLen) {
                    if (kzcom::S.focusField == 1 && ch == L' ') return 0;
                    target->push_back(ch);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }
        if (g_uiState != UI_NEW_NAME) return 0;
        wchar_t ch = static_cast<wchar_t>(wp);
        if (ch == L'\b') {
            if (!g_newNameBuf.empty()) g_newNameBuf.pop_back();
            InvalidateRect(hwnd, nullptr, FALSE);
        } else if (ch >= 32 && ch != L'\\' && ch != L'/' && ch != L':' && ch != L'*' &&
                   ch != L'?' && ch != L'"' && ch != L'<' && ch != L'>' && ch != L'|') {
            if (g_newNameBuf.size() < 28) {
                g_newNameBuf.push_back(ch);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        return 0;
    }
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        if (g_introActive) {
            g_introActive = false;
            kzfx::SfxClick();
            StartUiAnim(hwnd);
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_uiState == UI_LOADING) {
            if ((wp == VK_SPACE || wp == VK_RETURN || wp == VK_ESCAPE) && g_foundLarpWnd && IsWindow(g_foundLarpWnd)) {
                g_loadDismissReq = true;
            }
            return 0;
        }
        if (g_uiState == UI_WATCHING_GAME) return 0;
        if (g_uiState == UI_SETTINGS && kz::S.bindCapture >= 0 && kz::S.bindCapture < (int)kz::S.binds.size()) {
            if (wp == VK_ESCAPE) {
                kz::S.bindCapture = -1;
            } else if (wp == VK_DELETE) {
                kz::AssignCapturedKey(kz::S.bindCapture, "CLEAR");
            } else {
                std::string k = kz::VkToVodkaKey(wp, lp);
                if (!k.empty()) {
                    kz::AssignCapturedKey(kz::S.bindCapture, k);
                }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (msg == WM_SYSKEYDOWN) break;
        if (g_uiState == UI_NEW_NAME) {
            if (wp == VK_RETURN) { CreateAndStartNewProfile(hwnd); return 0; }
            if (wp == VK_ESCAPE) { KillTimer(hwnd, 2); g_uiState = UI_SELECT; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            return 0;
        }
        if (g_uiState == UI_SETTINGS) {
            if (wp == VK_ESCAPE || wp == VK_RETURN) {
                if (kz::S.focusRow >= 0) kz::S.focusRow = -1;
                else if (wp == VK_ESCAPE) { KillTimer(hwnd, 3); g_uiState = UI_SELECT; g_hoverId = HIT_NONE; }
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        if (g_uiState == UI_IMPORT) {
            if (wp == VK_ESCAPE) { CloseImport(); InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        }
        if (g_uiState == UI_PRELAUNCH_WARN) {
            if (!g_prelaunchFixing && wp == VK_ESCAPE) { g_uiState = UI_SELECT; InvalidateRect(hwnd, nullptr, FALSE); }
            else if (!g_prelaunchFixing && wp == VK_RETURN) {
                g_prelaunchDismissed = true;
                g_uiState = UI_SELECT;
                LaunchOrUpdateGame(hwnd, g_prelaunchIdx);
            }
            return 0;
        }
        if (g_uiState == UI_CONFIRM_DEL) {
            if (wp == VK_RETURN) { ConfirmDeleteProfile(hwnd); return 0; }
            if (wp == VK_ESCAPE) { g_uiState = UI_SELECT; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            return 0;
        }
        if (g_langOpen && wp == VK_ESCAPE) { g_langOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_updPopOpen && wp == VK_ESCAPE) { g_updPopOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_playMenuOpen && wp == VK_ESCAPE) { g_playMenuOpen = false; StartUiAnim(hwnd); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
        if (g_uiState == UI_PREPARING_SHADERS) {
            if (wp == VK_ESCAPE) CancelShaderPrep(hwnd);
            return 0;
        }
        if (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK) {
            if (wp == VK_TAB && !kzcom::S.loggedIn) {
                kzcom::S.focusField = (kzcom::S.focusField == 1) ? 2 : 1;
                SetTimer(hwnd, 2, 450, nullptr);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == VK_ESCAPE && (kzcom::S.focusField != 0 || kzcom::S.replyTargetPostId != 0)) {
                if (kzcom::S.focusField == 4 || kzcom::S.replyTargetPostId != 0) {
                    kzcom::S.replyTargetPostId = 0;
                    kzcom::S.inReply.clear();
                }
                kzcom::S.focusField = 0;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == VK_RETURN && kzcom::S.focusField != 0) {
                if ((kzcom::S.focusField == 1 || kzcom::S.focusField == 2) && !kzcom::S.loggedIn) {
                    kzcom::StartAuth(hwnd);
                } else if (kzcom::S.focusField == 3 && kzcom::S.loggedIn) {
                    kzcom::StartPost(hwnd);
                } else if (kzcom::S.focusField == 4 && kzcom::S.loggedIn && kzcom::S.replyTargetPostId > 0) {
                    kzcom::StartReply(hwnd, kzcom::S.replyTargetPostId);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wp == VK_RETURN) return 0;
        }
        if (wp == VK_ESCAPE) {
            kzfx::SfxClose();
            ShowWindow(hwnd, SW_HIDE);
            kzfx::ShutdownAudio(true);
            DestroyWindow(hwnd);
        } else if (wp == VK_RETURN) {
            StartGame(hwnd, g_selectedIdx);
        } else if ((wp == VK_DOWN || wp == VK_RIGHT) && !g_profiles.empty()) {
            if (g_selectedIdx + 1 < static_cast<int>(g_profiles.size())) {
                ++g_selectedIdx;
                EnsureSelVisible();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if ((wp == VK_UP || wp == VK_LEFT) && !g_profiles.empty()) {
            if (g_selectedIdx > 0) {
                --g_selectedIdx;
                EnsureSelVisible();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        } else if (wp == VK_DELETE && g_profiles.size() > 1) {
            g_uiState = UI_CONFIRM_DEL;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_TIMER: {
        if (wp == 4) {
            float dt = 0.016f;
            if (g_animFreqQpc.QuadPart > 0) {
                LARGE_INTEGER nowQpc{};
                QueryPerformanceCounter(&nowQpc);
                if (g_animPrevQpc.QuadPart > 0) {
                    dt = static_cast<float>(nowQpc.QuadPart - g_animPrevQpc.QuadPart) / static_cast<float>(g_animFreqQpc.QuadPart);
                    dt = std::max(0.004f, std::min(0.040f, dt));
                }
                g_animPrevQpc = nowQpc;
            }
            bool keep = false;
            if (g_introActive) {
                if (GetTickCount64() - g_introStartTick >= kIntroMs) g_introActive = false;
                else keep = true;
            }
            if (g_prep.active) {
                g_animPhase = fmodf(g_animPhase + dt * 0.55f, 1.0f);
                keep = true;
            }
            if (g_animUi.StepAll(g_introActive ? 0 : g_hoverId, g_playMenuOpen, g_updPopOpen, g_prep.active, dt)) keep = true;
            if (!keep) {
                KillTimer(hwnd, 4);
                StopHiResTimer();
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (wp == 3) {
            if (g_uiState == UI_SELECT && g_navPage == NAV_ONLINE) {
                kzon::Refresh(g_baseDir);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_uiState == UI_SETTINGS || g_updPopOpen || kz::S.ghBusy) {
                InvalidateRect(hwnd, nullptr, FALSE);
            } else {
                KillTimer(hwnd, 3);
            }
            return 0;
        }
        if (wp == 2) {
            if (g_uiState == UI_NEW_NAME || (g_uiState == UI_SELECT && g_navPage == NAV_TOPLULUK && kzcom::S.focusField != 0))
                InvalidateRect(hwnd, nullptr, FALSE);
            else KillTimer(hwnd, 2);
            return 0;
        }
        if (wp != 1) return 0;

        if (g_uiState == UI_PREPARING_SHADERS) {
            g_animPhase += 0.020f;
            if (g_animPhase > 1.0f) g_animPhase -= 1.0f;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        if (g_uiState == UI_LOADING) {
            ++g_tickCount;
            g_animPhase += 0.022f;
            if (g_animPhase > 1.0f) g_animPhase -= 1.0f;
            InvalidateRect(hwnd, nullptr, FALSE);

            if ((g_tickCount % 6) == 0) {
                DWORD larpPid = FindLarpPid();
                HWND larpWnd = FindWindowForPid(larpPid);
                ULONGLONG now = GetTickCount64();
                if (larpWnd != nullptr && IsWindowVisible(larpWnd)) {
                    g_foundPid = larpPid;
                    g_foundLarpWnd = larpWnd;
                    if (g_firstGameWndTick == 0) g_firstGameWndTick = now;
                } else {
                    g_firstGameWndTick = 0;
                }

                std::wstring bootKey, bootSuffix;
                bool visuallyReady = false;
                if (PollPlayLogBootStatus(g_baseDir + L"\\logs\\play.log", g_launchTime, bootKey, bootSuffix, visuallyReady)) {
                    g_loadText = bootKey;
                    g_loadSuffix = bootSuffix;
                }

                bool wndReady = (larpWnd != nullptr) && IsWindowVisible(larpWnd) &&
                                (g_firstGameWndTick != 0 && (now - g_firstGameWndTick) >= 120);
                bool ready = wndReady;

                if (ready) {
                    CompleteGameHandoff(hwnd, larpWnd, larpPid);
                    return 0;
                }

                if (g_launcherProc && WaitForSingleObject(g_launcherProc, 0) == WAIT_OBJECT_0 && FindLarpPid() == 0) {
                    DWORD exitCode = 0;
                    GetExitCodeProcess(g_launcherProc, &exitCode);
                    KillTimer(hwnd, 1);
                    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    ShowWindow(hwnd, SW_HIDE);
                    if (exitCode != 0) ShowCrashCard(exitCode, false);
                    DestroyWindow(hwnd);
                    return 0;
                }
            }
        } else if (g_uiState == UI_WATCHING_GAME) {
            if (!g_refocusedGame && (GetTickCount64() - g_enteredGameTick) >= 1500) {
                g_refocusedGame = true;
                HWND w = IsWindow(g_foundLarpWnd) ? g_foundLarpWnd : FindWindowForPid(g_foundPid);
                if (w && GetForegroundWindow() != w) {
                    FocusGameWindowDirectly(w, g_foundPid);
                }
            }
            bool larpGone = (FindLarpPid() == 0);
            bool procDone = (!g_launcherProc || WaitForSingleObject(g_launcherProc, 0) == WAIT_OBJECT_0);
            if (larpGone && procDone) {
                KillTimer(hwnd, 1);
                SyncLiveToProfile(g_activeProfile);
                DWORD exitCode = 0;
                if (g_launcherProc && GetExitCodeProcess(g_launcherProc, &exitCode) && exitCode != 0 && exitCode != STILL_ACTIVE)
                    ShowCrashCard(exitCode, true);
                DestroyWindow(hwnd);
                return 0;
            }
        }
        return 0;
    }
    case WM_KZ_UPD_DONE: {
        DWORD code = static_cast<DWORD>(wp);
        int action = static_cast<int>(lp);
        kz::S.updBusy = false;
        kz::RefreshUpdateInfo();
        if (action == 200) {
            // otomatik guncelleme bitti -> oyunu baslat (basarisiz olsa da eski surumle devam)
            if (code != 0) ShowToast(T(L"G\u00FCncelleme ba\u015F" L"ar\u0131s\u0131z, mevcut s\u00FCr\u00FCmle devam ediliyor"));
            int idx = g_pendingLaunchIdx;
            g_pendingLaunchIdx = -1;
            g_loadText = T(L"Y\u00FCkleniyor...");
            LaunchWithProfile(hwnd, idx < 0 ? g_selectedIdx : idx);
            return 0;
        }
        if (action == kz::A_UPD_CHECK) ShowToast(code == 10 ? T(L"Yeni Kozmos \u00C7" L"ekirdek s\u00FCr\u00FCm\u00FC haz\u0131r!") : (code == 0 ? T(L"Kozmos \u00C7" L"ekirdek g\u00FCncel") : T(L"Kontrol edilemedi (log'a bak)")));
        else if (action == kz::A_UPD_NOW) ShowToast(code == 0 ? T(L"Kozmos \u00C7" L"ekirdek g\u00FCncellendi \u2714") : (code == 3 ? T(L"Oyun a\u00E7\u0131kken g\u00FCncellenemez") : T(L"G\u00FCncelleme ba\u015F" L"ar\u0131s\u0131z (log'a bak)")));
        else if (action == kz::A_UPD_ROLLBACK) ShowToast(code == 0 ? T(L"\u00D6nceki s\u00FCr\u00FCme d\u00F6n\u00FCld\u00FC") : T(L"Geri al\u0131nacak kay\u0131t yok"));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_DIAG_DONE: {
        kzd::Result* r = reinterpret_cast<kzd::Result*>(lp);
        if (r) {
            bool wasPre = (r->op == kzd::OP_PRELAUNCH_FIX);
            int resCode = r->opResult;
            OnDiagDone(*r);
            delete r;
            if (wasPre && g_uiState == UI_PRELAUNCH_WARN) {
                g_prelaunchFixing = false;
                if (resCode == 0) {
                    g_prelaunchDismissed = true;
                    g_uiState = UI_SELECT;
                    LaunchOrUpdateGame(hwnd, g_prelaunchIdx);
                }
            }
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_RT:
        kz::RefreshRuntimes();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_KZ_GH_CHECK_DONE: {
        kz::GhCheckResult* res = reinterpret_cast<kz::GhCheckResult*>(lp);
        kz::S.ghBusy = false;
        kz::S.ghChecked = true;
        if (res) {
            kz::S.ghRel = res->rel;
            bool userTri = res->userTriggered;
            delete res;
            kz::RefreshUpdateInfo();
            if (kz::S.ghRel.ok && kz::S.ghRel.updateAvailable && !kz::S.ghRel.zipUrl.empty()) {
                ShowToast(T(L"Yeni Kozmos v") + kz::W(kz::S.ghRel.version) + T(L" haz\u0131r! G\u00DCNCELLEME sekmesinden tek t\u0131kla kur."));
            } else if (userTri) {
                if (kz::S.ghRel.ok) ShowToast(T(L"Kozmos g\u00FCncel \u2714"));
                else ShowToast(T(L"GitHub kontrol edilemedi: ") + kz::W(kz::S.ghRel.error));
            }
        }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_GH_PROGRESS: {
        kz::GhProgressMsg* pm = reinterpret_cast<kz::GhProgressMsg*>(lp);
        if (pm) {
            kz::S.ghPct = pm->pct;
            kz::S.ghPhase = pm->text;
            delete pm;
            kz::RefreshUpdateInfo();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_KZ_GH_INSTALL_DONE: {
        kz::GhInstallResult* res = reinterpret_cast<kz::GhInstallResult*>(lp);
        kz::S.ghBusy = false;
        kz::S.ghInstalling = false;
        kz::S.ghPct = 0;
        kz::S.ghPhase.clear();
        if (res) {
            if (!res->dlOk) {
                ShowToast(T(L"GitHub indirme hatas\u0131: ") + kz::W(res->dlErr));
            } else if (res->pkg.code == 0) {
                wchar_t b[160];
                swprintf(b, 160, T(L"Kozmos v%ls kuruldu \u2714 (%d dosya)"), res->pkg.version.c_str(), res->pkg.written);
                std::wstring m = b;
                if (res->pkg.exeReplaced) {
                    kz::S.pkgRestart = true;
                    m += T(L"  \u2022  Launcher'\u0131 yeniden ba\u015Flat");
                }
                kz::S.ghRel.updateAvailable = false;
                ShowToast(m);
            } else {
                ShowToast(kz::PkgError(res->pkg));
            }
            delete res;
        }
        kz::RefreshUpdateInfo();
        kz::RefreshGameInfo();
        kz::RefreshMods();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_HS_DONE: {
        kz::HsInstallResult* res = reinterpret_cast<kz::HsInstallResult*>(lp);
        kz::S.hsBusy = false;
        if (res) {
            kz::S.hsStatus = res->ok ? L"" : res->msg;
            ShowToast(res->msg);
            delete res;
        }
        kz::RefreshMods();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_SCAN_DONE: {
        ScanJob* j = reinterpret_cast<ScanJob*>(lp);
        g_scanBusy = false;
        if (!j->picked.empty()) {
            // secilen klasorden gelenler listenin basina
            int add = 0;
            for (auto it = j->res.rbegin(); it != j->res.rend(); ++it) {
                bool dup = false;
                for (auto& x : g_found) if (x.fp == it->fp) { dup = true; break; }
                if (!dup) { g_found.insert(g_found.begin(), *it); add++; }
            }
            if (j->res.empty()) ShowToast(T(L"Bu klas\u00F6rde hik\u00E2ye kayd\u0131 yok"));
            g_importScroll = 0;
        } else {
            g_found.swap(j->res);
            if (j->autoOpen && g_uiState == UI_SELECT && !g_langOpen && HasUnseen()) {
                g_uiState = UI_IMPORT;
                g_importScroll = 0;
                g_hoverId = HIT_NONE;
            }
        }
        delete j;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_COM_DONE: {
        kzcom::Result* res = reinterpret_cast<kzcom::Result*>(lp);
        if (res) {
            std::wstring toast = kzcom::HandleResult(hwnd, res);
            delete res;
            if (!toast.empty()) ShowToast(toast);
        }
        StartUiAnim(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_KZ_PREP_PROGRESS:
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_KZ_PREP_DONE: {
        DWORD exitCode = static_cast<DWORD>(wp);
        bool cancelled = (lp != 0);
        g_prep.EnsureLock();
        EnterCriticalSection(&g_prep.cs);
        bool launchAfter = g_prep.launchAfter;
        HANDLE ht = g_prep.hThread;
        g_prep.hThread = nullptr;
        g_prep.active = false;
        LeaveCriticalSection(&g_prep.cs);
        if (ht) CloseHandle(ht);
        if (cancelled) {
            ShowToast(T(L"Shader haz\u0131rl\u0131\u011F\u0131 iptal edildi"));
        } else if (exitCode == 0 && launchAfter) {
            kzfx::SfxConfirm();
            ShowToast(T(L"Shader'lar haz\u0131r, oyun ba\u015Flat\u0131l\u0131yor..."));
            StartGame(hwnd, g_selectedIdx);
            return 0;
        } else if (exitCode == 0) {
            kzfx::SfxConfirm();
            ShowToast(T(L"T\u00FCm shader'lar ba\u015Far\u0131yla haz\u0131rland\u0131 \u2714"));
        } else {
            wchar_t eb[96]{};
            swprintf(eb, 96, T(L"Shader haz\u0131rl\u0131\u011F\u0131 hatayla durdu (kod %lu)"), exitCode);
            ShowToast(eb);
        }
        StartUiAnim(hwnd);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_CLOSE:
        if (g_prep.active) CancelShaderPrep(hwnd);
        kzfx::SfxClose();
        ShowWindow(hwnd, SW_HIDE);
        kzfx::ShutdownAudio(true);
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();

    // Tekil calisma kilidi: acikken masaustunden tekrar tiklanirsa yeni pencere acma, var olani one getir
    g_singleMutex = CreateMutexW(nullptr, FALSE, L"Local\\KozmosLauncherSingleInstanceMutex");
    if (g_singleMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"KozmosAAALauncher", nullptr);
        if (existing) {
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            else ShowWindow(existing, SW_SHOW);
            HWND fg = GetForegroundWindow();
            DWORD fgTid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
            DWORD myTid = GetCurrentThreadId();
            if (fgTid && fgTid != myTid) AttachThreadInput(myTid, fgTid, TRUE);
            BringWindowToTop(existing);
            SetForegroundWindow(existing);
            if (fgTid && fgTid != myTid) AttachThreadInput(myTid, fgTid, FALSE);
        }
        ReleaseSingleInstanceMutex();
        return 0;
    }

    GdiplusStartupInput gdipIn{};
    ULONG_PTR gdipToken = 0;
    GdiplusStartup(&gdipToken, &gdipIn, nullptr);
    ui::InitEmbeddedFonts();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    {
        wchar_t eb[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, eb, MAX_PATH);
        if (wchar_t* sl = wcsrchr(eb, L'\\')) *sl = 0;
        InitLanguage(eb);
    }

    g_iconBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 48, 48, LR_DEFAULTCOLOR));
    g_iconSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));

    DWORD existingPid = FindLarpPid();
    if (existingPid != 0) {
        HWND w = FindWindowForPid(existingPid);
        if (w) {
            ApplyIconsToWindow(w);
            FocusGameWindowDirectly(w, existingPid);
        } else {
            MessageBoxW(nullptr, T(L"GTA VI (Kozmos) \u015Fu anda zaten a\u00E7\u0131k!"), L"KOZMOS \u2022 GTA VI", MB_OK | MB_ICONINFORMATION);
        }
        GdiplusShutdown(gdipToken);
        return 0;
    }

    wchar_t baseBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, baseBuf, MAX_PATH);
    wchar_t* lastSlash = wcsrchr(baseBuf, L'\\');
    if (lastSlash) *lastSlash = L'\0';
    g_baseDir = baseBuf;
    g_savesLiveDir = g_baseDir + L"\\data\\7952987A\\saves";
    g_kozSavesDir = g_baseDir + L"\\data\\7952987A\\kozmos-saves";
    g_activeFile = g_kozSavesDir + L"\\_active.txt";
    g_backupRoot = g_baseDir + L"\\data\\7952987A\\kozmos-backup";
    g_playLogErr = g_baseDir + L"\\logs\\play.log.err";

    kz::InitPaths(g_baseDir);
    if (kzcln::HasConflicts(g_baseDir) && !kzd::GameRunning()) {
        kzcln::CleanConflicts(g_baseDir);
    }
    kzcln::SyncStagedPolisMod(g_baseDir);
    kzcln::SilenceMfgPopup(g_baseDir);
    // paket guncellemesinden kalan eski launcher / yarim dosya
    DeleteFileW((g_baseDir + L"\\Kozmos.exe.old").c_str());
    DeleteFileW((g_baseDir + L"\\Kozmos.exe.kzyeni").c_str());
    kz::RefreshUpdateInfo();
    kz::Load(g_baseDir);
    kz::ApplyDubSubState(g_baseDir, kz::ReadModToggleIni(g_baseDir, L"dublaj", 1) != 0,
                         kz::ReadModToggleIni(g_baseDir, L"altyazi", 1) != 0);
    kzcom::LoadSession(g_baseDir);
    kzfx::InitAudio();
    {
        std::string kzCfg = kz::ReadAll(g_baseDir + L"\\kozmos\\kozmos.ini");
        kzfx::g_audioEnabled = (kz::IniGet(kzCfg, "ui_ses", "1") != "0");
    }

    std::wstring prevAct = ReadActiveProfile();
    if (!prevAct.empty()) SyncLiveToProfile(prevAct);
    LoadProfiles();

    std::wstring gameDir = ReadGameDirFromBase(g_baseDir);
    std::wstring splashPng = gameDir + L"\\xbs_splash.png";
    std::wstring logoPng = gameDir + L"\\xbs_logo_480.png";
    g_heroImg = LoadBitmapFromResource(200);
    g_introImg = LoadBitmapFromResource(202);
    g_ytThumbImg = LoadBitmapFromResource(203);
    if (GetFileAttributesW(splashPng.c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_splashImg = Image::FromFile(splashPng.c_str());
    }
    if (GetFileAttributesW(logoPng.c_str()) != INVALID_FILE_ATTRIBUTES) {
        g_logoImg = Image::FromFile(logoPng.c_str());
    }

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int waW = wa.right - wa.left, waH = wa.bottom - wa.top;
    HDC sdc = GetDC(nullptr);
    float dpiS = sdc ? (GetDeviceCaps(sdc, LOGPIXELSY) / 96.0f) : 1.0f;
    if (sdc) ReleaseDC(nullptr, sdc);
    if (dpiS < 1.0f) dpiS = 1.0f;
    int initW = static_cast<int>(1420.0f * dpiS);
    int initH = static_cast<int>(840.0f * dpiS);
    if (initW > (int)(waW * 0.92f)) {
        float k = (waW * 0.92f) / initW;
        initW = static_cast<int>(initW * k);
        initH = static_cast<int>(initH * k);
    }
    if (initH > (int)(waH * 0.92f)) {
        float k = (waH * 0.92f) / initH;
        initW = static_cast<int>(initW * k);
        initH = static_cast<int>(initH * k);
    }
    g_scrW = std::max(960, initW);
    g_scrH = std::max(600, initH);
    g_fixedW = g_scrW;
    g_fixedH = g_scrH;
    g_scale = std::min(static_cast<REAL>(g_scrW) / 1440.0f, static_cast<REAL>(g_scrH) / 860.0f);
    if (g_scale < 0.72f) g_scale = 0.72f;
    if (g_scale > 1.45f) g_scale = 1.45f;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = g_iconBig;
    wc.hIconSm = g_iconSmall;
    wc.lpszClassName = L"KozmosAAALauncher";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        L"KozmosAAALauncher",
        L"Grand Theft Auto VI \u2022 Kozmos Launcher",
        WS_OVERLAPPED | WS_CAPTION | WS_MINIMIZEBOX | WS_SYSMENU | WS_CLIPCHILDREN,
        wa.left + (waW - g_scrW) / 2, wa.top + (waH - g_scrH) / 2, g_scrW, g_scrH,
        nullptr, nullptr, hInst, nullptr
    );
    g_mainHwnd = hwnd;
    if (HMENU sm = GetSystemMenu(hwnd, FALSE)) {
        DeleteMenu(sm, SC_SIZE, MF_BYCOMMAND);
        DeleteMenu(sm, SC_MAXIMIZE, MF_BYCOMMAND);
    }
    ApplyWindowChrome(hwnd);
    BuildBgCaches(hwnd);
    ApplyIconsToWindow(hwnd);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    g_introActive = true;
    g_introStartTick = GetTickCount64();
    StartUiAnim(hwnd);
    kzfx::SfxIntro();
    UpdateWindow(hwnd);
    // arka planda VODKA surum kontrolu (6 saatte bir internete cikar, yoksa onbellek)
    kz::RunUpdater(hwnd, L"check", 100, T(L"Kontrol ediliyor..."));
    // arka planda GitHub Releases uzerinden yeni Kozmos surumu kontrolu
    kz::StartGithubCheck(hwnd, false);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_bgMenuDc) { DeleteDC(g_bgMenuDc); DeleteObject(g_bgMenuBmp); }
    if (g_bgLoadDc) { DeleteDC(g_bgLoadDc); DeleteObject(g_bgLoadBmp); }
    if (g_backDc)   { DeleteDC(g_backDc);   DeleteObject(g_backBmp); }
    FreeRenderCaches();
    StopHiResTimer();
    if (g_heroImg) { delete g_heroImg; g_heroImg = nullptr; }
    if (g_introImg) { delete g_introImg; g_introImg = nullptr; }
    if (g_ytThumbImg) { delete g_ytThumbImg; g_ytThumbImg = nullptr; }
    if (g_splashImg) { delete g_splashImg; g_splashImg = nullptr; }
    if (g_logoImg) { delete g_logoImg; g_logoImg = nullptr; }
    if (g_launcherProc) { CloseHandle(g_launcherProc); g_launcherProc = nullptr; }
    kzfx::ShutdownAudio(false);
    ui::ShutdownEmbeddedFonts();
    GdiplusShutdown(gdipToken);
    CoUninitialize();
    ReleaseSingleInstanceMutex();
    return 0;
}
