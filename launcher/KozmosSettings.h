// KozmosSettings.h - Kozmos launcher "AYARLAR" paneli
//
// Kozmos.cpp icinde, ConfirmDeleteProfile'dan sonra include edilir (oradaki global'leri kullanir).
// Dosya sahipligi:
//   kozmos\kozmos.ini                 -> Kozmos'a ait ayarlar (cozunurluk, ekran, konsol, post-fx, tus profili...)
//   data\7952987A\settings.ini        -> VODKA'nin kendi grafik ayarlari (F10 ile ayni dosya; sadece degisen anahtarlar yazilir)
//   options.ini                       -> stream_budget / frame_rate
//   mods\KozmosCoop.ini (+ .asi/.asi.off) -> co-op hizli ayarlari
//   vodka\bindings.ini <-> kozmos\bindings\*.ini -> tus profili degisimi
//   kozmos\updater.ini, kozmos\KozmosUpdater.exe -> guncelleme
//   game-dir.txt + mods\KozmosRpfMods.ini (game_dir) -> oyun klasoru (rpf_dir'e asla dokunulmaz)
// Oyun klasorune ve D:\KozmosDublaj'a hicbir sey yazilmaz.
#pragma once
#include <shobjidl.h>
#include <shellapi.h>
#include <map>
#include "KozmosScore.h"  // sistem puani ve onerilen ayarlar (setup ile ortak)
#include "KozmosSafe.h"   // 8 GB VRAM / AMD guvenli profil (setup ile ortak)
#include "KozmosDiag.h"   // SISTEM > PC TANILAMA
#include "KozmosPkg.h"    // Kozmos guncelleme paketi
#include "KozmosGitHubUpdate.h"  // GitHub Releases tek tikla guncelleme
#include "KozmosRuntimes.h"  // DLSS 5 / Ray Reconstruction / XeSS / FSR bilesenleri
#include "KozmosClean.h"     // Kayitsiz guvenli cakisim temizligi
#define WM_KZ_RT (WM_APP + 42)
#define WM_KZ_GH_CHECK_DONE (WM_APP + 43)
#define WM_KZ_GH_INSTALL_DONE (WM_APP + 44)
#define WM_KZ_GH_PROGRESS (WM_APP + 45)
#define WM_KZ_HS_DONE (WM_APP + 46)

#ifndef KOZMOS_VERSION
#define KOZMOS_VERSION L"1.1.5"
#endif

namespace kz {

// ------------------------------------------------------------------ text/file helpers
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
static std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n' || s[a] == '"')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n' || s[b - 1] == '"')) --b;
    return s.substr(a, b - a);
}
static std::string Lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
static bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool IsDir(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
static std::string ReadAll(const std::wstring& p) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER sz{};
    GetFileSizeEx(h, &sz);
    if (sz.QuadPart <= 0 || sz.QuadPart > (16 << 20)) { CloseHandle(h); return ""; }
    std::string s((size_t)sz.QuadPart, 0);
    DWORD rd = 0;
    ReadFile(h, &s[0], (DWORD)s.size(), &rd, nullptr);
    CloseHandle(h);
    s.resize(rd);
    return s;
}
static bool WriteAll(const std::wstring& p, const std::string& s) {
    std::wstring dir = p.substr(0, p.find_last_of(L'\\'));
    EnsureDirTree(dir);
    std::wstring tmp = p + L".kztmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    BOOL ok = s.empty() ? TRUE : WriteFile(h, s.data(), (DWORD)s.size(), &w, nullptr);
    CloseHandle(h);
    if (!ok || w != s.size()) { DeleteFileW(tmp.c_str()); return false; }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { DeleteFileW(tmp.c_str()); return false; }
    return true;
}

// Satir tabanli INI okuma/yazma: dosyanin yorumlari, sirasi ve "a = b" / "a=b" bicimi korunur.
static bool LineKey(const std::string& line, const std::string& key, size_t& valStart, size_t& valEnd) {
    size_t i = 0;
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
    if (i < line.size() && (line[i] == ';' || line[i] == '#' || line[i] == '[')) return false;
    if (line.compare(i, key.size(), key) != 0) return false;
    size_t j = i + key.size();
    while (j < line.size() && (line[j] == ' ' || line[j] == '\t')) ++j;
    if (j >= line.size() || line[j] != '=') return false;
    ++j;
    while (j < line.size() && (line[j] == ' ' || line[j] == '\t')) ++j;
    valStart = j;
    valEnd = line.size();
    while (valEnd > valStart && (line[valEnd - 1] == '\r' || line[valEnd - 1] == ' ' || line[valEnd - 1] == '\t')) --valEnd;
    return true;
}
static std::string IniGet(const std::string& text, const std::string& key, const std::string& def = "") {
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        size_t vs, ve;
        if (LineKey(line, key, vs, ve)) return Trim(line.substr(vs, ve - vs));
        a = b + 1;
    }
    return def;
}
static void IniSet(std::string& text, const std::string& key, const std::string& val, const std::string& section, bool spaced) {
    std::string eol = (text.find("\r\n") != std::string::npos || text.empty()) ? "\r\n" : "\n";
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        size_t vs, ve;
        if (LineKey(line, key, vs, ve)) {
            text.replace(a + vs, ve - vs, val);
            return;
        }
        a = b + 1;
    }
    std::string nl = key + (spaced ? " = " : "=") + val + eol;
    if (!section.empty()) {
        std::string hdr = "[" + section + "]";
        size_t h = text.find(hdr);
        if (h != std::string::npos) {
            size_t e = text.find('\n', h);
            if (e != std::string::npos) { text.insert(e + 1, nl); return; }
            text += eol + nl;
            return;
        }
        if (!text.empty() && text.back() != '\n') text += eol;
        text += hdr + eol + nl;
        return;
    }
    if (!text.empty() && text.back() != '\n') text += eol;
    text += nl;
}

static constexpr const char* kDefaultDiscordUrl = "https://discord.gg/xC7tJPDtSa";

// ------------------------------------------------------------------ model
enum Tab { T_SISTEM, T_GRAFIK, T_EKRAN, T_KONTROL, T_COOP, T_OYUN, T_GUNCEL, T_DESTEK, T__COUNT };
static const wchar_t* kTabNames[T__COUNT] = {
    L"S\u0130STEM", L"GRAF\u0130K", L"EKRAN", L"KONTROLLER", L"CO-OP", L"OYUN & MODLAR", L"G\u00DCNCELLEME", L"DESTEK"};

enum RowId {
    R_SIMPLE_MODE, R_PRESET, R_FPS, R_UPSCALER, R_UPMODE, R_FG, R_FGEN, R_SHARP, R_REFLEX, R_TEXDETAIL,
    R_MBLUR, R_RAINFIX, R_DOF, R_HEAT, R_VIG, R_AIMVIG, R_DARKEDGE, R_FPFOV,
    R_AMD_SAFE, R_AMD_GLASS, R_AMD_ALIAS, R_AMD_RDNA,
    R_NR, R_NRSCALE, R_RR, R_FWARP, R_HDR, R_NVRT,
    R_RES, R_DISPLAY, R_CONSOLE, R_STREAM, R_INTRO, R_ACCENT,
    R_KEYS,
    R_C_ENABLED, R_C_NATIVEAIM, R_C_MENUMOUSE, R_C_NATIVEACT, R_C_AUTOPAD, R_C_PROMPTS,
    R_C_AIMSENS, R_C_STICKSENS, R_C_INVERTY, R_C_WHEELWEP, R_C_SPRINTMODE, R_C_WALKSCALE,
    R_C_KBDRIVE, R_C_AUTOCENTER, R_C_GASRAMP, R_C_GASFALL, R_C_AIRBUMPER, R_C_AIRTKL,
    R_COOP, R_NICK, R_HOST, R_PORT, R_PVP, R_TRAFFIC,
    R_UI_SFX, R_GAMEDIR, R_RPF, R_MODS, R_HOMESTEAD, R_SAVES,
    R_UPD_DISCORD, R_UPD_PKG, R_UPD_INFO, R_UPD_AUTO, R_UPD_CHANNEL,
    R__COUNT
};
enum RowKind { K_CHOICE, K_TEXT, K_INFO };
enum Action {
    A_NONE, A_PICK_GAMEDIR, A_UPD_CHECK, A_UPD_NOW, A_UPD_ROLLBACK, A_OPEN_LOGS, A_OPEN_FOLDER, A_OPEN_DISCORD,
    A_PKG_INSTALL, A_PKG_ROLLBACK, A_PKG_RESTART, A_PKG_FOLDER, A_GH_CHECK, A_GH_UPDATE,
    A_MOD_T0, A_MOD_T1, A_MOD_T2, A_MOD_T3, A_MOD_T4, A_MOD_ADD, A_MOD_REFRESH, A_MODS_FOLDER,
    A_HS_INSTALL, A_HS_ZIP, A_HS_PAGE, A_HS_REMOVE,
    A_SAVES_BACKUP, A_SAVES_RESTORE, A_SAVES_FOLDER,
    A_RT_NR, A_RT_RR, A_RT_CORE, A_RT_AMD
};
struct ModItem { std::wstring file, name, ext; bool on = false, locked = false; std::wstring note; };

struct KeyBind {
    const char* iniKey;
    const wchar_t* category;
    const wchar_t* label;
    std::string cur;
    std::string loaded;
    bool multiCapable = true;
    bool readOnly = false;
    int specialKind = 0;  // 0=bindings.ini, 1=menu_key/ayar_tusu (F10), 2=panel_key (F9), 3=read-only Kozmos
};

struct Opt { std::wstring label; std::string value; };
struct Row {
    RowId id = R_PRESET;
    Tab tab = T_GRAFIK;
    RowKind kind = K_CHOICE;
    std::wstring label, hint;
    std::vector<Opt> opts;
    int sel = -1, loadedSel = -1;
    std::wstring text, loadedText;
    int maxLen = 0;
    int charset = 0;  // 0 serbest, 1 rakam, 2 ip/host
    std::vector<std::wstring> lines;  // K_INFO
    std::vector<std::pair<Action, std::wstring>> actions;
};

struct Paths {
    std::wstring base, vodkaSettings, options, kozIni, updIni, updStatus, updLog, updExe,
        coopIni, coopAsi, coopAsiOff, bindLive, bindDir, gameDirTxt, rpfIni, rpfDll, rpfDllOff, trYamaIni;
};

// Kalite paketleri: VODKA settings.ini [untested] anahtarlari (0=En Yuksek FPS/dusuk, 1=Performans/orta, 2=Dengeli/yuksek [Series X dengi], 3=Kalite/ultra [guvenli amiral gemisi])
struct TierKV { const char* k; const char* v[4]; };
static const TierKV kTier[] = {
    {"directional_shadow_quality", {"low", "medium", "high", "high"}},
    {"local_shadow_quality", {"low", "medium", "high", "high"}},
    {"global_illumination_quality", {"low", "medium", "medium", "high"}},
    {"lighting_quality", {"low", "medium", "medium", "high"}},
    {"mirror_quality", {"low", "medium", "high", "high"}},
    {"particle_quality", {"low", "medium", "medium", "medium"}},
    {"reflection_quality", {"low", "low", "medium", "high"}},
    {"subsurface_scatter_quality", {"low", "medium", "medium", "high"}},
    {"pom_quality", {"low", "medium", "medium", "medium"}},
    {"shadow_alpha_shadow_quality", {"low", "medium", "medium", "high"}},
    {"shadow_soft_shadows", {"medium", "medium", "high", "high"}},
    {"tessellation", {"low", "medium", "high", "high"}},
    {"tree_quality", {"low", "medium", "medium", "medium"}},
    {"imposter_quality", {"low", "medium", "medium", "high"}},
    {"volumetrics_quality", {"low", "medium", "medium", "high"}},
    {"volumetrics_lighting_quality", {"low", "medium", "medium", "medium"}},
    {"water_quality", {"low", "medium", "high", "high"}},
    {"water_lighting_quality", {"medium", "medium", "high", "high"}},
    {"decal_quality", {"low", "medium", "high", "high"}},
    {"timecycle_quality", {"low", "medium", "medium", "high"}},
    {"bvh_quality", {"low", "low", "medium", "medium"}},
    {"rt_directional_shadows", {"low", "low", "medium", "high"}},
    {"rt_local_shadows", {"low", "low", "medium", "high"}},
    {"rt_dynamic_shadows", {"off", "off", "off", "off"}},
    {"directional_screen_space_shadow_quality", {"0", "0", "0", "0"}},
    {"world_height_shadow_quality", {"0", "0", "0", "0"}},
    {"grass_lod", {"0.5", "0.85", "1", "1"}},
    {"lod_scale", {"0.65", "0.85", "1", "1"}},
    {"vehicle_hd_count", {"2", "3", "4", "4"}},
};
static const char* kTierUpMode[4] = {"performance", "balanced", "quality", "quality"};
static const char* kTierTex[4] = {"1 level down", "full", "full", "full"};

// VODKA'nin stok (GTA V PC tarzi) tus duzeni + Kozmos zorunlulari
static const char* kGta5Bindings =
    "# Kozmos - GTA V PC Klasik tus duzeni (cekirdegin stok duzeni temel alindi)\r\n"
    "# Shift kos, Space zipla / el freni, R sarjor, F araca bin, Tab silah carki, Q siper,\r\n"
    "# Ctrl comel, C arkaya bak, V kamera, E etkilesim, N korna, H farlar, Sol ok radyo.\r\n"
    "# Canli duzenleme: F10 -> Controls\r\n"
    "Sensitivity = 0.135\r\nNativeAim = 1\r\nAimSensitivity = 0.0015\r\nInvertY = 0\r\nMenuMouse = 1\r\n"
    "Prompts = keys\r\nAutoPadLayout = 1\r\nKeyboardDriving = 1\r\nVehicleAutoCenter = off\r\nNativeActions = 1\r\n"
    "WheelWeaponSwitch = 1\r\nHeadlights = H\r\nQuickThrow = G\r\nSwitchShoulder = X\r\nDive = Ctrl\r\n"
    "VehicleAim = Mouse2\r\nHorn = N\r\nHandbrake = Space\r\nAircraftYawLeft = Q\r\nAircraftYawRight = E\r\n"
    "AircraftPitchForward = Shift\r\nAircraftPitchBack = Ctrl\r\nAircraftGear = G\r\nFocus = CapsLock, Mouse4\r\n"
    "RightStickMouse = Alt\r\nMoveUp = W\r\nMoveDown = S\r\nMoveLeft = A\r\nMoveRight = D\r\nSprint = none\r\n"
    "SprintMode = tap\r\nRT = Mouse1\r\nLT = Mouse2\r\nA = Shift, Enter\r\nB = R, Backspace\r\nX = Space, X\r\n"
    "Y = F\r\nLB = Tab\r\nRB = Q, Mouse5\r\nLS = Ctrl\r\nRS = C, Mouse3\r\nMenu = Esc\r\nView = V\r\n"
    "DpadUp = Up\r\nDpadDown = Down\r\nDpadLeft = Left\r\nDpadRight = E, Right\r\n"
    "LookUp = I\r\nLookDown = K\r\nLookLeft = J\r\nLookRight = L\r\n";

static const char* kKozmosDefaultBindings =
    "# Kozmos Ozel tus duzeni (canli duzenleme: F10 -> Kontroller)\r\n"
    "Sensitivity = 0.135\r\nNativeAim = 1\r\nAimSensitivity = 0.0020\r\nInvertY = 0\r\nMenuMouse = 1\r\n"
    "AutoPadLayout = 0\r\nWheelArrows = 1\r\nWheelRecenter = 400\r\n"
    "Prompts = keys\r\nKeyboardDriving = 1\r\nVehicleAutoCenter = off\r\nNativeActions = 1\r\nWheelWeaponSwitch = 0\r\n"
    "Headlights = H\r\nQuickThrow = none\r\nSwitchShoulder = X\r\nDive = Ctrl\r\nVehicleAim = Mouse2\r\n"
    "Horn = N\r\nHandbrake = Space\r\nAircraftYawLeft = Q\r\nAircraftYawRight = E\r\n"
    "AircraftPitchForward = Shift\r\nAircraftPitchBack = Ctrl\r\nAircraftGear = G\r\nFocus = CapsLock, Mouse4\r\n"
    "RightStickMouse = Mouse5\r\nMoveUp = W\r\nMoveDown = S\r\nMoveLeft = A\r\nMoveRight = D\r\n"
    "Sprint = none\r\nSprintMode = tap\r\nRT = Mouse1\r\nLT = Mouse2\r\nA = Space, Enter\r\n"
    "B = Ctrl, Backspace\r\nX = R, G\r\nY = F\r\nLB = Tab, Q\r\nRB = E\r\nLS = Shift\r\nRS = C\r\n"
    "Menu = Esc, P\r\nView = M\r\nDpadUp = Up, T\r\nDpadDown = Down\r\nDpadLeft = Mouse3, Left\r\n"
    "DpadRight = Right\r\nLookUp = I\r\nLookDown = K\r\nLookLeft = J\r\nLookRight = L\r\n";

static const char* kVodkaStockBindings =
    "# Cekirdek stok varsayilan tus duzeni\r\n"
    "Sensitivity = 0.135\r\nNativeAim = 1\r\nAimSensitivity = 0.0015\r\nInvertY = 0\r\nMenuMouse = 1\r\n"
    "Prompts = auto\r\nAutoPadLayout = 1\r\nKeyboardDriving = 1\r\nVehicleAutoCenter = auto\r\n"
    "GasRiseMs = 0\r\nGasFallMs = 250\r\nNativeActions = 1\r\nAircraftTenkeyless = 0\r\n"
    "WheelWeaponSwitch = 1\r\nHeadlights = H\r\nQuickThrow = G\r\nSwitchShoulder = X\r\nDive = Ctrl\r\n"
    "VehicleAim = Mouse2\r\nHorn = N\r\nHandbrake = Space\r\nAircraftYawLeft = Q\r\nAircraftYawRight = E\r\n"
    "AircraftPitchForward = Shift\r\nAircraftPitchBack = Ctrl\r\nAircraftGear = G\r\nFocus = CapsLock, Mouse4\r\n"
    "RightStickMouse = Alt\r\nMoveUp = W\r\nMoveDown = S\r\nMoveLeft = A\r\nMoveRight = D\r\nSprint = none\r\n"
    "SprintMode = tap\r\nRT = Mouse1\r\nLT = Mouse2\r\nA = Shift, Enter\r\nB = R, Backspace\r\nX = Space, X\r\n"
    "Y = F\r\nLB = Tab\r\nRB = Q, Mouse5\r\nLS = Ctrl\r\nRS = C, Mouse3\r\nMenu = Esc\r\nView = V\r\n"
    "DpadUp = Up\r\nDpadDown = Down\r\nDpadLeft = Left\r\nDpadRight = E, Right\r\n"
    "LookUp = I\r\nLookDown = K\r\nLookLeft = J\r\nLookRight = L\r\n";

struct State {
    Paths p;
    std::vector<Row> rows;
    Tab tab = T_GRAFIK;
    int focusRow = -1;
    int ctrlView = 0;  // 0=tus atamalari, 1=etkinlestirme & hassasiyet
    std::vector<KeyBind> binds;
    int bindCapture = -1;
    bool bindAppendMode = false;
    int bindScroll = 0;
    int bindVisRows = 6;
    int bindTotalRows = 0;
    int tabScroll = 0;
    int tabScrollMax = 0;
    std::wstring updInstalled, updTarget, updChannel, updLastCheck, updMessage, updLogTail;
    bool updAvailable = false;
    bool updBusy = false;
    std::wstring updBusyText;
    std::string discordUrl;
    std::string dubMod = "full";
    bool loaded = false;
    bool dirty = false;
    kzsc::Hw hw;
    kzsc::Rec rec;
    bool hwDone = false;
    int lastPlayFps = 0;
    int sysLevel = 1;
    int sysMode = 0;
    int sysView = 0;             // 0 puan & oneri, 1 PC tanilama
    kzd::Result diag;
    bool diagBusy = false, diagStarted = false;
    ULONGLONG clearArmUntil = 0;  // TEMIZLE iki adimli onay
    std::vector<ModItem> mods;
    int modSel = 0;
    int modScroll = 0;
    int modScrollMax = 0;
    bool pkgRestart = false;
    kzgh::ReleaseInfo ghRel;
    bool ghBusy = false;
    bool ghChecked = false;
    std::wstring ghBusyText;
    bool ghInstalling = false;
    int ghPct = 0;
    std::wstring ghPhase;
    bool hsBusy = false;
    std::wstring hsStatus;
};
static State S;

static Row* FindRow(RowId id) {
    for (auto& r : S.rows) if (r.id == id) return &r;
    return nullptr;
}
static int OptIndex(const Row& r, const std::string& v) {
    std::string lv = Lower(Trim(v));
    for (size_t i = 0; i < r.opts.size(); ++i) if (Lower(r.opts[i].value) == lv) return (int)i;
    return -1;
}
static std::string SelVal(RowId id) {
    Row* r = FindRow(id);
    if (!r || r->sel < 0 || r->sel >= (int)r->opts.size()) return "";
    return r->opts[r->sel].value;
}
static bool Changed(RowId id) {
    Row* r = FindRow(id);
    if (!r) return false;
    return r->kind == K_TEXT ? (r->text != r->loadedText) : (r->sel != r->loadedSel && r->sel >= 0);
}

static void InitPaths(const std::wstring& base) {
    Paths& p = S.p;
    p.base = base;
    p.vodkaSettings = base + L"\\data\\7952987A\\settings.ini";
    p.options = base + L"\\options.ini";
    p.kozIni = base + L"\\kozmos\\kozmos.ini";
    p.updIni = base + L"\\kozmos\\updater.ini";
    p.updStatus = base + L"\\kozmos\\state\\update-status.ini";
    p.updLog = base + L"\\kozmos\\logs\\updater.log";
    p.updExe = base + L"\\kozmos\\KozmosUpdater.exe";
    p.coopIni = base + L"\\mods\\KozmosCoop.ini";
    p.coopAsi = base + L"\\mods\\KozmosCoop.asi";
    p.coopAsiOff = base + L"\\mods\\KozmosCoop.asi.off";
    p.bindLive = base + L"\\vodka\\bindings.ini";
    p.bindDir = base + L"\\kozmos\\bindings";
    p.gameDirTxt = base + L"\\game-dir.txt";
    p.rpfIni = base + L"\\mods\\KozmosRpfMods.ini";
    p.rpfDll = base + L"\\mods\\KozmosRpfMods.dll";
    p.rpfDllOff = base + L"\\mods\\KozmosRpfMods.dll.off";
    p.trYamaIni = base + L"\\vodka\\tr_yama\\tr_yama.ini";
}

static bool HasFullDubArchive() {
    return Exists(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf");
}

static Row MkChoice(RowId id, Tab t, const wchar_t* label, const wchar_t* hint, std::vector<Opt> opts) {
    Row r; r.id = id; r.tab = t; r.kind = K_CHOICE; r.label = label; r.hint = hint ? hint : L""; r.opts = std::move(opts);
    return r;
}
static Row MkText(RowId id, Tab t, const wchar_t* label, const wchar_t* hint, int maxLen, int charset) {
    Row r; r.id = id; r.tab = t; r.kind = K_TEXT; r.label = label; r.hint = hint ? hint : L""; r.maxLen = maxLen; r.charset = charset;
    return r;
}
static Row MkInfo(RowId id, Tab t, const wchar_t* label) {
    Row r; r.id = id; r.tab = t; r.kind = K_INFO; r.label = label;
    return r;
}

static std::wstring ReadGameDir() {
    std::string s = Trim(ReadAll(S.p.gameDirTxt));
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF) s = Trim(s.substr(3));
    size_t nl = s.find_first_of("\r\n");
    if (nl != std::string::npos) s = Trim(s.substr(0, nl));
    return W(s);
}

// Cekirdek gunlugunden gelen satirlarda arayuzde yalnizca Kozmos adi gorunur
// vodka\kozmos-cekirdek.txt: cekirdek Kozmos derlemesi (ilk satir surum)
static bool IsKozmosCore() { return Exists(S.p.base + L"\\vodka\\kozmos-cekirdek.txt"); }
static std::string KozmosCoreVersion() {
    std::string t = ReadAll(S.p.base + L"\\vodka\\kozmos-cekirdek.txt");
    if (t.size() >= 3 && (unsigned char)t[0] == 0xEF) t = t.substr(3);
    size_t e = t.find_first_of("\r\n");
    t = Trim(e == std::string::npos ? t : t.substr(0, e));
    return t.empty() ? std::string("?") : t;
}
static std::string BrandText(std::string l) {
    static const char* from[] = {"skuza-oss/vodka", "VODKA", "Vodka", "vodka"};
    static const char* to[] = {"Kozmos \xC3\x87" "ekirdek", "Kozmos \xC3\x87" "ekirdek", "Kozmos \xC3\x87" "ekirdek", "\xC3\xA7" "ekirdek"};
    for (int i = 0; i < 4; ++i) {
        size_t k = 0, n = strlen(from[i]);
        while ((k = l.find(from[i], k)) != std::string::npos) { l.replace(k, n, to[i]); k += strlen(to[i]); }
    }
    return l;
}
static void RefreshUpdateInfo() {
    std::string st = ReadAll(S.p.updStatus);
    std::string upd = ReadAll(S.p.updIni);
    S.updInstalled = W(IniGet(st, "installed"));
    if (S.updInstalled.empty()) {
        std::string v = Trim(ReadAll(S.p.base + L"\\vodka\\VERSION.txt"));
        S.updInstalled = W(v);
    }
    S.updTarget = W(IniGet(st, "target"));
    S.updAvailable = IniGet(st, "available") == "1";
    std::string lc = IniGet(st, "last_check");
    for (auto& c : lc) if (c == 'T') c = ' ';
    S.updLastCheck = W(lc);
    std::string msg = IniGet(st, "message");
    S.updMessage = W(msg);
    S.updChannel = W(IniGet(upd, "channel", "latest"));
    // son 3 log satiri
    std::string log = ReadAll(S.p.updLog);
    std::vector<std::string> ls;
    size_t a = 0;
    while (a < log.size()) {
        size_t b = log.find('\n', a);
        if (b == std::string::npos) b = log.size();
        std::string l = Trim(log.substr(a, b - a));
        if (!l.empty()) ls.push_back(l);
        a = b + 1;
    }
    S.updLogTail.clear();
    S.updMessage = W(BrandText(msg));
    for (size_t i = ls.size() > 2 ? ls.size() - 2 : 0; i < ls.size(); ++i) {
        std::string l = BrandText(ls[i]);
        size_t rb = l.find("] ");
        if (!l.empty() && l[0] == '[' && rb != std::string::npos) l = l.substr(rb + 2);
        if (l.size() > 110) l = l.substr(0, 107) + "...";
        S.updLogTail += W(l) + L"\n";
    }
    Row* pk = FindRow(R_UPD_PKG);
    if (pk) {
        pk->lines.clear();
        std::wstring ver = kzpk::InstalledVersion(S.p.base, KOZMOS_VERSION);
        bool canRb = !kzpk::ReadSmallA(kzpk::LastFile(S.p.base)).empty();
        std::wstring st;
        if (S.ghBusy) st = S.ghBusyText;
        else if (S.ghRel.ok && S.ghRel.updateAvailable && !S.ghRel.zipUrl.empty()) st = T(L"YEN\u0130 S\u00DCR\u00DCM HAZIR: v") + W(S.ghRel.version);
        else if (S.ghRel.ok && S.ghRel.updateAvailable) st = T(L"Yeni s\u00FCr\u00FCm v") + W(S.ghRel.version) + T(L" (GitHub'da mevcut)");
        else if (S.ghRel.ok) st = T(L"G\u00FCncel \u2714");
        else if (S.ghChecked && !S.ghRel.error.empty()) st = T(L"Kontrol edilemedi");
        else st = T(L"Kontrol ediliyor...");
        pk->lines.push_back(T(L"Kurulu Kozmos:  v") + ver + L"   \u2022   " + st + (canRb ? T(L"   \u2022  Geri al\u0131nabilir") : std::wstring()));
        pk->lines.push_back(T(L"G\u00FCncellemeler GitHub'dan tek t\u0131kla indirilir (SHA-256 do\u011Frulan\u0131r, eski dosyalar yedeklenir)."));
        pk->actions.clear();
        if (S.pkgRestart) pk->actions.push_back({A_PKG_RESTART, T(L"LAUNCHER'I YEN\u0130" L"DEN BA\u015ELAT")});
        if (!S.ghBusy && S.ghRel.ok && S.ghRel.updateAvailable && !S.ghRel.zipUrl.empty()) {
            pk->actions.push_back({A_GH_UPDATE, T(L"G\u0130THUB'DAN G\u00DCNCELLE (v") + W(S.ghRel.version) + L")"});
        }
        if (!S.ghBusy) pk->actions.push_back({A_GH_CHECK, T(L"G\u00DCNCELLEME KONTROL ET")});
        pk->actions.push_back({A_PKG_INSTALL, T(L"ELLE PAKET SE\u00C7")});
        if (canRb) pk->actions.push_back({A_PKG_ROLLBACK, T(L"SON KURULUMU GER\u0130 AL")});
        pk->actions.push_back({A_PKG_FOLDER, T(L"YEDEK KLAS\u00D6R\u00DC")});
    }
    Row* dsc = FindRow(R_UPD_DISCORD);
    if (dsc) {
        dsc->lines.clear();
        dsc->lines.push_back(T(L"G\u00FCncel Kozmos Launcher s\u00FCr\u00FCmleri, T\u00FCrk\u00E7" L"e dublaj duyurular\u0131 ve proje deste\u011Fi Discord sunucumuzdan payla\u015F\u0131l\u0131r (discord.gg/xC7tJPDtSa)."));
        dsc->lines.push_back(T(L"Projenin b\u00FCt\u00E7" L"e ve dublaj s\u00FCreci hakk\u0131nda ayr\u0131nt\u0131l\u0131 bilgi i\u00E7in DESTEK sekmesine bakabilirsiniz."));
        dsc->actions = {{A_OPEN_DISCORD, T(L"DISCORD'A KATIL")}};
    }
    Row* info = FindRow(R_UPD_INFO);
    if (info && IsKozmosCore()) {
        // Kozmos'un kendi derledigi cekirdek: resmi surum indirilmez, guncellemeler Kozmos paketiyle gelir
        info->lines.clear();
        info->lines.push_back(T(L"Kurulu \u00C7" L"ekirdek:  v") + W(KozmosCoreVersion()) + T(L"   \u2022  Kozmos derlemesi"));
        info->lines.push_back(T(L"\u00C7" L"ekirdek g\u00FCncellemeleri Kozmos g\u00FCncelleme paketiyle gelir. Kaynak kodu ve lisans: kozmos\\licenses\\cekirdek"));
        info->actions.clear();
        info->actions.push_back({A_OPEN_LOGS, T(L"LOG KLAS\u00D6R\u00DC")});
    } else if (info) {
        info->lines.clear();
        std::wstring chName = (Lower(U8(S.updChannel)) == "stable") ? T(L"Onayl\u0131 (arkada\u015F kanal\u0131)") : T(L"En Yeni (test kanal\u0131)");
        info->lines.push_back(T(L"Kurulu \u00C7" L"ekirdek:  v") + (S.updInstalled.empty() ? std::wstring(L"?") : S.updInstalled) + T(L"     Kanal: ") + chName);
        std::wstring durum;
        if (S.updBusy) durum = S.updBusyText;
        else if (S.updAvailable) durum = T(L"YEN\u0130 S\u00DCR\u00DCM HAZIR: v") + S.updTarget;
        else if (!S.updTarget.empty()) durum = T(L"G\u00FCncel (en son: v") + S.updTarget + L")";
        else durum = S.updMessage.empty() ? T(L"Hen\u00FCz kontrol edilmedi") : S.updMessage;
        info->lines.push_back(T(L"Durum:  ") + durum + (S.updLastCheck.empty() ? L"" : (T(L"     Son kontrol: ") + S.updLastCheck)));
        if (!S.updLogTail.empty()) {
            size_t a2 = 0;
            while (a2 < S.updLogTail.size()) {
                size_t b2 = S.updLogTail.find(L'\n', a2);
                if (b2 == std::wstring::npos) b2 = S.updLogTail.size();
                if (b2 > a2) info->lines.push_back(L"\u2022 " + S.updLogTail.substr(a2, b2 - a2));
                a2 = b2 + 1;
            }
        }
        info->actions.clear();
        if (Exists(S.p.updExe)) {
            info->actions.push_back({A_UPD_CHECK, T(L"\u015E\u0130MD\u0130 KONTROL ET")});
            if (S.updAvailable) info->actions.push_back({A_UPD_NOW, T(L"G\u00DCNCELLE (v") + S.updTarget + L")"});
            info->actions.push_back({A_UPD_ROLLBACK, T(L"\u00D6NCEK\u0130 S\u00DCR\u00DCME D\u00D6N")});
        } else {
            info->lines.push_back(T(L"KozmosUpdater.exe bulunamad\u0131 (kozmos klas\u00F6r\u00FC)."));
        }
        info->actions.push_back({A_OPEN_LOGS, T(L"LOG KLAS\u00D6R\u00DC")});
    }
}

// ------------------------------------------------------------------ mod yoneticisi (OYUN & MODLAR)
// .asi eklentileri ".asi" <-> ".asi.off" adlandirmasiyla acilip kapatilir (oyun kapaliyken).
// Kilitli: KozmosRpfMods (dublaj baglantisi), ViceHook (menu yukleyicisi), KozmosDubDemo (dublaj), KozmosCoop (CO-OP sekmesi).
static bool EndsWithI(const std::wstring& s, const wchar_t* e) {
    size_t k = wcslen(e);
    return s.size() >= k && _wcsicmp(s.c_str() + s.size() - k, e) == 0;
}
static UINT ReadModToggleIni(const std::wstring& base, const wchar_t* key, UINT defVal) {
    std::wstring ini = base + L"\\kozmos\\state\\mod-toggles.ini";
    return GetPrivateProfileIntW(L"Mods", key, defVal, ini.c_str());
}
static void WriteModToggleIni(const std::wstring& base, const wchar_t* key, bool on) {
    std::wstring stDir = base + L"\\kozmos\\state";
    kzs::MkDirsW(stDir);
    std::wstring ini = stDir + L"\\mod-toggles.ini";
    WritePrivateProfileStringW(L"Mods", key, on ? L"1" : L"0", ini.c_str());
}
static void ApplyDubSubState(const std::wstring& base, bool dubOn, bool subOn) {
    WriteModToggleIni(base, L"dublaj", dubOn);
    WriteModToggleIni(base, L"altyazi", subOn);
    std::wstring kozP = base + L"\\kozmos\\kozmos.ini";
    if (Exists(kozP)) {
        std::string k = ReadAll(kozP), origK = k;
        IniSet(k, "dublaj", dubOn ? "tr" : "off", "ses", false);
        IniSet(k, "altyazi", subOn ? "tr" : "off", "ses", false);
        if (k != origK) WriteAll(kozP, k);
    }
    std::wstring trIni = base + L"\\vodka\\tr_yama\\tr_yama.ini";
    if (Exists(trIni)) {
        std::string tr = ReadAll(trIni), origTr = tr;
        IniSet(tr, "enabled", subOn ? "1" : "0", "tr_yama", true);
        if (tr != origTr) WriteAll(trIni, tr);
    }
    std::wstring rpfOn = base + L"\\mods\\KozmosRpfMods.dll";
    std::wstring rpfOff = base + L"\\mods\\KozmosRpfMods.dll.off";
    if (Exists(rpfOff) && !Exists(rpfOn)) {
        MoveFileExW(rpfOff.c_str(), rpfOn.c_str(), MOVEFILE_REPLACE_EXISTING);
    }
}
static void ScanMods() {
    S.mods.clear();
    std::wstring md = S.p.base + L"\\mods";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((md + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    std::vector<ModItem> v;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        std::wstring f = fd.cFileName;
        ModItem m;
        m.file = f;
        if (EndsWithI(f, L".asi")) { m.on = true; m.ext = L".asi"; m.name = f.substr(0, f.size() - 4); }
        else if (EndsWithI(f, L".asi.off")) { m.on = false; m.ext = L".asi"; m.name = f.substr(0, f.size() - 8); }
        else if (EndsWithI(f, L".dll")) { m.on = true; m.ext = L".dll"; m.name = f.substr(0, f.size() - 4); }
        else if (EndsWithI(f, L".dll.off")) { m.on = false; m.ext = L".dll"; m.name = f.substr(0, f.size() - 8); }
        else continue;
        if (!_wcsicmp(m.name.c_str(), L"KozmosRpfMods")) { m.locked = true; m.note = T(L"dublaj"); }
        else if (!_wcsicmp(m.name.c_str(), L"ViceHook")) { m.locked = true; m.note = T(L"men\u00FC y\u00FCkleyici"); }
        else if (!_wcsicmp(m.name.c_str(), L"KozmosDubDemo")) { m.locked = true; m.note = T(L"dublaj"); }
        else if (!_wcsicmp(m.name.c_str(), L"KozmosCoop")) { m.locked = true; m.note = T(L"CO-OP sekmesi"); }
        if (!_wcsicmp(m.name.c_str(), L"Florinida FR")) {
            if (!m.on && !kzd::GameRunning()) {
                std::wstring onP = md + L"\\" + m.name + m.ext, offP = onP + L".off";
                if (Exists(offP) && !Exists(onP)) MoveFileExW(offP.c_str(), onP.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
            m.on = (ReadModToggleIni(S.p.base, L"police", 0) != 0);
        }
        bool dup = false;
        for (auto& x : v) if (!_wcsicmp(x.name.c_str(), m.name.c_str()) && !_wcsicmp(x.ext.c_str(), m.ext.c_str())) { dup = true; if (m.on) x = m; }
        if (!dup) v.push_back(m);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    {
        ModItem db;
        db.name = L"@TurkishDub";
        db.file = L"@TurkishDub";
        db.ext = L"";
        db.on = (ReadModToggleIni(S.p.base, L"dublaj", 1) != 0);
        db.locked = false;
        v.push_back(db);

        ModItem sb;
        sb.name = L"@TurkishSub";
        sb.file = L"@TurkishSub";
        sb.ext = L"";
        sb.on = (ReadModToggleIni(S.p.base, L"altyazi", 1) != 0);
        sb.locked = false;
        v.push_back(sb);

        ModItem vm;
        vm.name = L"@VehiclesMod";
        vm.file = L"@VehiclesMod";
        vm.ext = L"";
        vm.on = (ReadModToggleIni(S.p.base, L"vehicles", 0) == 1);
        vm.locked = false;
        v.push_back(vm);
    }
    auto rank = [](const ModItem& m) {
        if (!_wcsicmp(m.name.c_str(), L"@TurkishDub")) return -2;
        if (!_wcsicmp(m.name.c_str(), L"@TurkishSub")) return -1;
        if (!_wcsicmp(m.name.c_str(), L"KozmosMenu")) return 0;
        if (!_wcsicmp(m.name.c_str(), L"KozmosKeys")) return 1;
        if (!_wcsicmp(m.name.c_str(), L"KozmosSpotify")) return 2;
        if (!_wcsicmp(m.name.c_str(), L"Florinida FR")) return 3;
        if (!_wcsicmp(m.name.c_str(), L"@VehiclesMod")) return 4;
        if (!_wcsicmp(m.name.c_str(), L"homestead")) return 5;
        if (!_wcsicmp(m.name.c_str(), L"VIbrantFR")) return 5;
        return m.locked ? 7 : 6;
    };
    std::stable_sort(v.begin(), v.end(), [&](const ModItem& a, const ModItem& b) {
        int ra = rank(a), rb = rank(b);
        if (ra != rb) return ra < rb;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    S.mods.swap(v);
}
static std::wstring ModLabel(const ModItem& m) {
    std::wstring n = m.name;
    if (!_wcsicmp(n.c_str(), L"@TurkishDub")) n = T(L"T\u00FCrk\u00E7e Dublaj");
    else if (!_wcsicmp(n.c_str(), L"@TurkishSub")) n = T(L"T\u00FCrk\u00E7e Altyaz\u0131 & Metin");
    else if (!_wcsicmp(n.c_str(), L"KozmosMenu")) n = T(L"Kozmos Men\u00FC (F4 / F10)");
    else if (!_wcsicmp(n.c_str(), L"KozmosKeys")) n = T(L"Kozmos Tu\u015Flar (F3)");
    else if (!_wcsicmp(n.c_str(), L"KozmosSpotify")) n = L"Kozmos M\u00FC" L"zik (Home)";
    else if (!_wcsicmp(n.c_str(), L"Florinida FR")) n = T(L"Kozmos Polis Modu (T)");
    else if (!_wcsicmp(n.c_str(), L"@VehiclesMod")) {
        bool polOn = Exists(S.p.base + L"\\mods\\Florinida FR.dll") && (ReadModToggleIni(S.p.base, L"police", 0) != 0);
        n = (!m.on && polOn)
            ? T(L"Ara\u00E7 Modu (Sivil Ara\u00E7lar) [Polis/Taksi Aktif]")
            : T(L"Ara\u00E7 Modu (Sivil Ara\u00E7lar)");
    }
    else if (!_wcsicmp(n.c_str(), L"homestead")) n = T(L"Homestead \u2014 Ev & Mobilya (Resm\u00EE)");
    else if (!_wcsicmp(n.c_str(), L"VIbrantFR")) n = T(L"VIbrant FR \u2014 Polis \u00C7" L"akar I\u015F\u0131klar\u0131");
    return n;
}
static bool HomesteadInstalled() {
    if (S.p.base.empty()) return false;
    return Exists(S.p.base + L"\\mods\\homestead.dll") || Exists(S.p.base + L"\\mods\\homestead.dll.off");
}
static void RefreshHomestead() {
    Row* r = FindRow(R_HOMESTEAD);
    if (!r) return;
    r->lines.clear();
    r->actions.clear();
    bool inst = HomesteadInstalled();
    if (S.hsBusy) {
        r->lines.push_back(S.hsStatus.empty()
            ? T(L"Resm\u00EE Homestead indiriliyor ve kuruluyor... (~80 MB, l\u00FCtfen bekle)")
            : S.hsStatus);
        r->lines.push_back(T(L"Kaynak: git.gtahub.st/seven/homestead (resm\u00EE da\u011F\u0131t\u0131m)"));
    } else if (inst) {
        bool enabled = Exists(S.p.base + L"\\mods\\homestead.dll");
        r->lines.push_back(enabled
            ? T(L"Durum: Kurulu ve A\u00E7\u0131k  \u2022  Oyun i\u00E7i telefondan ev, garaj ve mobilya y\u00F6netilebilir.")
            : T(L"Durum: Kurulu ama Pasif  \u2022  Yukar\u0131" L"daki Eklentiler listesinden a\u00E7" L"abilirsin."));
        if (!S.hsStatus.empty()) r->lines.push_back(S.hsStatus);
        r->actions.push_back({A_HS_INSTALL, T(L"G\u00DCNCELLE")});
        r->actions.push_back({A_HS_ZIP, T(L"ZIP / EXE SE\u00C7")});
        r->actions.push_back({A_HS_REMOVE, T(L"KALDIR")});
    } else {
        r->lines.push_back(T(L"Durum: Kurulu de\u011Fil  \u2022  Ev sat\u0131n alma, 400+ mobilya, \u00E7" L"al\u0131\u015F" L"an garaj ve telefon uygulamas\u0131."));
        r->lines.push_back(T(L"Lisans gere\u011Fi paket i\u00E7inde gelmez; tek t\u0131kla resm\u00EE yap\u0131mc\u0131 sunucusundan kurulur."));
        if (!S.hsStatus.empty()) r->lines.push_back(S.hsStatus);
        r->actions.push_back({A_HS_INSTALL, T(L"HOMESTEAD KUR")});
        r->actions.push_back({A_HS_ZIP, T(L"ZIP / EXE SE\u00C7")});
        r->actions.push_back({A_HS_PAGE, T(L"RESM\u00CE SAYFA")});
    }
}
static void RefreshMods() {
    ScanMods();
    Row* r = FindRow(R_MODS);
    if (!r) return;
    r->lines.clear();
    r->actions.clear();
    std::wstring locked;
    int nT = 0;
    for (auto& m : S.mods) {
        if (m.locked) { locked += (locked.empty() ? L"" : L", ") + m.name + L" (" + m.note + L")"; continue; }
        nT++;
    }
    r->lines.push_back(nT ? T(L"Bir moda t\u0131kla: an\u0131nda a\u00E7\u0131l\u0131r / kapan\u0131r (oyun kapal\u0131yken; oyun i\u00E7inde canl\u0131 kontrol i\u00E7in F3).")
                          : T(L"A\u00E7\u0131l\u0131p kapat\u0131labilen eklenti yok."));
    {
        bool vehOn = (ReadModToggleIni(S.p.base, L"vehicles", 0) == 1);
        bool polOn = Exists(S.p.base + L"\\mods\\Florinida FR.dll") && (ReadModToggleIni(S.p.base, L"police", 0) != 0);
        if (vehOn) {
            r->lines.push_back(T(L"Ara\u00E7 Paketi: A\u00C7IK  \u2022  8 modlu ara\u00E7 aktif (Passat, Megane, BMW G20, Leon FR, Golf R, Civic EK9 + Ford Polis & Egea Taksi)."));
        } else if (polOn) {
            r->lines.push_back(T(L"Ara\u00E7 Paketi: Sivil Ara\u00E7lar KAPALI  \u2022  Sadece Ford Focus Polis ve Fiat Egea Taksi aktif; 6 sivil ara\u00E7 orijinal vanilya."));
        } else {
            r->lines.push_back(T(L"Ara\u00E7 Paketi: KAPALI  \u2022  8 arac\u0131n tamam\u0131 orijinal vanilya (T\u00FCrk\u00E7e dublaj korunur)."));
        }
    }
    if (!locked.empty()) r->lines.push_back(T(L"Kilitli:  ") + locked);
    r->actions.push_back({A_MOD_ADD, T(L"+ MOD EKLE")});
    r->actions.push_back({A_MOD_REFRESH, T(L"YEN\u0130LE")});
    r->actions.push_back({A_MODS_FOLDER, T(L"MODS KLAS\u00D6R\u00DC")});
    RefreshHomestead();
}
static void ReadLastPlayFps() {
    S.lastPlayFps = 0;
    std::wstring lp = S.p.base + L"\\logs\\play.log";
    HANDLE h = CreateFileW(lp.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0) { CloseHandle(h); return; }
    const LONGLONG tail = 24576;
    if (sz.QuadPart > tail) {
        LARGE_INTEGER pos{}; pos.QuadPart = sz.QuadPart - tail;
        SetFilePointerEx(h, pos, nullptr, FILE_BEGIN);
    }
    DWORD want = static_cast<DWORD>(std::min<LONGLONG>(sz.QuadPart, tail));
    std::string buf(want, '\0');
    DWORD got = 0;
    ReadFile(h, &buf[0], want, &got, nullptr);
    CloseHandle(h);
    buf.resize(got);
    double vals[8]{};
    int vCnt = 0, vIdx = 0;
    size_t p = 0;
    while ((p = buf.find("ms/frame", p)) != std::string::npos) {
        size_t ls = buf.rfind('\n', p);
        ls = (ls == std::string::npos) ? 0 : ls + 1;
        size_t fp = buf.find(" fps,", ls);
        if (fp != std::string::npos && fp < p) {
            size_t st = fp;
            while (st > ls && ((buf[st - 1] >= '0' && buf[st - 1] <= '9') || buf[st - 1] == '.')) --st;
            if (st < fp) {
                double v = atof(buf.substr(st, fp - st).c_str());
                if (v >= 5.0 && v <= 240.0) {
                    vals[vIdx] = v;
                    vIdx = (vIdx + 1) % 8;
                    if (vCnt < 8) ++vCnt;
                }
            }
        }
        p += 8;
    }
    if (vCnt > 0) {
        double sum = 0.0;
        for (int i = 0; i < vCnt; ++i) sum += vals[i];
        S.lastPlayFps = static_cast<int>(sum / vCnt + 0.5);
    }
}
static void ToggleMod(int slot) {
    int nT = 0;
    for (auto& m : S.mods) {
        if (m.locked) continue;
        if (nT++ != slot) continue;
        if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\u00E7\u0131kken eklenti de\u011Fi\u015Ftirilemez")); return; }
        if (!_wcsicmp(m.name.c_str(), L"@TurkishDub")) {
            bool next = !m.on;
            bool curSub = (ReadModToggleIni(S.p.base, L"altyazi", 1) != 0);
            ApplyDubSubState(S.p.base, next, curSub);
            ShowToast(next
                ? T(L"T\u00FCrk\u00E7e Dublaj: a\u00E7\u0131ld\u0131 (oyun a\u00E7\u0131l\u0131\u015F\u0131nda etkin)")
                : T(L"T\u00FCrk\u00E7e Dublaj: kapat\u0131ld\u0131 (orijinal seslendirme kullan\u0131lacak)"));
            RefreshMods();
            return;
        }
        if (!_wcsicmp(m.name.c_str(), L"@TurkishSub")) {
            bool next = !m.on;
            bool curDub = (ReadModToggleIni(S.p.base, L"dublaj", 1) != 0);
            ApplyDubSubState(S.p.base, curDub, next);
            ShowToast(next
                ? T(L"T\u00FCrk\u00E7e Altyaz\u0131 & Metin: a\u00E7\u0131ld\u0131 (oyun a\u00E7\u0131l\u0131\u015F\u0131nda etkin)")
                : T(L"T\u00FCrk\u00E7e Altyaz\u0131 & Metin: kapat\u0131ld\u0131 (orijinal oyun metinleri kullan\u0131lacak)"));
            RefreshMods();
            return;
        }
        if (!_wcsicmp(m.name.c_str(), L"@VehiclesMod")) {
            bool next = !m.on;
            WriteModToggleIni(S.p.base, L"vehicles", next);
            ShowToast(next
                ? T(L"Ara\u00E7 Modu (Sivil Ara\u00E7lar): a\u00E7\u0131ld\u0131 (8 modlu ara\u00E7 oyun a\u00E7\u0131l\u0131\u015F\u0131nda aktif)")
                : T(L"Ara\u00E7 Modu (Sivil Ara\u00E7lar): kapat\u0131ld\u0131 (Polis a\u00E7\u0131ksa Ford Polis & Egea Taksi korunur)"));
            RefreshMods();
            return;
        }
        if (!_wcsicmp(m.name.c_str(), L"Florinida FR")) {
            bool next = !m.on;
            std::wstring md = S.p.base + L"\\mods\\";
            std::wstring dllOn = md + L"Florinida FR.dll", dllOff = dllOn + L".off";
            if (!Exists(dllOn) && Exists(dllOff)) MoveFileExW(dllOff.c_str(), dllOn.c_str(), MOVEFILE_REPLACE_EXISTING);
            WriteModToggleIni(S.p.base, L"police", next);
            std::wstring vbOn = md + L"VIbrantFR.asi", vbOff = vbOn + L".off";
            if (next && Exists(vbOff) && !Exists(vbOn)) MoveFileExW(vbOff.c_str(), vbOn.c_str(), MOVEFILE_REPLACE_EXISTING);
            else if (!next && Exists(vbOn)) MoveFileExW(vbOn.c_str(), vbOff.c_str(), MOVEFILE_REPLACE_EXISTING);
            ShowToast(next
                ? T(L"Kozmos Polis Modu: a\u00E7\u0131ld\u0131 (Telsiz [T], MDT [Y], Taksi & Polis arac\u0131 aktif)")
                : T(L"Kozmos Polis Modu: kapat\u0131ld\u0131 (Taksi & Polis arac\u0131 da kapat\u0131ld\u0131)"));
            RefreshMods();
            return;
        }
        std::wstring md = S.p.base + L"\\mods\\";
        std::wstring on = md + m.name + m.ext, off = on + L".off";
        BOOL ok = m.on ? MoveFileExW(on.c_str(), off.c_str(), MOVEFILE_REPLACE_EXISTING) : MoveFileExW(off.c_str(), on.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (ok) ShowToast(ModLabel(m) + (m.on ? T(L": kapat\u0131ld\u0131") : T(L": a\u00E7\u0131ld\u0131")));
        else ShowToast(T(L"Eklenti de\u011Fi\u015Ftirilemedi"));
        RefreshMods();
        return;
    }
}
static void ToggleModByName(const wchar_t* name) {
    if (S.mods.empty()) RefreshMods();
    int nT = 0;
    for (const auto& m : S.mods) {
        if (m.locked) continue;
        if (!_wcsicmp(m.name.c_str(), name)) { ToggleMod(nT); return; }
        ++nT;
    }
}
static void AddModFile(HWND hwnd) {
    if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\u00E7\u0131kken eklenti de\u011Fi\u015Ftirilemez")); return; }
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    COMDLG_FILTERSPEC fs[2] = {{L"Oyun Modlari (*.asi;*.dll)", L"*.asi;*.dll"}, {L"Tum Dosyalar (*.*)", L"*.*"}};
    dlg->SetFileTypes(2, fs);
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT);
    dlg->SetTitle(T(L"Eklenti se\u00E7 (.asi / .dll)"));
    int added = 0;
    std::wstring lastAdded;
    if (SUCCEEDED(dlg->Show(hwnd))) {
        IShellItemArray* arr = nullptr;
        if (SUCCEEDED(dlg->GetResults(&arr))) {
            DWORD cnt = 0;
            arr->GetCount(&cnt);
            std::wstring md = S.p.base + L"\\mods\\";
            kzs::MkDirsW(md);
            for (DWORD i = 0; i < cnt; ++i) {
                IShellItem* it = nullptr;
                if (SUCCEEDED(arr->GetItemAt(i, &it))) {
                    PWSTR p = nullptr;
                    if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                        std::wstring src = p;
                        CoTaskMemFree(p);
                        size_t sl = src.find_last_of(L"\\/");
                        std::wstring fname = (sl == std::wstring::npos) ? src : src.substr(sl + 1);
                        if (!fname.empty()) {
                            std::wstring dst = md + fname;
                            DeleteFileW((dst + L".off").c_str());
                            if (CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
                                ++added;
                                lastAdded = fname;
                            }
                        }
                    }
                    it->Release();
                }
            }
            arr->Release();
        }
    }
    dlg->Release();
    if (added > 0) {
        RefreshMods();
        ShowToast(added == 1 ? (std::wstring(T(L"Mod eklendi: ")) + lastAdded) : (std::wstring(T(L"Mod eklendi: ")) + std::to_wstring(added)));
    }
}

// ------------------------------------------------------------------ kayit yedekleri (OYUN & MODLAR)
// Yedekler: data\7952987A\kozmos-backup\<profil>\<zaman> (profil degisince otomatik, en yeni 5).
// Geri yukleme mevcut kaydi silmez: onceki durum yeni bir profil olarak eklenir.
static std::wstring SavesBackupDir() { return g_backupRoot + L"\\" + kzs::SafeName(g_activeProfile.empty() ? std::wstring(L"Kozmos") : g_activeProfile); }
static std::vector<std::wstring> SaveBackups() {
    std::vector<std::wstring> v;
    for (auto& d : kzs::SubDirs(SavesBackupDir()))
        if (d.size() >= 15 && d[8] == L'-' && iswdigit(d[0])) v.push_back(d);
    std::sort(v.begin(), v.end(), [](const std::wstring& a, const std::wstring& b) { return a > b; });
    return v;
}
static std::wstring StampLabel(const std::wstring& d) {
    if (d.size() < 15) return d;
    return d.substr(6, 2) + L"." + d.substr(4, 2) + L"." + d.substr(0, 4) + L" " + d.substr(9, 2) + L":" + d.substr(11, 2);
}
static std::wstring RtLine(kzrt::Pkg p, const wchar_t* name, const wchar_t* size) {
    kzrt::Job& j = kzrt::g_jobs[p];
    std::wstring st;
    if (j.state == 1) {
        wchar_t b[96];
        uint64_t got = j.got, tot = j.total;
        if (j.phase == 1) st = T(L"do\u011Frulan\u0131yor...");
        else if (j.phase == 2) st = T(L"kuruluyor...");
        else if (tot) { swprintf(b, 96, L"%d%%  (%llu / %llu MB)", (int)(got * 100 / tot), got >> 20, tot >> 20); st = std::wstring(T(L"indiriliyor ")) + b; }
        else { swprintf(b, 96, L"%llu MB", got >> 20); st = std::wstring(T(L"indiriliyor ")) + b; }
    } else if (kzrt::Installed(p, S.p.base)) {
        st = T(L"\u2714 kurulu");
    } else if (j.state == 3) {
        std::lock_guard<std::mutex> lk(j.m);
        st = std::wstring(T(L"\u2716 kurulamad\u0131: ")) + j.err;
    } else {
        st = std::wstring(T(L"kurulu de\u011Fil")) + L" (" + size + L")";
    }
    return std::wstring(name) + L":  " + st;
}
static void RefreshRuntimes() {
    Row* r = FindRow(R_NVRT);
    if (!r) return;
    r->lines.clear();
    bool canMultiFg = (S.hw.vendor == 0x10DE && S.hw.rtxGen >= 20);
    if (canMultiFg) {
        r->lines.push_back(RtLine(kzrt::P_CORE_DLSS, T(L"DLSS + Streamline + Frame Warp"), L"~90 MB"));
        r->lines.push_back(RtLine(kzrt::P_CORE_AMD, T(L"FSR + XeSS (XeFG)"), L"~35 MB"));
        r->lines.push_back(RtLine(kzrt::P_NR, T(L"DLSS 5 modeli"), L"745 MB"));
        r->lines.push_back(RtLine(kzrt::P_RR, T(L"I\u015F\u0131n Yeniden Olu\u015Fturma"), L"~70 MB"));
    } else {
        r->lines.push_back(RtLine(kzrt::P_CORE_AMD, T(L"FSR + XeSS (XeFG)"), L"~35 MB"));
        r->lines.push_back(T(L"AMD / Intel önerisi: Ölçekleyici ve Kare Üretici için XeSS + XeFG (2X), FSR FG takılmalarını önler."));
    }
    r->lines.push_back(T(L"Resmi yay\u0131n adreslerinden indirilir ve SHA-256 ile do\u011Frulan\u0131r."));
    r->actions.clear();
    if (canMultiFg && !kzrt::Busy(kzrt::P_CORE_DLSS) && (!kzrt::Installed(kzrt::P_CORE_DLSS, S.p.base) || Exists(S.p.base + L"\\vodka\\dxgi.dll"))) {
        r->actions.push_back({A_RT_CORE, T(L"DLSS / STREAMLINE KUR")});
    }
    if (!kzrt::Busy(kzrt::P_CORE_AMD) && !kzrt::Installed(kzrt::P_CORE_AMD, S.p.base)) {
        r->actions.push_back({A_RT_AMD, T(L"FSR + XeSS KUR")});
    }
    if (canMultiFg && !kzrt::Busy(kzrt::P_NR) && !kzrt::Installed(kzrt::P_NR, S.p.base)) r->actions.push_back({A_RT_NR, T(L"DLSS 5 MODEL\u0130N\u0130 \u0130ND\u0130R")});
    if (canMultiFg && !kzrt::Busy(kzrt::P_RR) && !kzrt::Installed(kzrt::P_RR, S.p.base)) r->actions.push_back({A_RT_RR, T(L"I\u015EIN YEN\u0130" L"DEN OLU\u015ETURMA \u0130ND\u0130R")});
}
static void StartRuntime(kzrt::Pkg p) {
    if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\u00E7\u0131kken bile\u015F" L"en kurulamaz")); return; }
    kzrt::Start(p, S.p.base, g_mainHwnd, WM_KZ_RT);
    RefreshRuntimes();
}
static void RefreshSaves() {
    Row* r = FindRow(R_SAVES);
    if (!r) return;
    r->lines.clear();
    auto v = SaveBackups();
    std::wstring prof = g_activeProfile.empty() ? std::wstring(L"-") : g_activeProfile;
    wchar_t cnt[64];
    swprintf(cnt, 64, T(L"%d yedek"), (int)v.size());
    r->lines.push_back(T(L"Aktif profil:  ") + prof + L"   \u2022  " + cnt + (v.empty() ? std::wstring() : (T(L"   \u2022  Son: ") + StampLabel(v[0]))));
    r->lines.push_back(T(L"Geri y\u00FCkleme mevcut kayd\u0131 silmez: \u00F6nceki durum yeni bir profil olarak eklenir."));
    r->actions = {{A_SAVES_BACKUP, T(L"\u015E\u0130MD\u0130 YEDEKLE")}, {A_SAVES_RESTORE, T(L"\u00D6NCEK\u0130 DURUMU GER\u0130 Y\u00DCKLE")}, {A_SAVES_FOLDER, T(L"YEDEK KLAS\u00D6R\u00DC")}};
}
static void SavesBackupNow() {
    if (g_activeProfile.empty()) { ShowToast(T(L"Aktif profil yok")); return; }
    SyncLiveToProfile(g_activeProfile);
    std::wstring prof = g_kozSavesDir + L"\\" + g_activeProfile;
    std::wstring src = kzs::HasStory(prof) ? prof : g_savesLiveDir;
    auto before = SaveBackups();
    bool ok = kzs::Backup(src, g_backupRoot, g_activeProfile, 5);
    auto after = SaveBackups();
    if (!ok) ShowToast(T(L"Yedeklenecek hik\u00E2ye kayd\u0131 yok"));
    else if (!after.empty() && (before.empty() || after[0] != before[0])) ShowToast(T(L"Kay\u0131t yedeklendi \u2714"));
    else ShowToast(T(L"Yedek zaten g\u00FCncel \u2714"));
    RefreshSaves();
}
static void SavesRestorePrev() {
    if (g_activeProfile.empty()) { ShowToast(T(L"Aktif profil yok")); return; }
    SyncLiveToProfile(g_activeProfile);
    int s0; ULONGLONG t0; uint64_t cur = 0;
    std::wstring prof = g_kozSavesDir + L"\\" + g_activeProfile;
    kzs::StoryInfo(kzs::HasStory(prof) ? prof : g_savesLiveDir, s0, t0, cur);
    for (auto& d : SaveBackups()) {
        std::wstring bd = SavesBackupDir() + L"\\" + d;
        int s; ULONGLONG t; uint64_t fp;
        if (!kzs::StoryInfo(bd, s, t, fp) || fp == cur) continue;
        std::wstring name = kzs::UniqueName(g_kozSavesDir, g_activeProfile + L" (" + T(L"Yedek") + L" " + StampLabel(d).substr(0, 5) + L")");
        std::wstring dst = g_kozSavesDir + L"\\" + name;
        if (!kzs::CopyTree(bd, dst) || !kzs::HasStory(dst)) { kzs::DeleteTree(dst); ShowToast(T(L"Yedek geri y\u00FCklenemedi")); return; }
        LoadProfiles();
        ShowToast(T(L"\u00D6nceki durum yeni profil olarak eklendi: ") + name);
        return;
    }
    ShowToast(T(L"Geri y\u00FCklenecek farkl\u0131 bir yedek yok"));
}

static void RefreshGameInfo() {
    Row* g = FindRow(R_GAMEDIR);
    if (g) {
        std::wstring gd = ReadGameDir();
        bool ok = !gd.empty() && (Exists(gd + L"\\Foxhound.exe") || Exists(gd + L"\\game_scarlett_master.exe"));
        g->lines.clear();
        g->lines.push_back(T(L"Klas\u00F6r:  ") + (gd.empty() ? std::wstring(T(L"(se\u00E7ilmedi)")) : gd));
        g->lines.push_back(ok ? T(L"\u2714 Oyun bulundu") : T(L"\u2716 Bu klas\u00F6rde Foxhound.exe veya game_scarlett_master.exe yok!"));
        g->actions = {{A_PICK_GAMEDIR, T(L"KLAS\u00D6R SE\u00C7")}, {A_OPEN_FOLDER, T(L"KOZMOS KLAS\u00D6R\u00DC")}};
    }
    Row* r = FindRow(R_RPF);
    if (r) {
        std::string ini = ReadAll(S.p.rpfIni);
        std::wstring rpfDir = W(IniGet(ini, "rpf_dir"));
        bool dllOn = Exists(S.p.rpfDll), dllOff = Exists(S.p.rpfDllOff);
        r->lines.clear();
        r->lines.push_back(dllOn ? T(L"\u2714 KozmosRpfMods.dll etkin")
                                 : (dllOff ? T(L"\u2022 KozmosRpfMods.dll ge\u00E7ici devre d\u0131\u015F\u0131 (Orijinal ses)")
                                           : T(L"\u2716 KozmosRpfMods.dll yok")));
        if (rpfDir.empty()) r->lines.push_back(T(L"RPF mod klas\u00F6r\u00FC ayarlanmam\u0131\u015F (KozmosRpfMods.ini)"));
        else {
            bool d = IsDir(rpfDir);
            std::wstring packs;
            int np = 0;
            if (d) {
                // yalnizca klasor adlari okunur (salt okunur liste; paketlere ve ini'ye yazilmaz)
                WIN32_FIND_DATAW fd;
                HANDLE h = FindFirstFileW((rpfDir + L"\\pack\\*").c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == L'.') continue;
                        if (np < 4) packs += (np ? L", " : L"") + std::wstring(fd.cFileName);
                        np++;
                    } while (FindNextFileW(h, &fd));
                    FindClose(h);
                }
                if (np > 4) packs += L", +" + std::to_wstring(np - 4);
            }
            r->lines.push_back(T(L"RPF / Dublaj klas\u00F6r\u00FC:  ") + rpfDir + (d ? T(L"   \u2714 eri\u015Filebilir") : T(L"   \u2716 bulunamad\u0131")) +
                               (np ? T(L"   \u2022  Paketler: ") + packs : std::wstring()));
        }
        if (!HasFullDubArchive() && S.dubMod != "full") {
            r->lines.push_back(T(L"Prolog Demo aktif: A\u00E7\u0131l\u0131\u015F sahneleri T\u00FCrk\u00E7" L"e seslidir; tam s\u00FCr\u00FCm deste\u011Fi i\u00E7in Discord'a bekleriz."));
        } else {
            r->lines.push_back(T(L"Bu klas\u00F6re launcher hi\u00E7" L"bir \u015F" L"ey yazmaz; sadece durumunu g\u00F6sterir."));
        }
    }
    RefreshMods();
    RefreshSaves();
}

static void EnsureHw() {
    if (S.hwDone) return;
    kzsc::Detect(S.hw);
    S.sysMode = kzsc::DefaultFluidMode(S.hw);
    S.rec = kzsc::Recommend(S.hw, S.sysMode);
    S.hwDone = true;
}

static void Build() {
    EnsureHw();
    bool isAmd = (S.hw.vendor == 0x1002);
    bool isNvRtx = (S.hw.vendor == 0x10DE && S.hw.rtxGen >= 20);
    kzsf::Safe sf = kzsf::Profile(S.hw);
    S.rows.clear();

    S.rows.push_back(MkChoice(R_SIMPLE_MODE, T_GRAFIK, T(L"Profil Modu"),
        T(L"Ak\u0131c\u0131l\u0131k, Otomatik veya Kalite profili se\u00E7"),
        {{T(L"Ak\u0131c\u0131l\u0131k"), "akicilik"}, {T(L"Otomatik (Donan\u0131ma \u00D6zel)"), "otomatik"}, {T(L"Kalite"), "kalite"}}));
    S.rows.push_back(MkChoice(R_PRESET, T_GRAFIK, T(L"Kalite Paketi"), T(L"G\u00F6lge, \u0131\u015F\u0131k, yans\u0131ma, mesafe ayarlar\u0131n\u0131 toplu se\u00E7" L"er"),
        {{T(L"D\u00FC\u015F\u00FCk"), "dusuk"}, {T(L"Orta"), "orta"}, {T(L"Y\u00FCksek"), "yuksek"}, {L"Ultra", "ultra"}, {T(L"\u00D6zel"), "ozel"}}));
    S.rows.push_back(MkChoice(R_UPSCALER, T_GRAFIK, T(L"\u00D6l\u00E7" L"ekleyici"),
        isAmd ? T(L"AMD Radeon: XeSS (\u00F6nerilen) veya FSR") : T(L"NVIDIA: DLSS | AMD / Intel: XeSS veya FSR"),
        isAmd
            ? std::vector<Opt>{{L"XeSS", "xess"}, {L"FSR", "fsr"}, {T(L"Oyunun Kendi"), "default"}}
            : std::vector<Opt>{{L"DLSS", "dlss"}, {L"XeSS", "xess"}, {L"FSR", "fsr"}, {T(L"Oyunun Kendi"), "default"}}));
    S.rows.push_back(MkChoice(R_UPMODE, T_GRAFIK, isAmd ? T(L"XeSS / FSR Kalitesi") : T(L"DLSS / XeSS / FSR Kalitesi"),
        T(L"D\u00FC\u015F\u00FCk = daha fazla FPS"),
        {{T(L"Yerel (DLAA)"), "native"}, {T(L"Ultra Kalite"), "ultra quality"}, {T(L"Kalite"), "quality"}, {T(L"Dengeli"), "balanced"}, {T(L"Performans"), "performance"}, {L"Ultra Perf.", "ultra performance"}}));
    S.rows.push_back(MkChoice(R_SHARP, T_GRAFIK, T(L"Keskinle\u015Ftirme"),
        T(L"\u00D6l\u00E7ekleyici keskinli\u011Fi (Kapal\u0131 = daha az kar\u0131ncalanma)"),
        {{T(L"Kapal\u0131"), "off"}, {L"0.1", "0.1"}, {L"0.2", "0.2"}, {L"0.3", "0.3"}, {L"0.5", "0.5"}, {L"0.8", "0.8"}}));
    S.rows.push_back(MkChoice(R_TEXDETAIL, T_GRAFIK, T(L"Doku Detay\u0131"), T(L"VRAM dolarsa bir seviye d\u00FC\u015F\u00FCr"),
        {{T(L"Tam"), "full"}, {T(L"1 Seviye D\u00FC\u015F\u00FCk"), "1 level down"}, {T(L"2 Seviye D\u00FC\u015F\u00FCk"), "2 levels down"}}));
    S.rows.push_back(MkChoice(R_FPS, T_GRAFIK, T(L"Temel FPS S\u0131n\u0131r\u0131"), T(L"Temel kare h\u0131z\u0131 (30\u2013120 FPS \u2022 F10 ile canl\u0131 de\u011Fi\u015Fir)"),
        {{L"30", "30"}, {L"40", "40"}, {L"60", "60"}, {L"120", "120"}}));
    S.rows.push_back(MkChoice(R_FG, T_GRAFIK, T(L"Kare Olu\u015Fturma"),
        isAmd ? T(L"AMD'de ilk a\u00E7\u0131l\u0131\u015Ftan sonra 2X XeFG (MFG-Unlocker devre d\u0131\u015F\u0131)")
              : T(L"2X\u20134X: F10 + Launcher  \u2022  5X\u20136X: Yaln\u0131zca Launcher (MFG deneysel)"),
        isNvRtx
            ? std::vector<Opt>{{T(L"Kapal\u0131"), "off"}, {L"2X", "2x"}, {L"3X", "3x"}, {L"4X", "4x"}, {L"5X", "5x"}, {L"6X", "6x"}}
            : std::vector<Opt>{{T(L"Kapal\u0131"), "off"}, {L"2X", "2x"}}));
    S.rows.push_back(MkChoice(R_FGEN, T_GRAFIK, T(L"Kare \u00DCretici"),
        isAmd ? T(L"AMD i\u00E7in XeSS (XeFG) daha ak\u0131c\u0131 \u00E7al\u0131\u015F\u0131r")
              : T(L"Kare \u00FCretici motor (de\u011Fi\u015Ftirince yeniden ba\u015Flat)"),
        isNvRtx
            ? std::vector<Opt>{{T(L"Otomatik"), "default"}, {L"DLSS", "dlss"}, {L"XeSS (XeFG)", "xess"}, {L"FSR", "fsr"}}
            : std::vector<Opt>{{T(L"Otomatik"), "default"}, {L"XeSS (XeFG)", "xess"}, {L"FSR", "fsr"}}));
    if (isNvRtx) {
        S.rows.push_back(MkChoice(R_REFLEX, T_GRAFIK, L"NVIDIA Reflex",
            T(L"Giri\u015F gecikmesini azalt\u0131r (DLSS FG: Takviye)"),
            {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}, {T(L"Takviye"), "boost"}}));
    }
    S.rows.push_back(MkChoice(R_MBLUR, T_GRAFIK, T(L"Hareket Bulan\u0131kl\u0131\u011F\u0131"),
        T(L"H\u0131zl\u0131 s\u00FCr\u00FC\u015Fte kamera bulan\u0131kl\u0131\u011F\u0131 (Kapal\u0131 \u00F6nerilir)"),
        {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}}));
    S.rows.push_back(MkChoice(R_RAINFIX, T_GRAFIK, T(L"Ya\u011Fmur D\u00FCzeltmesi"),
        T(L"Ya\u011F\u0131\u015Fl\u0131 havada ya\u011Fmur \u00E7izgisi ve yans\u0131ma d\u00FCzeltmesi"),
        {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}}));
    S.rows.push_back(MkChoice(R_DOF, T_GRAFIK, T(L"Alan Derinli\u011Fi"), T(L"Bulan\u0131k arka plan efekti"), {{T(L"Kapal\u0131"), "0"}, {T(L"A\u00E7\u0131k"), "1"}}));
    S.rows.push_back(MkChoice(R_HEAT, T_GRAFIK, T(L"Is\u0131 Puslanmas\u0131"), T(L"S\u0131" L"cak hava dalgalanmas\u0131"), {{T(L"Kapal\u0131"), "0"}, {T(L"A\u00E7\u0131k"), "1"}}));
    S.rows.push_back(MkChoice(R_VIG, T_GRAFIK, T(L"Vinyet"), T(L"Ekran kenar\u0131 karartmas\u0131"), {{T(L"Kapal\u0131"), "0"}, {T(L"A\u00E7\u0131k"), "1"}}));
    S.rows.push_back(MkChoice(R_AIMVIG, T_GRAFIK, T(L"Ni\u015Fan & H\u0131z Vinyeti"),
        T(L"Ni\u015Fan al\u0131rken ve h\u0131zl\u0131 s\u00FCr\u00FC\u015Fte kenar karartmas\u0131"),
        {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}}));
    S.rows.push_back(MkChoice(R_DARKEDGE, T_GRAFIK, T(L"Koyu Ekran Kenarlar\u0131"),
        T(L"\u00DCst/alt/yan ekran kenar\u0131 karartma efekti"),
        {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}}));
    S.rows.push_back(MkChoice(R_FPFOV, T_GRAFIK, T(L"1. \u015Eah\u0131s G\u00F6r\u00FC\u015F A\u00E7\u0131s\u0131 (FOV)"),
        T(L"1. \u015Fah\u0131s yatay g\u00F6r\u00FC\u015F a\u00E7\u0131s\u0131 (70\u00B0\u2013120\u00B0)"),
        {{L"80\u00B0", "80"}, {L"90\u00B0", "90"}, {L"100\u00B0", "100"}, {L"110\u00B0", "110"}, {L"120\u00B0", "120"}}));
    if (isAmd) {
        S.rows.push_back(MkChoice(R_AMD_SAFE, T_GRAFIK, T(L"AMD G\u00FCvenli Ba\u015Flang\u0131\u00E7"),
            T(L"\u0130lk a\u00E7\u0131l\u0131\u015Fta FSR/FG korumal\u0131 ba\u015Flar (\u00E7\u00F6kme ve eksik dokuyu \u00F6nler)"),
            {{T(L"A\u00E7\u0131k (\u00D6nerilen)"), "1"}, {T(L"Kapal\u0131"), "0"}}));
        S.rows.push_back(MkChoice(R_AMD_GLASS, T_GRAFIK, T(L"AMD Cam Shader Korumas\u0131"),
            T(L"Ara\u00E7 cam\u0131 prepass s\u00FCr\u00FCc\u00FC kilitlenmelerini \u00F6nler (LARP_AMD_GLASS_PREPASS=0)"),
            {{T(L"Korumal\u0131 (\u00D6nerilen)"), "0"}, {T(L"Normal"), "1"}}));
        S.rows.push_back(MkChoice(R_AMD_ALIAS, T_GRAFIK, T(L"AMD Tiled Bellek Payla\u015F\u0131m\u0131"),
            T(L"Dar VRAM'li AMD kartlar i\u00E7in doku/buffer payla\u015F\u0131m\u0131 (LARP_ALIAS_SHARE=1)"),
            {{T(L"Otomatik"), "auto"}, {T(L"A\u00E7\u0131k"), "1"}, {T(L"Kapal\u0131"), "0"}}));
        S.rows.push_back(MkChoice(R_AMD_RDNA, T_GRAFIK, T(L"AMD RDNA S\u00FCr\u00FCc\u00FC D\u0131\u015Flamas\u0131"),
            T(L"RX 6000/7000/9000 s\u00FCr\u00FCc\u00FC tak\u0131lma bayraklar\u0131 (LARP_KILLS_GO_ON=rdna-exclusions)"),
            {{T(L"RDNA Korumas\u0131"), "rdna-exclusions"}, {T(L"Varsay\u0131lan"), "default"}}));
    }
    const std::vector<Opt> onOff = {{T(L"Kapal\u0131"), "off"}, {T(L"A\u00E7\u0131k"), "on"}};
    if (isNvRtx) {  // yalnizca NVIDIA RTX: AMD sistemlerde gizlenir ve yuklenmez
        S.rows.push_back(MkChoice(R_NR, T_GRAFIK, T(L"DLSS 5 N\u00F6ral G\u00F6r\u00FCnt\u00FC (deneysel)"),
            sf.allowNeural
                ? T(L"I\u015F\u0131k ve detay\u0131 geli\u015Fmi\u015F modelle iyile\u015Ftirir; DLSS \u00F6l\u00E7" L"ekleyici ve modeli gerekir")
                : T(L"<=16 GB RAM veya <=10 GB VRAM sistemlerde kapal\u0131 kalmas\u0131 \u00F6nerilir"),
            onOff));
        S.rows.push_back(MkChoice(R_NRSCALE, T_GRAFIK, T(L"DLSS 5 \u00C7\u00F6z\u00FCn\u00FCrl\u00FC\u011F\u00FC"),
            T(L"D\u00FC\u015F\u00FCk = daha az GPU y\u00FCk\u00FC; ekran \u00E7\u00F6z\u00FCn\u00FCrl\u00FC\u011F\u00FC de\u011Fi\u015Fmez"),
            {{L"%100", "100%"}, {L"%75", "75%"}, {L"%50", "50%"}, {L"%25", "25%"}}));
        S.rows.push_back(MkChoice(R_RR, T_GRAFIK, T(L"I\u015F\u0131n Yeniden Olu\u015Fturma"),
            T(L"DLSS ile yans\u0131ma ve g\u00F6lge g\u00FCr\u00FClt\u00FCs\u00FCn\u00FC temizler; bile\u015F" L"eni gerekir"), onOff));
        S.rows.push_back(MkChoice(R_FWARP, T_GRAFIK, T(L"Reflex 2 Frame Warp (deneysel)"),
            T(L"G\u00F6r\u00FCnt\u00FCy\u00FC ni\u015F" L"an\u0131na g\u00F6re kayd\u0131r\u0131r, gecikmeyi azalt\u0131r; FSR/XeSS kare olu\u015Fturma ile \u00E7" L"al\u0131\u015Fmaz"), onOff));
    }
    S.rows.push_back(MkChoice(R_HDR, T_GRAFIK, L"HDR10", T(L"Windows'ta HDR a\u00E7\u0131k olmal\u0131; de\u011Filse SDR'de kal\u0131r"), onOff));
    S.rows.push_back(MkInfo(R_NVRT, T_GRAFIK, T(L"Grafik Bile\u015Fenleri & Temizlik")));

    S.rows.push_back(MkChoice(R_RES, T_EKRAN, T(L"\u00C7\u00F6z\u00FCn\u00FCrl\u00FCk"), T(L"Bir sonraki a\u00E7\u0131l\u0131\u015Fta ge\u00E7" L"erli"),
        {{L"1280x720", "1280x720"}, {L"1920x1080", "1920x1080"}, {L"2560x1440", "2560x1440"}, {L"3440x1440", "3440x1440"}, {L"3840x2160", "3840x2160"}}));
    S.rows.push_back(MkChoice(R_DISPLAY, T_EKRAN, T(L"Ekran Modu"), T(L"\u00C7" L"er\u00E7" L"evesiz = tam ekran (Alt+Enter ile ge\u00E7i\u015F)"),
        {{T(L"\u00C7" L"er\u00E7" L"evesiz Tam Ekran"), "borderless"}, {T(L"Pencereli"), "windowed"}}));
    S.rows.push_back(MkChoice(R_CONSOLE, T_EKRAN, T(L"Konsol Profili"), T(L"Series S: daha hafif, d\u00FC\u015F\u00FCk VRAM i\u00E7in"),
        {{L"Series X", "series-x"}, {L"Series S", "series-s"}}));
    S.rows.push_back(MkChoice(R_STREAM, T_EKRAN, T(L"VRAM Ak\u0131\u015F B\u00FCt\u00E7" L"esi"), T(L"Kart\u0131n belle\u011Fi doluyorsa d\u00FC\u015F\u00FCr (MB)"),
        {{T(L"Varsay\u0131lan"), "default"}, {L"5000", "5000"}, {L"4000", "4000"}, {L"3000", "3000"}, {L"2000", "2000"}}));
    S.rows.push_back(MkChoice(R_INTRO, T_EKRAN, T(L"A\u00E7\u0131l\u0131\u015F Videosu"), T(L"GTA VI giri\u015F animasyonu"),
        {{T(L"G\u00F6ster"), "1"}, {T(L"Atla"), "0"}}));
    S.rows.push_back(MkChoice(R_ACCENT, T_EKRAN, T(L"Vurgu Rengi"),
        T(L"Ba\u015Flat\u0131c\u0131 ana buton ve se\u00E7im rengi (an\u0131nda de\u011Fi\u015Fir)"),
        {{T(L"Kozmos Turuncu"), "turuncu"}, {T(L"Vice Alt\u0131n"), "altin"}, {T(L"Polis Mavi"), "mavi"}, {T(L"Z\u00FCmr\u00FCt Ye\u015Fil"), "yesil"}}));

    Row keys = MkChoice(R_KEYS, T_KONTROL, T(L"Tu\u015F D\u00FCzeni"), T(L"De\u011Fi\u015Fim kaydedince uygulan\u0131r; oyun i\u00E7inde F10 ile de canl\u0131 d\u00FCzenlenebilir"),
        {{T(L"Kozmos \u00D6zel"), "kozmos-ozel"}, {T(L"GTA V Klasik"), "gta5-klasik"}, {T(L"Varsay\u0131lan (Stok)"), "vodka-stok"}});
    S.rows.push_back(keys);

    const std::vector<Opt> cOnOff = {{T(L"Kapal\u0131"), "0"}, {T(L"A\u00E7\u0131k"), "1"}};
    S.rows.push_back(MkChoice(R_C_ENABLED, T_KONTROL, T(L"Klavye ve Fare Kontrolleri"),
        T(L"bindings.ini ana anahtar\u0131 (bir sonraki a\u00E7\u0131l\u0131\u015Fta ge\u00E7erli)"), cOnOff));
    S.rows.push_back(MkChoice(R_C_NATIVEAIM, T_KONTROL, T(L"Do\u011Frudan Fare Ni\u015Fan\u0131 (1:1)"),
        T(L"Sa\u011F analog yerine do\u011Frudan PC fare ni\u015Fan\u0131 (sonraki a\u00E7\u0131l\u0131\u015Fta ge\u00E7erli)"), cOnOff));
    S.rows.push_back(MkChoice(R_C_MENUMOUSE, T_KONTROL, T(L"Men\u00FC ve Harita \u0130mleci"),
        T(L"Duraklatma men\u00FClerinde ve haritada fare imleci (sonraki a\u00E7\u0131l\u0131\u015Fta ge\u00E7erli)"), cOnOff));
    S.rows.push_back(MkChoice(R_C_NATIVEACT, T_KONTROL, T(L"Ekstra PC Tu\u015Flar\u0131"),
        T(L"Far, dal\u0131\u015F, h\u0131zl\u0131 bomba, omuz de\u011Fi\u015Ftirme ve ara\u00E7 ni\u015Fan\u0131 i\u00E7in ayr\u0131 tu\u015Flar"), cOnOff));
    S.rows.push_back(MkChoice(R_C_AUTOPAD, T_KONTROL, T(L"Oyun Kolu D\u00FCzenine Uydur"),
        T(L"Yaya tu\u015Flar\u0131n\u0131 oyundaki kontrolc\u00FC d\u00FCzeniyle e\u015Fle\u015Ftirir"), cOnOff));
    S.rows.push_back(MkChoice(R_C_PROMPTS, T_KONTROL, T(L"Tu\u015F Simgeleri"),
        T(L"Ekranda g\u00F6sterilen d\u00FC\u011Fme simgeleri (sonraki a\u00E7\u0131l\u0131\u015Fta ge\u00E7erli)"),
        {{T(L"Otomatik"), "auto"}, {T(L"Klavye"), "keys"}, {L"Xbox", "xbox"}, {L"PlayStation", "playstation"}}));

    S.rows.push_back(MkChoice(R_C_AIMSENS, T_KONTROL, T(L"Ni\u015Fan Hassasiyeti"),
        T(L"Oyun i\u00E7inde [ ve ] tu\u015Flar\u0131yla da canl\u0131 de\u011Fi\u015Fir"),
        {{L"0.0004", "0.0004"}, {L"0.0006", "0.0006"}, {L"0.0008", "0.0008"}, {L"0.0010", "0.0010"},
         {L"0.0012", "0.0012"}, {L"0.0015", "0.0015"}, {L"0.0018", "0.0018"}, {L"0.0020", "0.0020"},
         {L"0.0022", "0.0022"}, {L"0.0026", "0.0026"}, {L"0.0030", "0.0030"}, {L"0.0040", "0.0040"},
         {L"0.0050", "0.0050"}, {L"0.0060", "0.0060"}}));
    S.rows.push_back(MkChoice(R_C_STICKSENS, T_KONTROL, T(L"Silah \u00C7ark\u0131 / Sa\u011F \u00C7ubuk H\u0131z\u0131"),
        T(L"Silah \u00E7ark\u0131nda ve fare sa\u011F \u00E7ubuk modunda hassasiyet"),
        {{L"0.045", "0.045"}, {L"0.075", "0.075"}, {L"0.100", "0.100"}, {L"0.135", "0.135"},
         {L"0.175", "0.175"}, {L"0.220", "0.220"}, {L"0.280", "0.280"}, {L"0.350", "0.350"}}));
    S.rows.push_back(MkChoice(R_C_INVERTY, T_KONTROL, T(L"Y Eksenini Ters \u00C7evir"),
        T(L"Fareyi yukar\u0131 \u00E7evirmek a\u015Fa\u011F\u0131 bakmay\u0131 sa\u011Flar"), cOnOff));
    S.rows.push_back(MkChoice(R_C_WHEELWEP, T_KONTROL, T(L"Fare Tekeriyle Silah De\u011Fi\u015Ftir"),
        T(L"Silah \u00E7ark\u0131 i\u00E7inde de \u00E7al\u0131\u015F\u0131r (Ekstra PC tu\u015Flar\u0131 gerekir)"), cOnOff));
    S.rows.push_back(MkChoice(R_C_SPRINTMODE, T_KONTROL, T(L"Ko\u015Fma Giri\u015F Modu"),
        T(L"Opsiyonel otomatik ko\u015Fma tu\u015Funun \u00E7al\u0131\u015Fma bi\u00E7imi"),
        {{T(L"Dokun"), "tap"}, {T(L"A Bas\u0131l\u0131"), "holda"}, {T(L"T\u0131kla"), "click"}, {T(L"Bas\u0131l\u0131 Tut"), "hold"}}));
    S.rows.push_back(MkChoice(R_C_WALKSCALE, T_KONTROL, T(L"Yava\u015F Y\u00FCr\u00FCme H\u0131z\u0131"),
        T(L"Yaya iken Yava\u015F Y\u00FCr\u00FC tu\u015Funa bas\u0131l\u0131yken hareket h\u0131z\u0131"),
        {{L"%20", "0.20"}, {L"%30", "0.30"}, {L"%45", "0.45"}, {L"%60", "0.60"}, {L"%80", "0.80"}}));

    S.rows.push_back(MkChoice(R_C_KBDRIVE, T_KONTROL, T(L"Klavye Ara\u00E7 Kontrolleri"),
        T(L"S\u00FCr\u00FC\u015F ve u\u00E7u\u015F i\u00E7in PC tarz\u0131 ara\u00E7 kontrolleri"), cOnOff));
    S.rows.push_back(MkChoice(R_C_AUTOCENTER, T_KONTROL, T(L"Ara\u00E7 Kamera Ortalama"),
        T(L"Ara\u00E7 kameras\u0131n\u0131n arkaya otomatik d\u00F6nme davran\u0131\u015F\u0131"),
        {{T(L"Kapal\u0131"), "off"}, {T(L"Otomatik"), "auto"}, {T(L"Orijinal"), "on"}}));
    S.rows.push_back(MkChoice(R_C_GASRAMP, T_KONTROL, T(L"Klavye Gaz Rampas\u0131"),
        T(L"W tu\u015Funun tam gaza ula\u015Fma s\u00FCresi (analog tetik gibi)"),
        {{T(L"Kapal\u0131"), "0"}, {L"300 ms", "300"}, {L"500 ms", "500"}, {L"700 ms", "700"}, {L"1000 ms", "1000"}, {L"1500 ms", "1500"}}));
    S.rows.push_back(MkChoice(R_C_GASFALL, T_KONTROL, T(L"Gaz B\u0131rakma Yumu\u015Fatma"),
        T(L"W tu\u015Funu b\u0131rakt\u0131ktan sonra gaz\u0131n yumu\u015Fak d\u00FC\u015Fme s\u00FCresi"),
        {{T(L"Kapal\u0131"), "0"}, {L"100 ms", "100"}, {L"250 ms", "250"}, {L"400 ms", "400"}, {L"600 ms", "600"}}));
    S.rows.push_back(MkChoice(R_C_AIRBUMPER, T_KONTROL, T(L"U\u00E7ak Omuz Sapma (LB/RB)"),
        T(L"Klasik PC u\u00E7u\u015F d\u00FCzeni: L1/R1 sapma, Kare silah \u00E7ark\u0131, Cross ate\u015F"), cOnOff));
    S.rows.push_back(MkChoice(R_C_AIRTKL, T_KONTROL, T(L"Say\u0131sal Tu\u015Fsuz U\u00E7u\u015F"),
        T(L"Omuz sapma a\u00E7\u0131kken I/K ve J/L ile yunuslama ve yat\u0131\u015F"), cOnOff));

    S.rows.push_back(MkChoice(R_COOP, T_COOP, L"Co-op (KozmosCoop)", T(L"Kapal\u0131yken eklenti hi\u00E7 y\u00FCklenmez"), {{T(L"A\u00E7\u0131k"), "1"}, {T(L"Kapal\u0131"), "0"}}));
    S.rows.push_back(MkText(R_NICK, T_COOP, T(L"Oyuncu Ad\u0131"), T(L"Di\u011F" L"er oyuncular\u0131n g\u00F6rece\u011Fi isim"), 31, 0));
    S.rows.push_back(MkText(R_HOST, T_COOP, L"Host IP", T(L"Radmin VPN IP'si (\u00F6rn. 26.0.0.1)"), 63, 2));
    S.rows.push_back(MkText(R_PORT, T_COOP, L"Port", T(L"Varsay\u0131lan 7777 (UDP)"), 5, 1));
    S.rows.push_back(MkChoice(R_PVP, T_COOP, T(L"PvP Hasar\u0131"), T(L"Oyuncular birbirine hasar verebilir"), {{T(L"A\u00E7\u0131k"), "1"}, {T(L"Kapal\u0131"), "0"}}));
    S.rows.push_back(MkChoice(R_TRAFFIC, T_COOP, T(L"Ortak Trafik Modu"), T(L"Trafik senkronizasyon modu"), {{T(L"Kapal\u0131"), "0"}, {T(L"A\u00E7\u0131k"), "1"}}));

    S.rows.push_back(MkChoice(R_UI_SFX, T_OYUN, T(L"Aray\u00FCz Sesleri"), T(L"Hafif PS5 tarz\u0131 aray\u00FCz sesleri"),
        {{T(L"A\u00E7\u0131k"), "1"}, {T(L"Kapal\u0131"), "0"}}));
    S.rows.push_back(MkInfo(R_GAMEDIR, T_OYUN, T(L"Oyun Klas\u00F6r\u00FC")));
    S.rows.push_back(MkInfo(R_RPF, T_OYUN, T(L"T\u00FCrk\u00E7" L"e Dublaj / RPF Modlar\u0131")));
    S.rows.push_back(MkInfo(R_MODS, T_OYUN, T(L"Eklentiler (Mod Y\u00F6neticisi)")));
    S.rows.push_back(MkInfo(R_HOMESTEAD, T_OYUN, T(L"Homestead \u2014 Ev & Mobilya (Resm\u00EE)")));
    S.rows.push_back(MkInfo(R_SAVES, T_OYUN, T(L"Kay\u0131t Yedekleri")));

    S.rows.push_back(MkInfo(R_UPD_DISCORD, T_GUNCEL, T(L"Discord & G\u00FCncel Launcher")));
    S.rows.push_back(MkInfo(R_UPD_PKG, T_GUNCEL, T(L"Kozmos G\u00FCncelleme Paketi")));
    S.rows.push_back(MkInfo(R_UPD_INFO, T_GUNCEL, T(L"Kozmos \u00C7" L"ekirdek G\u00FCncelleme")));
    S.rows.push_back(MkChoice(R_UPD_AUTO, T_GUNCEL, T(L"Otomatik G\u00FCncelleme"), T(L"A\u00E7\u0131k: yeni s\u00FCr\u00FCm varsa DEVAM ET'e bas\u0131nca \u00F6nce kurulur"),
        {{T(L"A\u00E7\u0131k"), "1"}, {T(L"Kapal\u0131"), "0"}}));
    S.rows.push_back(MkChoice(R_UPD_CHANNEL, T_GUNCEL, T(L"G\u00FCncelleme Kanal\u0131"), T(L"Onayl\u0131: Kozmos ekibinin test edip onaylad\u0131\u011F\u0131 s\u00FCr\u00FCm"),
        {{T(L"En Yeni"), "latest"}, {T(L"Onayl\u0131"), "stable"}}));
}

// ------------------------------------------------------------------ load / save
static int DetectTier(const std::string& vs) {
    for (int t = 0; t < 4; ++t) {
        bool all = true;
        for (auto& kv : kTier) if (Lower(IniGet(vs, kv.k)) != kv.v[t]) { all = false; break; }
        if (all) return t;
    }
    return 4;
}

static std::string UserPs1Env(const std::string& ps1, const std::string& name) {
    // $env:NAME = 'value'
    std::string needle = "$env:" + name;
    size_t p = ps1.find(needle);
    if (p == std::string::npos) return "";
    size_t q1 = ps1.find('\'', p), eol = ps1.find('\n', p);
    if (q1 == std::string::npos || (eol != std::string::npos && q1 > eol)) return "";
    size_t q2 = ps1.find('\'', q1 + 1);
    if (q2 == std::string::npos) return "";
    return ps1.substr(q1 + 1, q2 - q1 - 1);
}

static void SetLoaded(RowId id, int sel) {
    Row* r = FindRow(id);
    if (r) { r->sel = sel; r->loadedSel = sel; }
}
static void SetLoadedVal(RowId id, const std::string& v) {
    Row* r = FindRow(id);
    if (r) { r->sel = OptIndex(*r, v); r->loadedSel = r->sel; }
}
static void SetLoadedText(RowId id, const std::wstring& t) {
    Row* r = FindRow(id);
    if (r) { r->text = t; r->loadedText = t; }
}

static void EnsureBindingProfiles() {
    std::wstring ozel = S.p.bindDir + L"\\kozmos-ozel.ini";
    std::wstring gta5 = S.p.bindDir + L"\\gta5-klasik.ini";
    std::wstring stok = S.p.bindDir + L"\\vodka-stok.ini";
    EnsureDirTree(S.p.bindDir);
    if (!Exists(ozel) && Exists(S.p.bindLive)) CopyFileW(S.p.bindLive.c_str(), ozel.c_str(), TRUE);
    if (!Exists(ozel)) WriteAll(ozel, kKozmosDefaultBindings);
    if (!Exists(gta5)) WriteAll(gta5, kGta5Bindings);
    if (!Exists(stok)) WriteAll(stok, kVodkaStockBindings);
}

static const char* PresetDefaultData(const std::string& profile) {
    if (profile == "gta5-klasik") return kGta5Bindings;
    if (profile == "vodka-stok") return kVodkaStockBindings;
    return kKozmosDefaultBindings;
}

static void InitBindRows() {
    static const wchar_t* cMove   = L"HAREKET & Y\u00DCR\u00DCY\u00DC\u015E";
    static const wchar_t* cCombat = L"\u00C7ATI\u015EMA & S\u0130LAHLAR";
    static const wchar_t* cVeh    = L"ARA\u00C7 S\u00DCR\u00DC\u015E\u00DC & \u00C7ALMA";
    static const wchar_t* cAir    = L"HAVA ARA\u00C7LARI (U\u00C7AK / HEL\u0130KOPTER)";
    static const wchar_t* cInter  = L"ETK\u0130LE\u015E\u0130M, RADYO & D-PAD";
    static const wchar_t* cCam    = L"KAMERA, MEN\u00DC & BAKI\u015E";
    static const wchar_t* cKozmos = L"KOZMOS & S\u0130STEM KISAYOLLARI";
    S.binds = {
        {"MoveUp",               cMove,   L"\u0130leri / Gaz", "", "", true, false, 0},
        {"MoveDown",             cMove,   L"Geri / Fren", "", "", true, false, 0},
        {"MoveLeft",             cMove,   L"Sola Git / Direksiyon", "", "", true, false, 0},
        {"MoveRight",            cMove,   L"Sa\u011Fa Git / Direksiyon", "", "", true, false, 0},
        {"A",                    cMove,   L"Ko\u015F / Z\u0131pla / Onayla (A)", "", "", true, false, 0},
        {"Sprint",               cMove,   L"Otomatik Ko\u015Fma (Sprint)", "", "", true, false, 0},
        {"Walk",                 cMove,   L"Yava\u015F Y\u00FCr\u00FC (Walk)", "", "", false, false, 0},
        {"B",                    cMove,   L"B\u0131rak / Geri Koy / \u0130ptal (B)", "", "", true, false, 0},
        {"LS",                   cMove,   L"Gizlilik / Korna (LS)", "", "", true, false, 0},
        {"Dive",                 cMove,   L"Su Alt\u0131 Dal\u0131\u015F", "", "", false, false, 0},

        {"RT",                   cCombat, L"Ate\u015F Et / Gaz (RT)", "", "", true, false, 0},
        {"LT",                   cCombat, L"Ni\u015Fan Al / Fren (LT)", "", "", true, false, 0},
        {"X",                    cCombat, L"Z\u0131pla / T\u0131rman / \u015Earj\u00F6r (X)", "", "", true, false, 0},
        {"LB",                   cCombat, L"Silah \u00C7ark\u0131 (LB)", "", "", true, false, 0},
        {"RB",                   cCombat, L"Siper Al / El Freni (RB)", "", "", true, false, 0},
        {"QuickThrow",           cCombat, L"H\u0131zl\u0131 Bomba / Patlat", "", "", false, false, 0},
        {"SwitchShoulder",       cCombat, L"Omuz Kameras\u0131 De\u011Fi\u015Ftir", "", "", false, false, 0},
        {"Focus",                cCombat, L"Odak / \u00D6zel Yetenek", "", "", true, false, 0},

        {"Y",                    cVeh,    L"Araca Bin / \u0130n / \u00C7al (Y)", "", "", true, false, 0},
        {"Handbrake",            cVeh,    L"El Freni", "", "", false, false, 0},
        {"VehicleAim",           cVeh,    L"Ara\u00E7 \u0130\u00E7i Ni\u015Fan", "", "", false, false, 0},
        {"Headlights",           cVeh,    L"Farlar", "", "", false, false, 0},
        {"Horn",                 cVeh,    L"Korna", "", "", false, false, 0},
        {"RightStickMouse",      cVeh,    L"Sa\u011F Analog Fare (Ara\u00E7 \u00C7alma)", "", "", false, false, 0},

        {"AircraftYawLeft",      cAir,    L"U\u00E7ak Sola Sapma (Yaw)", "", "", false, false, 0},
        {"AircraftYawRight",     cAir,    L"U\u00E7ak Sa\u011Fa Sapma (Yaw)", "", "", false, false, 0},
        {"AircraftPitchForward", cAir,    L"U\u00E7ak Burun A\u015Fa\u011F\u0131 (Pitch)", "", "", true, false, 0},
        {"AircraftPitchBack",    cAir,    L"U\u00E7ak Burun Yukar\u0131 (Pitch)", "", "", true, false, 0},
        {"AircraftRollLeft",     cAir,    L"U\u00E7ak Sola Yat\u0131\u015F (Roll)", "", "", true, false, 0},
        {"AircraftRollRight",    cAir,    L"U\u00E7ak Sa\u011Fa Yat\u0131\u015F (Roll)", "", "", true, false, 0},
        {"AircraftGear",         cAir,    L"\u0130ni\u015F Tak\u0131m\u0131 A\u00E7 / Kapat", "", "", false, false, 0},
        {"AircraftFire",         cAir,    L"U\u00E7ak Ayr\u0131 Ate\u015F Tu\u015Fu", "", "", false, false, 0},

        {"DpadLeft",             cInter,  L"Radyo / Ara\u00E7 Men\u00FCs\u00FC (Sol)", "", "", true, false, 0},
        {"DpadRight",            cInter,  L"Bagaj / Kap\u0131 / Etkile\u015Fim (Sa\u011F)", "", "", true, false, 0},
        {"DpadUp",               cInter,  L"Telefon / Yukar\u0131 (\u00DCst)", "", "", true, false, 0},
        {"DpadDown",             cInter,  L"Karakter / Harita (Alt)", "", "", true, false, 0},

        {"RS",                   cCam,    L"Arkaya Bak / Yak\u0131nla\u015Ft\u0131r (RS)", "", "", true, false, 0},
        {"View",                 cCam,    L"Kamera A\u00E7\u0131s\u0131 / Harita (View)", "", "", true, false, 0},
        {"Menu",                 cCam,    L"Duraklatma Men\u00FCs\u00FC (Menu)", "", "", true, false, 0},
        {"LookUp",               cCam,    L"Kameray\u0131 Yukar\u0131 \u00C7evir", "", "", true, false, 0},
        {"LookDown",             cCam,    L"Kameray\u0131 A\u015Fa\u011F\u0131 \u00C7evir", "", "", true, false, 0},
        {"LookLeft",             cCam,    L"Kameray\u0131 Sola \u00C7evir", "", "", true, false, 0},
        {"LookRight",            cCam,    L"Kameray\u0131 Sa\u011Fa \u00C7evir", "", "", true, false, 0},

        {"menu_key",             cKozmos, L"Ayarlar Men\u00FCs\u00FC (F10)", "F10", "F10", false, false, 1},
        {"panel_key",            cKozmos, L"Performans G\u00F6stergesi (F9)", "F9", "F9", false, false, 2},
        {"",                     cKozmos, L"1. \u015Eah\u0131s Kamera (Yaya & Ara\u00E7)", "V", "V", false, true, 3},
        {"",                     cKozmos, L"Sol / Sa\u011F Sinyal & D\u00F6rtl\u00FC", "1 / 2 / 3", "1 / 2 / 3", false, true, 3},
        {"",                     cKozmos, L"HUD Gizle / G\u00F6ster", "4", "4", false, true, 3},
        {"",                     cKozmos, L"Kozmos Mod Y\u00F6neticisi (Canl\u0131)", "F3", "F3", false, true, 3},
        {"",                     cKozmos, L"Kozmos Mod Men\u00FCs\u00FC", "F4", "F4", false, true, 3},
        {"",                     cKozmos, L"Kozmos M\u00FCzik (Spotify)", "Home", "Home", false, true, 3},
        {"",                     cKozmos, L"Kozmos Co-op Paneli", "F2", "F2", false, true, 3},
        {"",                     cKozmos, L"Polis Modu (Telsiz / MDT / Radar)", "T / Y / 9", "T / Y / 9", false, true, 3},
        {"",                     cKozmos, L"Canl\u0131 Ni\u015Fan Hassasiyeti", "[ / ]", "[ / ]", false, true, 3},
    };
}

static void LoadControlSettingsFromData(const std::string& iniData, bool resetLoaded) {
    auto flagStr = [&](const char* k, const char* def) {
        std::string v = Lower(Trim(IniGet(iniData, k, def)));
        return (v == "0" || v == "off" || v == "false" || v == "no") ? std::string("0") : std::string("1");
    };
    auto setRowStr = [&](RowId id, const std::string& val) {
        Row* r = FindRow(id);
        if (!r) return;
        int idx = OptIndex(*r, val);
        if (idx >= 0) { r->sel = idx; if (resetLoaded) r->loadedSel = idx; }
    };
    auto setRowNum = [&](RowId id, double val) {
        Row* r = FindRow(id);
        if (!r || r->opts.empty()) return;
        int best = 0; double bestD = 1e18;
        for (size_t i = 0; i < r->opts.size(); ++i) {
            double d = fabs(atof(r->opts[i].value.c_str()) - val);
            if (d < bestD) { bestD = d; best = static_cast<int>(i); }
        }
        r->sel = best;
        if (resetLoaded) r->loadedSel = best;
    };

    setRowStr(R_C_ENABLED, flagStr("Enabled", "1"));
    setRowStr(R_C_NATIVEAIM, flagStr("NativeAim", "1"));
    setRowStr(R_C_MENUMOUSE, flagStr("MenuMouse", "1"));
    setRowStr(R_C_NATIVEACT, flagStr("NativeActions", "1"));
    setRowStr(R_C_AUTOPAD, flagStr("AutoPadLayout", "1"));
    {
        std::string pr = Lower(Trim(IniGet(iniData, "Prompts", "keys")));
        if (pr == "ps" || pr == "dualsense") pr = "playstation";
        else if (pr == "keycaps" || pr == "keyboard" || pr == "kb") pr = "keys";
        else if (pr != "auto" && pr != "keys" && pr != "xbox" && pr != "playstation") pr = "auto";
        setRowStr(R_C_PROMPTS, pr);
    }
    setRowNum(R_C_AIMSENS, atof(IniGet(iniData, "AimSensitivity", "0.0015").c_str()));
    setRowNum(R_C_STICKSENS, atof(IniGet(iniData, "Sensitivity", "0.135").c_str()));
    setRowStr(R_C_INVERTY, flagStr("InvertY", "0"));
    setRowStr(R_C_WHEELWEP, flagStr("WheelWeaponSwitch", "1"));
    {
        std::string sm = Lower(Trim(IniGet(iniData, "SprintMode", "tap")));
        if (sm == "hold_a" || sm == "hold-a") sm = "holda";
        if (sm != "tap" && sm != "holda" && sm != "click" && sm != "hold") sm = "tap";
        setRowStr(R_C_SPRINTMODE, sm);
    }
    {
        std::string ws = Trim(IniGet(iniData, "WalkScale", "0.30"));
        double wv = atof(ws.c_str());
        if (!ws.empty() && ws.back() == '%') wv /= 100.0;
        if (wv <= 0.05) wv = 0.30;
        setRowNum(R_C_WALKSCALE, wv);
    }
    setRowStr(R_C_KBDRIVE, flagStr("KeyboardDriving", "1"));
    {
        std::string ac = Lower(Trim(IniGet(iniData, "VehicleAutoCenter", "off")));
        if (ac == "1" || ac == "original" || ac == "true") ac = "on";
        else if (ac == "0" || ac == "false") ac = "off";
        else if (ac != "on" && ac != "off" && ac != "auto") ac = "auto";
        setRowStr(R_C_AUTOCENTER, ac);
    }
    setRowNum(R_C_GASRAMP, atof(IniGet(iniData, "GasRiseMs", "0").c_str()));
    setRowNum(R_C_GASFALL, atof(IniGet(iniData, "GasFallMs", "250").c_str()));
    setRowStr(R_C_AIRBUMPER, flagStr("AircraftBumperYaw", "0"));
    setRowStr(R_C_AIRTKL, flagStr("AircraftTenkeyless", "0"));
}

static void LoadBindsFromData(const std::string& iniData, bool resetLoaded, const char* fallbackIni = nullptr) {
    if (S.binds.empty()) InitBindRows();
    const std::string fb = fallbackIni ? fallbackIni : kGta5Bindings;
    for (auto& b : S.binds) {
        if (b.specialKind == 0) {
            std::string v = IniGet(iniData, b.iniKey, "");
            if (v.empty()) v = IniGet(fb, b.iniKey, "none");
            b.cur = v.empty() ? "none" : v;
            if (resetLoaded) b.loaded = b.cur;
        }
    }
    LoadControlSettingsFromData(iniData, resetLoaded);
}

static void LoadSpecialBindsFromFiles() {
    std::string vs = ReadAll(S.p.vodkaSettings);
    std::string koz = ReadAll(S.p.kozIni);
    for (auto& b : S.binds) {
        if (b.specialKind == 1) {
            std::string mk = IniGet(vs, "menu_key", "");
            if (mk.empty() || Lower(mk) == "default") mk = IniGet(koz, "ayar_tusu", "F10");
            if (mk.empty()) mk = "F10";
            if (mk[0] >= 'a' && mk[0] <= 'z') mk[0] = (char)(mk[0] - 32);
            b.cur = b.loaded = mk;
        } else if (b.specialKind == 2) {
            std::string pk = IniGet(vs, "panel_key", "");
            if (pk.empty() || Lower(pk) == "default") pk = "F9";
            if (pk[0] >= 'a' && pk[0] <= 'z') pk[0] = (char)(pk[0] - 32);
            b.cur = b.loaded = pk;
        }
    }
}

static void LoadBindsFromProfile(const std::string& profile, bool resetLoaded) {
    EnsureBindingProfiles();
    std::string data;
    if (resetLoaded && Exists(S.p.bindLive)) data = ReadAll(S.p.bindLive);
    if (data.empty()) data = ReadAll(S.p.bindDir + L"\\" + W(profile) + L".ini");
    const char* defIni = PresetDefaultData(profile);
    if (data.empty()) data = defIni;
    LoadBindsFromData(data, resetLoaded, defIni);
    if (resetLoaded) LoadSpecialBindsFromFiles();
}

static void ResetBindsToDefault(const std::string& profile) {
    const char* defData = PresetDefaultData(profile);
    LoadBindsFromData(defData, false, defData);
    for (auto& b : S.binds) {
        if (b.specialKind == 1) b.cur = "F10";
        else if (b.specialKind == 2) b.cur = "F9";
    }
    S.bindCapture = -1;
}

static void ResetSingleBind(int bi) {
    if (bi < 0 || bi >= static_cast<int>(S.binds.size())) return;
    auto& b = S.binds[bi];
    if (b.readOnly) return;
    if (b.specialKind == 1) { b.cur = "F10"; return; }
    if (b.specialKind == 2) { b.cur = "F9"; return; }
    std::string curProf = SelVal(R_KEYS);
    if (curProf.empty()) curProf = "kozmos-ozel";
    std::string def = IniGet(PresetDefaultData(curProf), b.iniKey, "none");
    b.cur = def.empty() ? "none" : def;
}

static void RepairBindsInLauncher() {
    std::string curProf = SelVal(R_KEYS);
    if (curProf.empty()) curProf = "kozmos-ozel";
    const std::string refIni = PresetDefaultData(curProf);
    static const char* kEssential[] = {
        "MoveUp", "MoveDown", "MoveLeft", "MoveRight", "RT", "LT", "A", "B", "X", "Y",
        "LB", "RB", "LS", "RS", "Menu", "View", "DpadUp", "DpadDown", "DpadLeft",
        "DpadRight", "Handbrake", "Horn"
    };
    for (auto& b : S.binds) {
        if (b.specialKind != 0) continue;
        bool ess = false;
        for (const char* k : kEssential) if (!strcmp(b.iniKey, k)) { ess = true; break; }
        if (ess && (b.cur.empty() || Lower(Trim(b.cur)) == "none")) {
            std::string fb = IniGet(refIni, b.iniKey, "none");
            if (!fb.empty() && Lower(fb) != "none") b.cur = fb;
        }
        if (!strcmp(b.iniKey, "Menu")) {
            std::string low = Lower(b.cur);
            if (low.find("esc") == std::string::npos) {
                b.cur = (b.cur.empty() || low == "none") ? "Esc" : ("Esc, " + b.cur);
            }
        }
    }
    if (Row* r = FindRow(R_C_ENABLED)) r->sel = OptIndex(*r, "1");
    if (Row* r = FindRow(R_C_NATIVEACT)) r->sel = OptIndex(*r, "1");
    if (Row* r = FindRow(R_C_KBDRIVE)) r->sel = OptIndex(*r, "1");
    S.bindCapture = -1;
}

static void AssignCapturedKey(int bi, const std::string& key) {
    if (bi < 0 || bi >= static_cast<int>(S.binds.size())) return;
    auto& kb = S.binds[bi];
    if (kb.readOnly) { S.bindCapture = -1; return; }
    if (key == "CLEAR") {
        if (kb.specialKind == 0) kb.cur = "none";
        else if (kb.specialKind == 2) kb.cur = "off";
        S.bindCapture = -1;
        return;
    }
    bool wantAppend = (S.bindAppendMode || ((GetKeyState(VK_SHIFT) & 0x8000) != 0 && key != "Shift"));
    if (wantAppend && kb.multiCapable && kb.specialKind == 0 && !kb.cur.empty() && Lower(Trim(kb.cur)) != "none") {
        std::vector<std::string> parts;
        size_t a = 0;
        while (a < kb.cur.size()) {
            size_t c = kb.cur.find(',', a);
            std::string tok = Trim(kb.cur.substr(a, c == std::string::npos ? std::string::npos : c - a));
            if (!tok.empty() && Lower(tok) != "none") parts.push_back(tok);
            if (c == std::string::npos) break;
            a = c + 1;
        }
        bool dup = false;
        for (const auto& p : parts) if (Lower(p) == Lower(key)) { dup = true; break; }
        if (!dup) {
            if (parts.size() >= 3) parts.resize(2);
            parts.push_back(key);
        }
        std::string joined;
        for (size_t i = 0; i < parts.size(); ++i) joined += (i ? ", " : "") + parts[i];
        kb.cur = joined.empty() ? key : joined;
    } else {
        kb.cur = key;
    }
    S.bindCapture = -1;
}

static std::string VkToVodkaKey(WPARAM vk, LPARAM /*lp*/) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk));
    if (vk >= '0' && vk <= '9') return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F12) return "F" + std::to_string((int)(vk - VK_F1 + 1));
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "Num" + std::to_string((int)(vk - VK_NUMPAD0));
    switch (vk) {
    case VK_SPACE: return "Space";
    case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return "Shift";
    case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return "Ctrl";
    case VK_MENU: case VK_LMENU: case VK_RMENU: return "Alt";
    case VK_TAB: return "Tab";
    case VK_CAPITAL: return "CapsLock";
    case VK_RETURN: return "Enter";
    case VK_BACK: return "Backspace";
    case VK_UP: return "Up";
    case VK_DOWN: return "Down";
    case VK_LEFT: return "Left";
    case VK_RIGHT: return "Right";
    case VK_INSERT: return "Insert";
    case VK_DELETE: return "Delete";
    case VK_HOME: return "Home";
    case VK_END: return "End";
    case VK_PRIOR: return "PageUp";
    case VK_NEXT: return "PageDown";
    case VK_OEM_1: return "Semicolon";
    case VK_OEM_PLUS: return "Equals";
    case VK_OEM_COMMA: return "Comma";
    case VK_OEM_MINUS: return "Minus";
    case VK_OEM_PERIOD: return "Period";
    case VK_OEM_2: return "Slash";
    case VK_OEM_3: return "Grave";
    case VK_OEM_4: return "LBracket";
    case VK_OEM_5: return "Backslash";
    case VK_OEM_6: return "RBracket";
    case VK_OEM_7: return "Quote";
    default: return "";
    }
}

static void Load(const std::wstring& base) {
    InitPaths(base);
    Build();
    S.tab = T_SISTEM;
    S.focusRow = -1;
    EnsureHw();
    S.sysLevel = S.rec.tier;
    std::string vs = ReadAll(S.p.vodkaSettings);
    std::string koz = ReadAll(S.p.kozIni);
    std::string opt = ReadAll(S.p.options);
    std::string ps1 = ReadAll(base + L"\\user.ps1");
    std::string coop = ReadAll(S.p.coopIni);
    std::string upd = ReadAll(S.p.updIni);

    std::string bp = Lower(Trim(IniGet(koz, "basit_profil", "otomatik")));
    if (bp == "akicilik") S.sysMode = 1;
    else if (bp == "kalite") S.sysMode = 0;
    S.rec = kzsc::Recommend(S.hw, S.sysMode);
    SetLoadedVal(R_SIMPLE_MODE, bp);
    int detTier = DetectTier(vs);
    SetLoaded(R_PRESET, detTier);
    S.sysLevel = (detTier >= 0 && detTier <= 3) ? detTier : S.rec.tier;
    std::string fr = Lower(Trim(IniGet(vs, "frame_rate", "default")));
    if (fr == "75" || fr == "90" || fr == "100" || fr == "110") fr = "120";
    SetLoadedVal(R_FPS, (fr.empty() || fr == "default") ? "60" : fr);
    std::string up = IniGet(vs, "upscaler", "default");
    if (S.hw.vendor == 0x1002 && Lower(up) == "dlss") up = "xess";
    SetLoadedVal(R_UPSCALER, up);
    {
        std::string um = Lower(Trim(IniGet(vs, "upscaler_mode", "quality")));
        if (um.empty() || um == "default") um = "quality";
        else if (um == "ultra_quality") um = "ultra quality";
        else if (um == "ultra_performance") um = "ultra performance";
        SetLoadedVal(R_UPMODE, um);
    }
    SetLoadedVal(R_FG, IniGet(vs, "frame_generation", "off") == "default" ? "off" : IniGet(vs, "frame_generation", "off"));
    {
        std::string fgn = IniGet(vs, "frame_generator", "default");
        if (S.hw.vendor == 0x1002 && Lower(fgn) == "dlss") fgn = "xess";
        SetLoadedVal(R_FGEN, fgn);
    }
    std::string td = IniGet(vs, "texture_detail", "full");
    SetLoadedVal(R_TEXDETAIL, td == "default" ? "full" : td);
    {
        auto def = [&](const char* k, const char* d) { std::string v = IniGet(vs, k, d); return v == "default" ? std::string(d) : v; };
        SetLoadedVal(R_SHARP, def("upscaler_sharpening", "off"));
        SetLoadedVal(R_REFLEX, def("reflex", "boost"));
        SetLoadedVal(R_MBLUR, def("motion_blur", "off"));
        SetLoadedVal(R_RAINFIX, def("rain_fix", "on"));
        SetLoadedVal(R_AIMVIG, def("aim_vignette", "off"));
        SetLoadedVal(R_DARKEDGE, def("dark_edges", "off"));
        SetLoadedVal(R_FPFOV, def("first_person_fov", "100"));
        SetLoadedVal(R_NR, def("neural_rendering", "off"));
        SetLoadedVal(R_NRSCALE, def("neural_rendering_scale", "100%"));
        SetLoadedVal(R_RR, def("ray_reconstruction", "off"));
        SetLoadedVal(R_FWARP, def("frame_warp", "off"));
        SetLoadedVal(R_HDR, def("hdr", "off"));
        SetLoadedVal(R_AMD_SAFE, IniGet(koz, "amd_guvenli_baslangic", "1") == "0" ? "0" : "1");
        SetLoadedVal(R_AMD_GLASS, IniGet(koz, "amd_glass_prepass", "0") == "1" ? "1" : "0");
        SetLoadedVal(R_AMD_ALIAS, IniGet(koz, "amd_alias_share", "auto"));
        SetLoadedVal(R_AMD_RDNA, IniGet(koz, "amd_kills_go_on", "rdna-exclusions"));
        RefreshRuntimes();
    }

    auto envOr = [&](const char* kozKey, const char* envName, const char* def) {
        std::string v = IniGet(koz, kozKey);
        if (v.empty()) v = UserPs1Env(ps1, envName);
        if (v.empty()) v = def;
        return v;
    };
    auto vsBoolOr = [&](const char* vsKey, const char* kozKey, const char* envName, const char* def) {
        std::string sv = Lower(IniGet(vs, vsKey));
        if (sv == "on" || sv == "1") return std::string("1");
        if (sv == "off" || sv == "0") return std::string("0");
        return envOr(kozKey, envName, def);
    };
    SetLoadedVal(R_DOF, vsBoolOr("depth_of_field", "alan_derinligi", "LARP_DEPTH_OF_FIELD", "0"));
    SetLoadedVal(R_HEAT, vsBoolOr("heat_haze", "isi_pusu", "LARP_HEAT_HAZE", "0"));
    SetLoadedVal(R_VIG, vsBoolOr("vignette", "vinyet", "LARP_VIGNETTE", "0"));
    SetLoadedVal(R_RES, IniGet(koz, "cozunurluk", "2560x1440"));
    SetLoadedVal(R_DISPLAY, envOr("ekran", "LARP_DISPLAY_MODE", "borderless"));
    SetLoadedVal(R_CONSOLE, IniGet(koz, "konsol", "series-x"));
    SetLoadedVal(R_STREAM, IniGet(opt, "stream_budget", "default"));
    SetLoadedVal(R_INTRO, IniGet(koz, "intro", "1"));
    S.bindCapture = -1;
    S.bindScroll = 0;
    {
        std::string tp = IniGet(koz, "tus_profili", "kozmos-ozel");
        SetLoadedVal(R_KEYS, tp);
        LoadBindsFromProfile(tp, true);
    }

    SetLoaded(R_COOP, Exists(S.p.coopAsi) ? 0 : (Exists(S.p.coopAsiOff) ? 1 : 0));
    SetLoadedText(R_NICK, W(IniGet(coop, "nickname", "Oyuncu")));
    SetLoadedText(R_HOST, W(IniGet(coop, "host_ip", "")));
    SetLoadedText(R_PORT, W(IniGet(coop, "port", "7777")));
    SetLoadedVal(R_PVP, IniGet(coop, "pvp_damage", "1"));
    SetLoadedVal(R_TRAFFIC, IniGet(coop, "traffic_mode", "0") == "0" ? "0" : "1");

    // tek gecerli Discord baglantisi: eski kurulumlardaki eski baglanti (kozmos.ini) yok sayilir ve kaydedince duzelir
    S.discordUrl = kDefaultDiscordUrl;
    bool fullDub = HasFullDubArchive() || Lower(IniGet(koz, "dublaj_mod")) == "full";
    S.dubMod = fullDub ? "full" : "demo";
    {
        std::string sfx = IniGet(koz, "ui_ses", "1");
        SetLoadedVal(R_UI_SFX, sfx == "0" ? "0" : "1");
        kzfx::g_audioEnabled = (sfx != "0");
    }
    {
        std::string acc = Lower(Trim(IniGet(koz, "vurgu_rengi", "turuncu")));
        if (acc != "altin" && acc != "mavi" && acc != "yesil") acc = "turuncu";
        SetLoadedVal(R_ACCENT, acc);
        ui::SetAccentByName(acc);
    }
    ReadLastPlayFps();

    SetLoadedVal(R_UPD_AUTO, IniGet(upd, "auto_update", "0") == "1" ? "1" : "0");
    SetLoadedVal(R_UPD_CHANNEL, Lower(IniGet(upd, "channel", "latest")) == "stable" ? "stable" : "latest");

    RefreshGameInfo();
    RefreshUpdateInfo();
    EnsureBindingProfiles();
    S.loaded = true;
    S.dirty = false;
}

// Kalite paketi secilince ilgili alt ayarlari da onerilen degere cek
static void OnTierPicked(int t) {
    if (t < 0 || t > 3) return;
    Row* um = FindRow(R_UPMODE);
    if (um) um->sel = OptIndex(*um, kTierUpMode[t]);
    Row* tx = FindRow(R_TEXDETAIL);
    if (tx) tx->sel = OptIndex(*tx, kTierTex[t]);
}

// Basit profil secimi: Akicilik (0) / Otomatik (1) / Kalite (2)
static void OnSimpleModePicked(int sm) {
    if (sm < 0 || sm > 2) return;
    kzsc::SimpleRec sr = kzsc::RecommendSimple(S.hw, sm);
    kzsf::Safe sf = kzsf::Profile(S.hw);
    if (Row* r = FindRow(R_PRESET)) r->sel = sr.tier;
    if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, std::to_string(sr.fps));
    if (Row* r = FindRow(R_UPSCALER)) r->sel = OptIndex(*r, sr.upscaler);
    if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, sr.upMode);
    if (Row* r = FindRow(R_TEXDETAIL)) r->sel = OptIndex(*r, sr.texDetail);
    if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, sr.fg);
    if (Row* r = FindRow(R_FGEN)) r->sel = OptIndex(*r, (std::string(sr.upscaler) == "dlss") ? "dlss" : "xess");
    if (Row* r = FindRow(R_SHARP)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_MBLUR)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_RAINFIX)) r->sel = OptIndex(*r, "on");
    if (Row* r = FindRow(R_AIMVIG)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_DARKEDGE)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_REFLEX)) r->sel = OptIndex(*r, (std::string(sr.upscaler) == "dlss") ? "boost" : "off");
    if (Row* r = FindRow(R_DOF)) r->sel = OptIndex(*r, "0");
    if (Row* r = FindRow(R_HEAT)) r->sel = OptIndex(*r, "0");
    if (Row* r = FindRow(R_VIG)) r->sel = OptIndex(*r, "0");
    if (Row* r = FindRow(R_CONSOLE)) r->sel = OptIndex(*r, sr.console);
    if (Row* r = FindRow(R_STREAM)) r->sel = OptIndex(*r, sf.stream);
    if (Row* r = FindRow(R_NR)) if (!sf.allowNeural) r->sel = OptIndex(*r, "off");
}

static bool SwitchBindings(const std::string& from, const std::string& to) {
    EnsureBindingProfiles();
    std::wstring fromF = S.p.bindDir + L"\\" + W(from) + L".ini";
    std::wstring toF = S.p.bindDir + L"\\" + W(to) + L".ini";
    if (!Exists(toF)) return false;
    // F10'da yapilan degisiklikleri eski profile geri kaydet
    if (Exists(S.p.bindLive) && !from.empty()) CopyFileW(S.p.bindLive.c_str(), fromF.c_str(), FALSE);
    std::string data = ReadAll(toF);
    if (data.empty()) return false;
    return WriteAll(S.p.bindLive, data);
}

// Dondurur: kaydedilen dosya sayisi (<0 hata)
static int Save(std::wstring& err) {
    int wrote = 0;
    // 1) VODKA settings.ini (sadece degisen anahtarlar)
    {
        std::string vs = ReadAll(S.p.vodkaSettings);
        std::string orig = vs;
        if (!vs.empty()) {
            if (Changed(R_FPS)) IniSet(vs, "frame_rate", SelVal(R_FPS), "picture", true);
            std::string up = SelVal(R_UPSCALER);
            if (Changed(R_UPSCALER)) {
                IniSet(vs, "upscaler", up, "picture", true);
                if (!Changed(R_FGEN)) {
                    if (up == "fsr") IniSet(vs, "frame_generator", "fsr", "picture", true);
                    else if (up == "xess") IniSet(vs, "frame_generator", "xess", "picture", true);
                    else if (up == "dlss") IniSet(vs, "frame_generator", "dlss", "picture", true);
                }
            }
            if (Changed(R_FGEN)) IniSet(vs, "frame_generator", SelVal(R_FGEN), "picture", true);
            if (Changed(R_UPMODE)) IniSet(vs, "upscaler_mode", SelVal(R_UPMODE), "picture", true);
            if (Changed(R_FG) || Changed(R_UPSCALER)) {
                std::string fg = SelVal(R_FG);
                std::string curUp = up.empty() ? IniGet(vs, "upscaler") : up;
                if (curUp == "default" || curUp == "off") fg = "off";
                else if (curUp != "dlss" && (fg == "3x" || fg == "4x" || fg == "5x" || fg == "6x")) fg = "2x";
                if (!fg.empty()) IniSet(vs, "frame_generation", fg, "picture", true);
                if (fg == "2x" || fg == "3x" || fg == "4x" || fg == "5x" || fg == "6x") {
                    IniSet(vs, "motion_blur", "off", "picture", true);
                    IniSet(vs, "ray_reconstruction", "off", "picture", true);
                    IniSet(vs, "upscaler_sharpening", "off", "picture", true);
                    IniSet(vs, "sync_interval", "default", "picture", true);
                    IniSet(vs, "ssro_sample_count", "2", "untested", true);
                    if (curUp == "dlss") IniSet(vs, "reflex", "boost", "picture", true);
                }
            }
            if (Changed(R_SHARP)) IniSet(vs, "upscaler_sharpening", SelVal(R_SHARP), "picture", true);
            if (Changed(R_REFLEX)) IniSet(vs, "reflex", SelVal(R_REFLEX), "picture", true);
            if (Changed(R_TEXDETAIL)) IniSet(vs, "texture_detail", SelVal(R_TEXDETAIL), "picture", true);
            if (Changed(R_MBLUR)) IniSet(vs, "motion_blur", SelVal(R_MBLUR), "picture", true);
            if (Changed(R_RAINFIX)) IniSet(vs, "rain_fix", SelVal(R_RAINFIX), "picture", true);
            if (Changed(R_AIMVIG)) IniSet(vs, "aim_vignette", SelVal(R_AIMVIG), "picture", true);
            if (Changed(R_DARKEDGE)) IniSet(vs, "dark_edges", SelVal(R_DARKEDGE), "picture", true);
            if (Changed(R_FPFOV)) IniSet(vs, "first_person_fov", SelVal(R_FPFOV), "picture", true);
            if (Changed(R_NR)) IniSet(vs, "neural_rendering", SelVal(R_NR), "picture", true);
            if (Changed(R_NRSCALE)) IniSet(vs, "neural_rendering_scale", SelVal(R_NRSCALE), "picture", true);
            if (Changed(R_RR)) IniSet(vs, "ray_reconstruction", SelVal(R_RR), "picture", true);
            if (Changed(R_FWARP)) IniSet(vs, "frame_warp", SelVal(R_FWARP), "picture", true);
            if (Changed(R_HDR)) IniSet(vs, "hdr", SelVal(R_HDR), "picture", true);
            if (Changed(R_DISPLAY)) IniSet(vs, "display_mode", SelVal(R_DISPLAY), "picture", true);
            if (Changed(R_RES)) IniSet(vs, "resolution", SelVal(R_RES), "picture", true);
            if (Changed(R_DOF)) IniSet(vs, "depth_of_field", SelVal(R_DOF) == "0" ? "off" : "on", "picture", true);
            if (Changed(R_HEAT)) IniSet(vs, "heat_haze", SelVal(R_HEAT) == "0" ? "off" : "on", "picture", true);
            if (Changed(R_VIG)) IniSet(vs, "vignette", SelVal(R_VIG) == "0" ? "off" : "on", "picture", true);
            Row* pr = FindRow(R_PRESET);
            if (pr && pr->sel != pr->loadedSel && pr->sel >= 0 && pr->sel < 4)
            {
                kzsf::Safe sf = kzsf::Profile(S.hw);
                for (auto& kv : kTier) {
                    const char* val = kv.v[pr->sel];
                    if (sf.rtLow && !strcmp(kv.k, "rt_dynamic_shadows")) val = "off";
                    else if (sf.rtLow && kzsf::IsRtKey(kv.k)) val = "low";
                    else if ((sf.amd || sf.lowVram) && !strcmp(kv.k, "tree_quality")) val = "medium";
                    IniSet(vs, kv.k, val, "untested", true);
                }
                // Shader bozulmalarini onleyen sabit korumalar
                IniSet(vs, "motion_blur", "off", "picture", true);
                IniSet(vs, "frame_warp", "off", "picture", true);
                IniSet(vs, "tree_tessellation_enabled", "off", "untested", true);
                IniSet(vs, "directional_screen_space_shadow_quality", "0", "untested", true);
                IniSet(vs, "world_height_shadow_quality", "0", "untested", true);
                if (sf.rtLow) {
                    IniSet(vs, "ray_reconstruction", "off", "picture", true);
                }
            }
            if (vs != orig) {
                CopyFileW(S.p.vodkaSettings.c_str(), (S.p.vodkaSettings + L".kozmos.bak").c_str(), FALSE);
                if (!WriteAll(S.p.vodkaSettings, vs)) { err = T(L"Grafik ayar dosyas\u0131 (settings.ini) yaz\u0131lamad\u0131"); return -1; }
                ++wrote;
            }
        }
    }
    // 2) options.ini
    {
        std::string o = ReadAll(S.p.options), orig = o;
        if (Changed(R_STREAM)) IniSet(o, "stream_budget", SelVal(R_STREAM), "", true);
        std::string curFps = SelVal(R_FPS);
        if (Changed(R_FPS) || (!curFps.empty() && Lower(Trim(IniGet(o, "frame_rate"))) != Lower(curFps))) {
            IniSet(o, "frame_rate", curFps, "", true);
        }
        if (o != orig) { if (!WriteAll(S.p.options, o)) { err = T(L"options.ini yaz\u0131lamad\u0131"); return -1; } ++wrote; }
    }
    // 3) kozmos.ini (Kozmos'a ait; her zaman tam yazilir, discord_url korunur)
    {
        Row* pr = FindRow(R_PRESET);
        static const char* tierNames[5] = {"dusuk", "orta", "yuksek", "ultra", "ozel"};
        std::string dubModeOut = HasFullDubArchive() ? "full" : (S.dubMod == "full" ? "full" : "demo");
        std::string prep = Lower(Trim(IniGet(ReadAll(S.p.kozIni), "shader_hazirlik")));
        if (prep != "full" && prep != "balanced" && prep != "fast") prep = kzsf::Profile(S.hw).prepare;
        std::string oldGen = ReadAll(S.p.kozIni);
        std::string ayarKey = Trim(IniGet(oldGen, "ayar_tusu"));
        if (ayarKey.empty()) ayarKey = "f10";
        std::string basitProf = SelVal(R_SIMPLE_MODE);
        if (basitProf.empty()) basitProf = "otomatik";
        std::string amdSafeOut = FindRow(R_AMD_SAFE) ? SelVal(R_AMD_SAFE) : IniGet(oldGen, "amd_guvenli_baslangic", "1");
        std::string amdGlassOut = FindRow(R_AMD_GLASS) ? SelVal(R_AMD_GLASS) : IniGet(oldGen, "amd_glass_prepass", "0");
        std::string amdAliasOut = FindRow(R_AMD_ALIAS) ? SelVal(R_AMD_ALIAS) : IniGet(oldGen, "amd_alias_share", "auto");
        std::string amdRdnaOut = FindRow(R_AMD_RDNA) ? SelVal(R_AMD_RDNA) : IniGet(oldGen, "amd_kills_go_on", "rdna-exclusions");
        if (amdSafeOut.empty()) amdSafeOut = "1";
        if (amdGlassOut.empty()) amdGlassOut = "0";
        if (amdAliasOut.empty()) amdAliasOut = "auto";
        if (amdRdnaOut.empty()) amdRdnaOut = "rdna-exclusions";
        std::string k =
            "; Kozmos launcher ayarlari (Kozmos.exe -> AYARLAR yazar, launch-vodka.ps1 okur)\r\n"
            "[genel]\r\ndil=" + std::string(kzl::kCodes[kzl::g_lang]) + "\r\n"
            "discord_url=" + S.discordUrl + "\r\n"
            "ayar_tusu=" + ayarKey + "\r\n"
            "vurgu_rengi=" + (SelVal(R_ACCENT).empty() ? std::string("turuncu") : SelVal(R_ACCENT)) + "\r\n\r\n"
            "[ses]\r\n"
            "altyazi=auto\r\n"
            "dublaj=auto\r\n"
            "dublaj_mod=" + dubModeOut + "\r\n"
            "ui_ses=" + SelVal(R_UI_SFX) + "\r\n\r\n"
            "[grafik]\r\n"
            "basit_profil=" + basitProf + "\r\n"
            "kalite=" + std::string(pr && pr->sel >= 0 && pr->sel < 5 ? tierNames[pr->sel] : "ozel") + "\r\n"
            "cozunurluk=" + SelVal(R_RES) + "\r\n"
            "ekran=" + SelVal(R_DISPLAY) + "\r\n"
            "alan_derinligi=" + SelVal(R_DOF) + "\r\n"
            "isi_pusu=" + SelVal(R_HEAT) + "\r\n"
            "vinyet=" + SelVal(R_VIG) + "\r\n"
            "\r\n[baslat]\r\n"
            "konsol=" + SelVal(R_CONSOLE) + "\r\n"
            "intro=" + SelVal(R_INTRO) + "\r\n"
            "\r\n[kontrol]\r\n"
            "tus_profili=" + SelVal(R_KEYS) + "\r\n"
            "\r\n[amd]\r\n"
            "amd_guvenli_baslangic=" + amdSafeOut + "\r\n"
            "amd_glass_prepass=" + amdGlassOut + "\r\n"
            "amd_alias_share=" + amdAliasOut + "\r\n"
            "amd_kills_go_on=" + amdRdnaOut + "\r\n"
            "\r\n[motor]\r\n"
            "; shader hazirligi: full (oyun icinde derleme takilmasi olmaz), balanced, fast\r\n"
            "shader_hazirlik=" + prep + "\r\n";
        // [performans] (Kozmos performans denemeleri, launch-vodka.ps1 okur): launcher yonetmez, oldugu gibi korunur
        {
            std::string old = ReadAll(S.p.kozIni), low = Lower(old);
            size_t a0 = low.find("[performans]");
            if (a0 != std::string::npos && (a0 == 0 || old[a0 - 1] == '\n')) {
                size_t b0 = low.find("\n[", a0 + 12);
                std::string blk = old.substr(a0, b0 == std::string::npos ? std::string::npos : b0 + 1 - a0);
                while (!blk.empty() && (blk.back() == '\n' || blk.back() == '\r' || blk.back() == ' ')) blk.pop_back();
                k += "\r\n" + blk + "\r\n";
            }
        }
        if (k != ReadAll(S.p.kozIni)) { if (!WriteAll(S.p.kozIni, k)) { err = T(L"kozmos.ini yaz\u0131lamad\u0131"); return -1; } ++wrote; }
        kzfx::g_audioEnabled = (SelVal(R_UI_SFX) != "0");
        ui::SetAccentByName(SelVal(R_ACCENT));
    }
    // 3b) RPF/Dublaj durumu kullanicinin MODLAR secimine birakilir (dil degisimi dublaji ezmez)
    // 4) tus profili, kontrol ayarlari ve ozel tus atamalari
    if (Changed(R_KEYS)) {
        Row* r = FindRow(R_KEYS);
        std::string from = (r->loadedSel >= 0) ? r->opts[r->loadedSel].value : "kozmos-ozel";
        if (!SwitchBindings(from, SelVal(R_KEYS))) { err = T(L"Tu\u015F profili de\u011Fi\u015Ftirilemedi"); return -1; }
        ++wrote;
    }
    {
        static const std::pair<RowId, const char*> kCtrlKeys[] = {
            {R_C_ENABLED, "Enabled"}, {R_C_NATIVEAIM, "NativeAim"}, {R_C_MENUMOUSE, "MenuMouse"},
            {R_C_NATIVEACT, "NativeActions"}, {R_C_AUTOPAD, "AutoPadLayout"}, {R_C_PROMPTS, "Prompts"},
            {R_C_AIMSENS, "AimSensitivity"}, {R_C_STICKSENS, "Sensitivity"}, {R_C_INVERTY, "InvertY"},
            {R_C_WHEELWEP, "WheelWeaponSwitch"}, {R_C_SPRINTMODE, "SprintMode"}, {R_C_WALKSCALE, "WalkScale"},
            {R_C_KBDRIVE, "KeyboardDriving"}, {R_C_AUTOCENTER, "VehicleAutoCenter"},
            {R_C_GASRAMP, "GasRiseMs"}, {R_C_GASFALL, "GasFallMs"},
            {R_C_AIRBUMPER, "AircraftBumperYaw"}, {R_C_AIRTKL, "AircraftTenkeyless"},
        };
        bool bindsChanged = false;
        bool ctrlChanged = false;
        bool specialChanged = false;
        for (const auto& b : S.binds) {
            if (b.specialKind == 0 && b.cur != b.loaded) bindsChanged = true;
            if ((b.specialKind == 1 || b.specialKind == 2) && b.cur != b.loaded) specialChanged = true;
        }
        for (const auto& ck : kCtrlKeys) if (Changed(ck.first)) { ctrlChanged = true; break; }
        if (bindsChanged || ctrlChanged) {
            EnsureBindingProfiles();
            std::string curProf = SelVal(R_KEYS);
            if (curProf.empty()) curProf = "kozmos-ozel";
            std::wstring profFile = S.p.bindDir + L"\\" + W(curProf) + L".ini";
            auto applyTo = [&](const std::wstring& path) {
                std::string data = ReadAll(path);
                if (data.empty()) data = PresetDefaultData(curProf);
                for (const auto& b : S.binds) {
                    if (b.specialKind == 0 && b.cur != b.loaded) IniSet(data, b.iniKey, b.cur, "", true);
                }
                for (const auto& ck : kCtrlKeys) {
                    if (Changed(ck.first)) IniSet(data, ck.second, SelVal(ck.first), "", true);
                }
                return WriteAll(path, data);
            };
            if (!applyTo(S.p.bindLive)) { err = T(L"bindings.ini yaz\u0131lamad\u0131"); return -1; }
            applyTo(profFile);
            ++wrote;
        }
        if (specialChanged) {
            std::string vs = ReadAll(S.p.vodkaSettings);
            std::string origVs = vs;
            std::string koz = ReadAll(S.p.kozIni);
            std::string origKoz = koz;
            for (const auto& b : S.binds) {
                if (b.specialKind == 1 && b.cur != b.loaded) {
                    std::string lv = Lower(b.cur);
                    if (!vs.empty()) IniSet(vs, "menu_key", lv, "picture", true);
                    if (!koz.empty()) IniSet(koz, "ayar_tusu", lv, "genel", false);
                } else if (b.specialKind == 2 && b.cur != b.loaded) {
                    if (!vs.empty()) IniSet(vs, "panel_key", Lower(b.cur), "picture", true);
                }
            }
            if (vs != origVs && !vs.empty()) WriteAll(S.p.vodkaSettings, vs);
            if (koz != origKoz && !koz.empty()) WriteAll(S.p.kozIni, koz);
            ++wrote;
        }
    }
    // 5) co-op
    {
        std::string c = ReadAll(S.p.coopIni), orig = c;
        if (Changed(R_NICK)) {
            std::string n = U8(FindRow(R_NICK)->text);
            if (Trim(n).empty()) { err = T(L"Oyuncu ad\u0131 bo\u015F olamaz"); return -1; }
            IniSet(c, "nickname", Trim(n), "", false);
        }
        if (Changed(R_HOST)) IniSet(c, "host_ip", Trim(U8(FindRow(R_HOST)->text)), "", false);
        if (Changed(R_PORT)) {
            int pnum = _wtoi(FindRow(R_PORT)->text.c_str());
            if (pnum < 1024 || pnum > 65535) { err = T(L"Port 1024-65535 aras\u0131nda olmal\u0131"); return -1; }
            IniSet(c, "port", std::to_string(pnum), "", false);
        }
        if (Changed(R_PVP)) IniSet(c, "pvp_damage", SelVal(R_PVP), "", false);
        if (Changed(R_TRAFFIC)) IniSet(c, "traffic_mode", SelVal(R_TRAFFIC), "", false);
        if (c != orig) { if (!WriteAll(S.p.coopIni, c)) { err = T(L"KozmosCoop.ini yaz\u0131lamad\u0131"); return -1; } ++wrote; }
        if (Changed(R_COOP)) {
            bool on = SelVal(R_COOP) == "1";
            BOOL ok = on ? MoveFileExW(S.p.coopAsiOff.c_str(), S.p.coopAsi.c_str(), MOVEFILE_REPLACE_EXISTING)
                         : MoveFileExW(S.p.coopAsi.c_str(), S.p.coopAsiOff.c_str(), MOVEFILE_REPLACE_EXISTING);
            if (!ok) { err = T(L"KozmosCoop.asi a\u00E7\u0131l\u0131p/kapat\u0131lamad\u0131"); return -1; }
            ++wrote;
        }
    }
    // 6) updater.ini
    {
        std::string u = ReadAll(S.p.updIni), orig = u;
        if (Changed(R_UPD_AUTO)) IniSet(u, "auto_update", SelVal(R_UPD_AUTO), "updater", false);
        if (Changed(R_UPD_CHANNEL)) IniSet(u, "channel", SelVal(R_UPD_CHANNEL), "updater", false);
        if (u != orig) { if (!WriteAll(S.p.updIni, u)) { err = T(L"updater.ini yaz\u0131lamad\u0131"); return -1; } ++wrote; }
    }
    // yeni "yuklenen" degerler
    for (auto& r : S.rows) { r.loadedSel = r.sel; r.loadedText = r.text; }
    for (auto& b : S.binds) b.loaded = b.cur;
    S.dirty = false;
    RefreshUpdateInfo();
    return wrote;
}

static bool AnyChange() {
    for (auto& r : S.rows) {
        if (r.kind == K_TEXT && r.text != r.loadedText) return true;
        if (r.kind == K_CHOICE && r.sel != r.loadedSel && r.sel >= 0) return true;
    }
    for (auto& b : S.binds) if (b.cur != b.loaded) return true;
    return false;
}

// ------------------------------------------------------------------ actions
static bool PickGameDir(HWND hwnd) {
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return false;
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dlg->SetTitle(T(L"GTA VI oyun klas\u00F6r\u00FCn\u00FC se\u00E7 (game_scarlett_master.exe olan klas\u00F6r)"));
    bool changed = false;
    if (SUCCEEDED(dlg->Show(hwnd))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                std::wstring dir = path;
                CoTaskMemFree(path);
                while (dir.size() > 3 && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
                if (!Exists(dir + L"\\game_scarlett_master.exe")) {
                    ShowToast(T(L"Bu klas\u00F6rde game_scarlett_master.exe yok!"));
                } else if (_wcsicmp(dir.c_str(), ReadGameDir().c_str()) != 0) {
                    std::string utf = "\xEF\xBB\xBF" + U8(dir) + "\r\n";
                    if (WriteAll(S.p.gameDirTxt, utf)) {
                        // KozmosRpfMods.ini: sadece game_dir guncellenir, rpf_dir'e dokunulmaz
                        std::string ini = ReadAll(S.p.rpfIni);
                        if (!ini.empty()) { IniSet(ini, "game_dir", U8(dir), "", false); WriteAll(S.p.rpfIni, ini); }
                        ShowToast(T(L"Oyun klas\u00F6r\u00FC kaydedildi"));
                        changed = true;
                    } else {
                        ShowToast(T(L"game-dir.txt yaz\u0131lamad\u0131"));
                    }
                }
            }
            item->Release();
        }
    }
    dlg->Release();
    RefreshGameInfo();
    return changed;
}

// Updater'i arka planda calistir; bitince WM_APP+7 gonderilir (wParam=cikis kodu, lParam=Action)
#define WM_KZ_UPD_DONE (WM_APP + 7)
struct UpdJob { HWND hwnd; std::wstring cmd; int action; std::wstring cwd; };
static DWORD WINAPI UpdThread(LPVOID param) {
    UpdJob* job = static_cast<UpdJob*>(param);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(job->cmd.begin(), job->cmd.end());
    buf.push_back(0);
    DWORD code = 9999;
    if (CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, job->cwd.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess, 15 * 60 * 1000);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hProcess);
    }
    PostMessageW(job->hwnd, WM_KZ_UPD_DONE, code, job->action);
    delete job;
    return 0;
}
static bool RunUpdater(HWND hwnd, const std::wstring& args, int action, const std::wstring& busyText) {
    if (S.updBusy || !Exists(S.p.updExe)) return false;
    UpdJob* job = new UpdJob{hwnd, L"\"" + S.p.updExe + L"\" " + args + L" --quiet --base \"" + S.p.base + L"\"", action, S.p.base};
    HANDLE t = CreateThread(nullptr, 0, UpdThread, job, 0, nullptr);
    if (!t) { delete job; return false; }
    CloseHandle(t);
    S.updBusy = true;
    S.updBusyText = busyText;
    RefreshUpdateInfo();
    return true;
}

// ------------------------------------------------------------------ Kozmos guncelleme paketi
static std::wstring PickPackage(HWND hwnd) {
    std::wstring out;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return out;
    COMDLG_FILTERSPEC fs[1] = {{L"Kozmos (*.zip)", L"*.zip"}};
    dlg->SetFileTypes(1, fs);
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetTitle(T(L"Kozmos g\u00FCncelleme paketini se\u00E7"));
    if (SUCCEEDED(dlg->Show(hwnd))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(dlg->GetResult(&it))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) { out = p; CoTaskMemFree(p); }
            it->Release();
        }
    }
    dlg->Release();
    return out;
}
static std::wstring PkgError(const kzpk::Result& r) {
    std::wstring d = W(r.detail);
    switch (r.code) {
    case 1: return T(L"Paket a\u00E7\u0131lamad\u0131");
    case 2: return T(L"Ge\u00E7" L"ersiz paket: kozmos-paket.ini yok ya da bozuk");
    case 3: return T(L"Do\u011Frulama ba\u015F" L"ar\u0131s\u0131z: ") + d + T(L"  \u2022  hi\u00E7" L"bir \u015F" L"ey yaz\u0131lmad\u0131");
    case 4: return T(L"Pakette izin verilmeyen dosya: ") + d + T(L"  \u2022  hi\u00E7" L"bir \u015F" L"ey yaz\u0131lmad\u0131");
    case 5: return T(L"Yaz\u0131lamad\u0131: ") + d + T(L"  \u2022  GER\u0130 AL ile eski h\u00E2line d\u00F6nebilirsin");
    case 6: return T(L"Oyun a\u00E7\u0131kken g\u00FCncellenemez");
    case 7: return T(L"Geri al\u0131nacak kurulum yok");
    default: return T(L"\u0130\u015Flem ba\u015F" L"ar\u0131s\u0131z oldu");
    }
}
static void PkgInstall(HWND hwnd) {
    std::wstring f = PickPackage(hwnd);
    if (f.empty()) return;
    HCURSOR old = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    kzpk::Result r = kzpk::Install(S.p.base, f, HasFullDubArchive(), kzd::GameRunning());
    SetCursor(old);
    if (r.code == 0) {
        wchar_t b[160];
        swprintf(b, 160, T(L"Kozmos v%ls kuruldu \u2714 (%d dosya)"), r.version.c_str(), r.written);
        std::wstring m = b;
        if (r.exeReplaced) { S.pkgRestart = true; m += T(L"  \u2022  Launcher'\u0131 yeniden ba\u015Flat"); }
        ShowToast(m);
    } else {
        ShowToast(PkgError(r));
    }
    RefreshUpdateInfo();
    RefreshGameInfo();
}
static void PkgRollback() {
    kzpk::Result r = kzpk::Rollback(S.p.base, kzd::GameRunning());
    if (r.code == 0) {
        if (r.exeReplaced) S.pkgRestart = true;
        ShowToast(T(L"\u00D6nceki Kozmos s\u00FCr\u00FCm\u00FCne d\u00F6n\u00FCld\u00FC") + (r.version.empty() ? std::wstring() : (L" (v" + r.version + L")")) +
                  (r.exeReplaced ? T(L"  \u2022  Launcher'\u0131 yeniden ba\u015Flat") : std::wstring()));
    } else {
        ShowToast(PkgError(r));
    }
    RefreshUpdateInfo();
    RefreshGameInfo();
}

// ------------------------------------------------------------------ GitHub tek tikla guncelleme
struct GhCheckJob { HWND hwnd; std::string installedVer; bool userTriggered; };
struct GhCheckResult { kzgh::ReleaseInfo rel; bool userTriggered = false; };
struct GhInstallJob { HWND hwnd; std::wstring base; kzgh::ReleaseInfo rel; bool fullDub; };
struct GhInstallResult { bool dlOk = false; std::string dlErr; kzpk::Result pkg; };
struct GhProgressMsg { int pct = 0; std::wstring text; };

static void PostGhProgress(HWND hwnd, int pct, const std::wstring& text) {
    if (!hwnd) return;
    PostMessageW(hwnd, WM_KZ_GH_PROGRESS, 0, reinterpret_cast<LPARAM>(new GhProgressMsg{pct, text}));
}

static void GhDlProgress(int pct, unsigned long long doneBytes, unsigned long long totalBytes, const char* phase, void* ctx) {
    HWND hwnd = static_cast<HWND>(ctx);
    wchar_t buf[160]{};
    if (phase && !strcmp(phase, "sha256")) {
        swprintf_s(buf, L"SHA-256 do\u011Frulan\u0131yor... (%%%d)", pct);
    } else if (phase && !strcmp(phase, "verify_done")) {
        swprintf_s(buf, L"Do\u011Frulama tamam, kurulum ba\u015Fl\u0131yor... (%%%d)", pct);
    } else if (totalBytes > 0) {
        double doneMb = static_cast<double>(doneBytes) / (1024.0 * 1024.0);
        double totMb = static_cast<double>(totalBytes) / (1024.0 * 1024.0);
        swprintf_s(buf, L"\u0130ndiriliyor... %.1f / %.1f MB (%%%d)", doneMb, totMb, pct);
    } else {
        swprintf_s(buf, L"GitHub'a ba\u011Flan\u0131l\u0131yor... (%%%d)", pct);
    }
    PostGhProgress(hwnd, pct, buf);
}

static void GhPkgProgress(int pct, const wchar_t* phase, void* ctx) {
    HWND hwnd = static_cast<HWND>(ctx);
    wchar_t buf[160]{};
    swprintf_s(buf, L"%ls (%%%d)", phase ? phase : L"Kuruluyor...", pct);
    PostGhProgress(hwnd, pct, buf);
}

static DWORD WINAPI GhCheckThread(LPVOID param) {
    GhCheckJob* job = static_cast<GhCheckJob*>(param);
    GhCheckResult* res = new GhCheckResult();
    res->rel = kzgh::CheckLatest(job->installedVer);
    res->userTriggered = job->userTriggered;
    PostMessageW(job->hwnd, WM_KZ_GH_CHECK_DONE, 0, reinterpret_cast<LPARAM>(res));
    delete job;
    return 0;
}

static bool StartGithubCheck(HWND hwnd, bool userTriggered) {
    if (S.ghBusy || S.p.base.empty()) return false;
    std::string cur = U8(kzpk::InstalledVersion(S.p.base, KOZMOS_VERSION));
    GhCheckJob* job = new GhCheckJob{hwnd, cur, userTriggered};
    HANDLE t = CreateThread(nullptr, 0, GhCheckThread, job, 0, nullptr);
    if (!t) { delete job; return false; }
    CloseHandle(t);
    S.ghBusy = true;
    S.ghBusyText = T(L"GitHub kontrol ediliyor...");
    RefreshUpdateInfo();
    return true;
}

static DWORD WINAPI GhInstallThread(LPVOID param) {
    GhInstallJob* job = static_cast<GhInstallJob*>(param);
    GhInstallResult* res = new GhInstallResult();
    std::wstring tmpDir = job->base + L"\\kozmos\\state";
    kzpk::MkDirs(tmpDir);
    std::wstring tmpZip = tmpDir + L"\\KozmosUpdate.zip.tmp";
    DeleteFileW(tmpZip.c_str());
    res->dlOk = kzgh::DownloadAndVerify(job->rel, tmpZip, res->dlErr, GhDlProgress, job->hwnd);
    if (res->dlOk) {
        res->pkg = kzpk::Install(job->base, tmpZip, job->fullDub, false, GhPkgProgress, job->hwnd);
        DeleteFileW(tmpZip.c_str());
    }
    PostMessageW(job->hwnd, WM_KZ_GH_INSTALL_DONE, 0, reinterpret_cast<LPARAM>(res));
    delete job;
    return 0;
}

static bool StartGithubInstall(HWND hwnd) {
    if (S.ghBusy) return false;
    if (kzd::GameRunning()) {
        ShowToast(T(L"Oyun a\u00E7\u0131kken g\u00FCncellenemez"));
        return false;
    }
    if (!S.ghRel.ok || !S.ghRel.updateAvailable || S.ghRel.zipUrl.empty()) {
        ShowToast(T(L"\u00D6nce g\u00FCncelleme kontrol\u00FC yap\u0131l\u0131yor..."));
        return StartGithubCheck(hwnd, true);
    }
    GhInstallJob* job = new GhInstallJob{hwnd, S.p.base, S.ghRel, HasFullDubArchive()};
    HANDLE t = CreateThread(nullptr, 0, GhInstallThread, job, 0, nullptr);
    if (!t) { delete job; return false; }
    CloseHandle(t);
    S.ghBusy = true;
    S.ghInstalling = true;
    S.ghPct = 1;
    S.ghPhase = T(L"Ba\u011Flan\u0131l\u0131yor...");
    S.ghBusyText = T(L"GitHub'dan indiriliyor ve kuruluyor...");
    ShowToast(T(L"Kozmos v") + W(S.ghRel.version) + T(L" GitHub'dan indiriliyor..."));
    RefreshUpdateInfo();
    return true;
}

struct HsInstallResult {
    bool ok = false;
    std::wstring msg;
};

static void StartHomesteadInstall(HWND hwnd) {
    if (S.hsBusy || S.p.base.empty()) return;
    if (kzd::GameRunning()) {
        ShowToast(T(L"Oyun a\u00E7\u0131kken Homestead kurulamaz"));
        return;
    }
    S.hsBusy = true;
    S.hsStatus = T(L"Resm\u00EE Homestead y\u00FCkleyici indiriliyor ve kuruluyor...");
    RefreshHomestead();
    ShowToast(T(L"Homestead indiriliyor (~80 MB)..."));
    std::wstring base = S.p.base;
    std::thread([hwnd, base]() {
        auto* res = new HsInstallResult();
        std::wstring toolsDir = base + L"\\kozmos\\tools";
        std::wstring modsDir = base + L"\\mods";
        kzcln::MkDirs(toolsDir);
        kzcln::MkDirs(modsDir);
        std::wstring exePath = toolsDir + L"\\Homestead.exe";
        std::wstring tmpPath = exePath + L".tmp";
        DeleteFileW(tmpPath.c_str());

        kzrt::Job dummyJob;
        std::string sha;
        std::wstring err;
        std::wstring dlUrl = L"https://git.gtahub.st/seven/homestead/releases/download/v0.2.0-rc.19/Homestead.exe";
        std::wstring apiTmp = toolsDir + L"\\homestead-latest.json.tmp";
        DeleteFileW(apiTmp.c_str());
        if (kzrt::Download(L"https://git.gtahub.st/api/v1/repos/seven/homestead/releases/latest",
                           apiTmp, 512ull * 1024ull, dummyJob, sha, err)) {
            std::string json = ReadAll(apiTmp);
            DeleteFileW(apiTmp.c_str());
            size_t pos = 0;
            while ((pos = json.find("https://", pos)) != std::string::npos) {
                size_t end = json.find('"', pos);
                if (end == std::string::npos) break;
                std::string cand = json.substr(pos, end - pos);
                if (cand.size() > 14 && cand.compare(cand.size() - 14, 14, "/Homestead.exe") == 0) {
                    dlUrl = W(cand);
                    break;
                }
                pos = end;
            }
        } else {
            DeleteFileW(apiTmp.c_str());
        }
        err.clear();
        bool dlOk = kzrt::Download(dlUrl.c_str(), tmpPath, 64ull * 1024ull * 1024ull, dummyJob, sha, err);
        if (dlOk) {
            MoveFileExW(tmpPath.c_str(), exePath.c_str(), MOVEFILE_REPLACE_EXISTING);
        } else {
            DeleteFileW(tmpPath.c_str());
        }
        if (!dlOk && GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
            res->ok = false;
            res->msg = L"Homestead indirilemedi: " + err;
            PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
            return;
        }
        // Remove any disabled copy so official installer places active homestead.dll cleanly
        DeleteFileW((modsDir + L"\\homestead.dll.off").c_str());
        std::wstring cmd = L"\"" + exePath + L"\" --install --mods \"" + modsDir + L"\"";
        std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back(L'\0');
        STARTUPINFOW si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exePath.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, toolsDir.c_str(), &si, &pi)) {
            res->ok = false;
            res->msg = L"Homestead.exe ba\u015Flat\u0131lamad\u0131";
            PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
            return;
        }
        WaitForSingleObject(pi.hProcess, 180000);
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        if (code == 0 && GetFileAttributesW((modsDir + L"\\homestead.dll").c_str()) != INVALID_FILE_ATTRIBUTES) {
            res->ok = true;
            res->msg = L"Homestead (Ev & Mobilya) kuruldu \u2714";
        } else {
            res->ok = false;
            res->msg = L"Homestead kurulumu ba\u015F" L"ar\u0131s\u0131z (kod " + std::to_wstring(code) + L")";
        }
        PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
    }).detach();
}

static void InstallHomesteadFromLocal(HWND hwnd) {
    if (S.hsBusy || S.p.base.empty()) return;
    if (kzd::GameRunning()) {
        ShowToast(T(L"Oyun a\u00E7\u0131kken Homestead kurulamaz"));
        return;
    }
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    COMDLG_FILTERSPEC fs[2] = {
        {L"Homestead Paketi (*.zip;*.exe)", L"*.zip;*.exe"},
        {L"Tum Dosyalar (*.*)", L"*.*"}
    };
    dlg->SetFileTypes(2, fs);
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    dlg->SetTitle(T(L"Homestead ZIP veya Homestead.exe se\u00E7"));
    std::wstring picked;
    if (SUCCEEDED(dlg->Show(hwnd))) {
        IShellItem* it = nullptr;
        if (SUCCEEDED(dlg->GetResult(&it))) {
            PWSTR p = nullptr;
            if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                picked = p;
                CoTaskMemFree(p);
            }
            it->Release();
        }
    }
    dlg->Release();
    if (picked.empty()) return;

    S.hsBusy = true;
    S.hsStatus = T(L"Se\u00E7ilen Homestead paketi kuruluyor...");
    RefreshHomestead();
    ShowToast(T(L"Homestead kuruluyor..."));
    std::wstring base = S.p.base;
    std::thread([hwnd, base, picked]() {
        auto* res = new HsInstallResult();
        std::wstring modsDir = base + L"\\mods";
        kzcln::MkDirs(modsDir);
        DeleteFileW((modsDir + L"\\homestead.dll.off").c_str());

        if (EndsWithI(picked, L".exe")) {
            std::wstring cmd = L"\"" + picked + L"\" --install --mods \"" + modsDir + L"\"";
            std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
            cmdBuf.push_back(L'\0');
            STARTUPINFOW si{}; si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (!CreateProcessW(picked.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                                CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                res->ok = false;
                res->msg = L"Homestead.exe ba\u015Flat\u0131lamad\u0131";
            } else {
                WaitForSingleObject(pi.hProcess, 180000);
                DWORD code = 1;
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                if (code == 0 && GetFileAttributesW((modsDir + L"\\homestead.dll").c_str()) != INVALID_FILE_ATTRIBUTES) {
                    res->ok = true;
                    res->msg = L"Homestead (Ev & Mobilya) kuruldu \u2714";
                } else {
                    res->ok = false;
                    res->msg = L"Homestead kurulumu ba\u015F" L"ar\u0131s\u0131z (kod " + std::to_wstring(code) + L")";
                }
            }
            PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
            return;
        }

        FILE* zf = nullptr;
        _wfopen_s(&zf, picked.c_str(), L"rb");
        mz_zip_archive z{};
        if (!zf || !mz_zip_reader_init_cfile(&z, zf, 0, 0)) {
            if (zf) fclose(zf);
            res->ok = false;
            res->msg = L"ZIP ar\u015Fivi a\u00E7\u0131lamad\u0131";
            PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
            return;
        }
        bool hasDll = false;
        mz_uint num = mz_zip_reader_get_num_files(&z);
        for (mz_uint i = 0; i < num; ++i) {
            mz_zip_archive_file_stat st{};
            if (!mz_zip_reader_file_stat(&z, i, &st)) continue;
            std::string fn = st.m_filename;
            if (fn.empty() || fn.find("..") != std::string::npos || fn[0] == '/' || fn[0] == '\\') continue;
            if (st.m_is_directory) continue;
            std::wstring rel = W(fn);
            for (auto& ch : rel) if (ch == L'/') ch = L'\\';
            std::wstring dst = modsDir + L"\\" + rel;
            size_t sl = dst.find_last_of(L'\\');
            if (sl != std::wstring::npos) kzcln::MkDirs(dst.substr(0, sl));
            HANDLE f = CreateFileW(dst.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f == INVALID_HANDLE_VALUE) continue;
            kzrt::Sha dummySha;
            kzrt::ExtractCtx ctx{f, &dummySha, false};
            bool ex = mz_zip_reader_extract_to_callback(&z, i, kzrt::ExtractWrite, &ctx, 0) && !ctx.fail;
            CloseHandle(f);
            if (ex && EndsWithI(rel, L"homestead.dll")) hasDll = true;
        }
        mz_zip_reader_end(&z);
        fclose(zf);
        if (hasDll || GetFileAttributesW((modsDir + L"\\homestead.dll").c_str()) != INVALID_FILE_ATTRIBUTES) {
            res->ok = true;
            res->msg = L"Homestead (Ev & Mobilya) ZIP'ten kuruldu \u2714";
        } else {
            res->ok = false;
            res->msg = L"ZIP i\u00E7inde homestead.dll bulunamad\u0131";
        }
        PostMessageW(hwnd, WM_KZ_HS_DONE, 0, reinterpret_cast<LPARAM>(res));
    }).detach();
}

static void RemoveHomestead() {
    if (S.hsBusy || S.p.base.empty()) return;
    if (kzd::GameRunning()) {
        ShowToast(T(L"Oyun a\u00E7\u0131kken Homestead kald\u0131r\u0131lamaz"));
        return;
    }
    std::wstring modsDir = S.p.base + L"\\mods";
    DeleteFileW((modsDir + L"\\homestead.dll").c_str());
    DeleteFileW((modsDir + L"\\homestead.dll.off").c_str());
    std::wstring hsDir = modsDir + L"\\Homestead";
    if (IsDir(hsDir)) {
        kzcln::DeleteDirContentsSafe(hsDir, 0);
        RemoveDirectoryW(hsDir.c_str());
    }
    S.hsStatus.clear();
    RefreshMods();
    ShowToast(T(L"Homestead kald\u0131r\u0131ld\u0131 (oyun kay\u0131tlar\u0131 korundu)"));
}

static void DoAction(HWND hwnd, Action a) {
    switch (a) {
    case A_PICK_GAMEDIR: PickGameDir(hwnd); break;
    case A_UPD_CHECK: RunUpdater(hwnd, L"check --force", A_UPD_CHECK, T(L"Kontrol ediliyor...")); break;
    case A_UPD_NOW: RunUpdater(hwnd, L"update", A_UPD_NOW, T(L"Kozmos \u00C7" L"ekirdek g\u00FCncelleniyor, l\u00FCtfen bekle...")); break;
    case A_UPD_ROLLBACK: RunUpdater(hwnd, L"rollback", A_UPD_ROLLBACK, T(L"\u00D6nceki s\u00FCr\u00FCme d\u00F6n\u00FCl\u00FCyor...")); break;
    case A_OPEN_LOGS: ShellExecuteW(hwnd, L"open", (S.p.base + L"\\kozmos\\logs").c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
    case A_OPEN_FOLDER: ShellExecuteW(hwnd, L"open", S.p.base.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
    case A_PKG_INSTALL: PkgInstall(hwnd); break;
    case A_PKG_ROLLBACK: PkgRollback(); break;
    case A_GH_CHECK: StartGithubCheck(hwnd, true); break;
    case A_GH_UPDATE: StartGithubInstall(hwnd); break;
    case A_PKG_FOLDER: {
        std::wstring d = S.p.base + L"\\kozmos\\yedek";
        kzpk::MkDirs(d);
        ShellExecuteW(hwnd, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    }
    case A_PKG_RESTART: {
        std::wstring exe = S.p.base + L"\\Kozmos.exe";
        ReleaseSingleInstanceMutex();
        if ((INT_PTR)ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, S.p.base.c_str(), SW_SHOWNORMAL) > 32) DestroyWindow(hwnd);
        break;
    }
    case A_MOD_T0: case A_MOD_T1: case A_MOD_T2: case A_MOD_T3: case A_MOD_T4: ToggleMod(a - A_MOD_T0); break;
    case A_MOD_ADD: AddModFile(hwnd); break;
    case A_MOD_REFRESH: RefreshMods(); ShowToast(T(L"Mod listesi yenilendi")); break;
    case A_MODS_FOLDER: ShellExecuteW(hwnd, L"open", (S.p.base + L"\\mods").c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
    case A_HS_INSTALL: StartHomesteadInstall(hwnd); break;
    case A_HS_ZIP: InstallHomesteadFromLocal(hwnd); break;
    case A_HS_PAGE: ShellExecuteW(hwnd, L"open", L"https://git.gtahub.st/seven/homestead/releases/latest", nullptr, nullptr, SW_SHOWNORMAL); break;
    case A_HS_REMOVE: RemoveHomestead(); break;
    case A_SAVES_BACKUP: SavesBackupNow(); break;
    case A_RT_NR: StartRuntime(kzrt::P_NR); break;
    case A_RT_RR: StartRuntime(kzrt::P_RR); break;
    case A_RT_CORE: StartRuntime(kzrt::P_CORE_DLSS); break;
    case A_RT_AMD: StartRuntime(kzrt::P_CORE_AMD); break;
    case A_SAVES_RESTORE: SavesRestorePrev(); break;
    case A_SAVES_FOLDER: {
        std::wstring d = SavesBackupDir();
        kzs::MkDirsW(d);
        ShellExecuteW(hwnd, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    }
    case A_OPEN_DISCORD: {
        std::string u = kDefaultDiscordUrl;
        ShellExecuteW(hwnd, L"open", W(u).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        break;
    }
    default: break;
    }
}

}  // namespace kz

// ------------------------------------------------------------------ hit ids for settings
enum KzHit {
    HIT_KZ_SAVE = 30,
    HIT_KZ_BACK = 31,
    HIT_KZ_BIND_RESET = 32,
    HIT_KZ_BIND_REPAIR = 33,
    HIT_KZ_BIND_APPEND = 34,
    HIT_KZ_TAB_BASE = 200,
    HIT_KZ_FIELD_BASE = 500,
    HIT_KZ_SYS_LEVEL = 3000,   // + seviye (0..3)
    HIT_KZ_SYS_MODE = 3050,    // + akicilik modu (0..1)
    HIT_KZ_SYS_APPLY = 3100,
    HIT_KZ_DIAG_RECHECK = 3200,
    HIT_KZ_SYS_VIEW = 3210,    // + 0 puan, 1 tanilama
    HIT_KZ_CTRL_VIEW = 3220,   // + 0 tus atamalari, 1 etkinlestirme & hassasiyet
    HIT_KZ_DIAG_BTN = 3300,    // + madde*4 + dugme
    HIT_KZ_PRESET_TILE = 3400, // + 0..4 (En Yuksek FPS .. Ozel)
    HIT_KZ_STEP_PREV = 3500,   // + row idx
    HIT_KZ_STEP_NEXT = 3600,   // + row idx
    HIT_KZ_QUICK_FLUID = 3700,
    HIT_KZ_QUICK_QUAL = 3701,
    HIT_KZ_RESET_GRAPHICS = 3702,
    HIT_KZ_BIND_BASE = 4000,   // + bind idx
    HIT_KZ_MOD_BASE = 5000,    // + toggleable mod idx
    HIT_KZ_OPT_BASE = 10000,   // + row*20 + opt (room for 500 rows)
    HIT_KZ_ACTION_BASE = 20000 // + row*8 + action
};

// SISTEM sekmesi: sistem puani, donanim, onerilen ayarlar; seviye artirilip dusurulebilir, UYGULA Grafik'e yazar
static const wchar_t* kLevelNames[4] = {L"D\u00FC\u015F\u00FCk", L"Orta", L"Y\u00FCksek", L"Ultra"};
static void ApplyRecommended(bool switchToGrafik = true) {
    using namespace kz;
    S.rec = kzsc::Recommend(S.hw, S.sysMode);
    int lv = std::max(0, std::min(3, S.sysLevel));
    kzsc::SimResult sim = kzsc::Simulate(S.hw, S.sysMode, lv, SelVal(R_RES));
    Row* pr = FindRow(R_PRESET);
    if (pr) { pr->sel = lv; OnTierPicked(lv); }
    if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, std::to_string(sim.targetFps));
    if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, sim.fg);
    if (Row* r = FindRow(R_UPSCALER)) r->sel = OptIndex(*r, sim.upscaler);
    if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, sim.upMode);
    if (Row* r = FindRow(R_FGEN)) r->sel = OptIndex(*r, (std::string(sim.upscaler) == "dlss") ? "dlss" : "xess");
    if (Row* r = FindRow(R_TEXDETAIL)) r->sel = OptIndex(*r, sim.texDetail);
    if (Row* r = FindRow(R_RR)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_FWARP)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_SHARP)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_MBLUR)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_RAINFIX)) r->sel = OptIndex(*r, "on");
    if (Row* r = FindRow(R_AIMVIG)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_DARKEDGE)) r->sel = OptIndex(*r, "off");
    if (Row* r = FindRow(R_REFLEX)) r->sel = OptIndex(*r, (std::string(sim.upscaler) == "dlss") ? "boost" : "off");
    if (Row* r = FindRow(R_DOF)) r->sel = OptIndex(*r, "0");
    if (Row* r = FindRow(R_HEAT)) r->sel = OptIndex(*r, "0");
    if (Row* r = FindRow(R_VIG)) r->sel = OptIndex(*r, "0");
    kzsf::Safe sf = kzsf::Profile(S.hw);
    if (Row* r = FindRow(R_SIMPLE_MODE)) r->sel = OptIndex(*r, S.sysMode == 1 ? "akicilik" : "kalite");
    if (Row* r = FindRow(R_STREAM)) r->sel = OptIndex(*r, sf.stream);
    if (Row* r = FindRow(R_CONSOLE)) r->sel = OptIndex(*r, sim.console);
    if (!sf.allowNeural) if (Row* r = FindRow(R_NR)) r->sel = OptIndex(*r, "off");
    if (switchToGrafik) {
        S.tab = T_GRAFIK;
        S.tabScroll = 0;
        S.tabScrollMax = 0;
    }
    std::wstring err;
    int n = Save(err);
    if (n < 0) {
        ShowToast(T(L"Kaydedilemedi: ") + err);
    } else {
        int fgm = kzsc::FgMult(sim.fg);
        wchar_t tb[180] = {};
        if (fgm > 1)
            swprintf(tb, 180, T(L"Ayarlar uyguland\u0131 ve kaydedildi \u2714 (tavan %d FPS, %dX FG \u2192 ~%d FPS)"), sim.targetFps, fgm, sim.estOutFps);
        else
            swprintf(tb, 180, T(L"Ayarlar uyguland\u0131 ve kaydedildi \u2714 (tavan %d FPS \u2192 ~%d FPS)"), sim.targetFps, sim.estOutFps);
        ShowToast(tb);
    }
}

// ------------------------------------------------------------------ SISTEM > PC TANILAMA
enum DiagCmd { DC_OPEN_PF = -1, DC_OPEN_HAGS = -2, DC_OPEN_CACHE = -3, DC_CLEAR_ARM = -4 };
static void StartDiag(HWND hwnd, int op) {
    using namespace kz;
    if (S.diagBusy) return;
    if (kzd::Start(hwnd, S.p.base, op)) { S.diagBusy = true; S.diagStarted = true; }
}
static void DiagButtons(int item, std::vector<std::pair<int, std::wstring>>& out) {
    using namespace kz;
    const kzd::Result& r = S.diag;
    out.clear();
    int st = r.st[item];
    switch (item) {
    case kzd::D_PAGEFILE:
        if (st == kzd::ST_WARN || st == kzd::ST_BAD) {
            out.push_back({kzd::OP_PAGEFILE_32G, T(L"24-32 GB SSD AYARLA")});
            out.push_back({kzd::OP_PAGEFILE_AUTO, T(L"WINDOWS Y\u00D6NETS\u0130N")});
            out.push_back({DC_OPEN_PF, T(L"AYARI A\u00C7")});
        }
        break;
    case kzd::D_DEFENDER:
        if (st != kzd::ST_OK) {
            out.push_back({kzd::OP_DEFENDER_EXCL, T(L"DI\u015ELAMA EKLE (Y\u00D6NET\u0130" L"C\u0130)")});
        }
        break;
    case kzd::D_HAGS:
        if (st == kzd::ST_WARN) {
            out.push_back({kzd::OP_HAGS_ON, T(L"A\u00C7 (Y\u00D6NET\u0130" L"C\u0130)")});
            out.push_back({DC_OPEN_HAGS, T(L"WINDOWS AYARI")});
        }
        break;
    case kzd::D_GPU:
        if (st == kzd::ST_WARN) out.push_back({kzd::OP_GPU_PREF, T(L"Y\u00DCKSEK PERFORMANS ATA")});
        break;
    case kzd::D_NVPROF:
        if (st == kzd::ST_WARN || st == kzd::ST_BAD) out.push_back({kzd::OP_NVPROF, T(L"TEK TIKLA AYARLA")});
        break;
    case kzd::D_CACHE:
        if (st != kzd::ST_WAIT) {
            out.push_back({kzd::OP_CACHE_REPAIR, T(L"ONAR")});
            bool armed = GetTickCount64() < S.clearArmUntil;
            out.push_back({armed ? kzd::OP_CACHE_CLEAR : DC_CLEAR_ARM, armed ? T(L"EM\u0130N M\u0130S\u0130N? TEKRAR TIKLA") : T(L"TEM\u0130ZLE")});
            out.push_back({DC_OPEN_CACHE, T(L"KLAS\u00D6R")});
        }
        break;
    default: break;
    }
}
static void DiagText(int item, std::wstring& title, std::wstring& detail) {
    using namespace kz;
    const kzd::Result& r = S.diag;
    int st = r.st[item];
    wchar_t b[256] = {};
    switch (item) {
    case kzd::D_PAGEFILE: {
        title = T(L"Sanal Bellek (Pagefile & Commit)");
        unsigned long long pf = r.commitMB > r.ramMB ? r.commitMB - r.ramMB : 0;
        swprintf(b, 256, T(L"RAM %llu GB  \u2022  Sanal %llu GB  \u2022  Toplam %llu GB"), (r.ramMB + 512) / 1024, (pf + 512) / 1024, (r.commitMB + 512) / 1024);
        detail = b;
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.ramMB >= 47000ull) detail += T(L"  \u2022  Y\u00FCksek RAM: Statik sanal bellek gerekmez \u2714");
        else if (r.commitMB >= 36864ull) detail += T(L"  \u2022  36+ GB Yeterli \u2714");
        else {
            unsigned long long iMB = 0, mMB = 0; bool sk = false;
            kzd::RecommendedPagefile(r.ramMB, kzd::DiskFreeMB(L"C:\\"), iMB, mMB, sk);
            if (sk) detail += T(L"  \u2022  Diskte yer az: Windows otomatik y\u00F6netimi korundu");
            else {
                wchar_t rec[128] = {};
                swprintf(rec, 128, T(L"  \u2022  Ak\u0131ll\u0131 \u00F6neri: %llu-%llu GB SSD sanal bellek"), iMB / 1024, mMB / 1024);
                detail += rec;
            }
        }
        break;
    }
    case kzd::D_HAGS:
        title = T(L"Donan\u0131m H\u0131zland\u0131rmal\u0131 GPU Zamanlamas\u0131 (HAGS)");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.hags == 1) detail = T(L"A\u00E7\u0131k \u2714 (DLSS Kare Olu\u015Fturma i\u00E7in A\u00E7\u0131k olmal\u0131; kapat\u0131l\u0131rsa FG devre d\u0131\u015F\u0131 kal\u0131r)");
        else if (st == kzd::ST_NA) detail = T(L"NVIDIA kart yok: FSR kare olu\u015Fturma i\u00E7in gerekmez");
        else if (r.hags == 0) detail = T(L"Kapal\u0131 (DLSS Kare Olu\u015Fturma devre d\u0131\u015F\u0131 kal\u0131r; a\u00E7\u0131p PC'yi yeniden ba\u015Flat\u0131n)");
        else detail = T(L"Durum okunamad\u0131: Windows ayar\u0131ndan a\u00E7\u0131k oldu\u011Funu kontrol et");
        break;
    case kzd::D_GPU:
        title = T(L"Y\u00FCksek Performansl\u0131 Ekran Kart\u0131");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.gpuCount <= 1) detail = T(L"Tek ekran kart\u0131: ayar gerekmez \u2714");
        else if (r.gpuPref) detail = T(L"Oyun y\u00FCksek performansl\u0131 karta atanm\u0131\u015F \u2714");
        else detail = T(L"\u0130ki ekran kart\u0131 bulundu: oyun t\u00FCmle\u015Fik karta d\u00FC\u015F" L"ebilir");
        break;
    case kzd::D_NVPROF:
        title = T(L"NVIDIA Shader Heap Profili");
        if (st == kzd::ST_NA) detail = T(L"NVIDIA kart yok ya da \u00E7" L"ekirdek kurulu de\u011Fil: gerekmez");
        else if (st == kzd::ST_WAIT) detail = r.gameRunning ? T(L"Oyun a\u00E7\u0131kken kontrol edilmez") : T(L"Kontrol ediliyor...");
        else if (st == kzd::ST_OK) detail = T(L"Ayarl\u0131 \u2714 (shader tak\u0131lmalar\u0131n\u0131 ve VRAM ta\u015F\u0131mas\u0131n\u0131 azalt\u0131r)");
        else if (st == kzd::ST_WARN) detail = T(L"Ayarl\u0131 de\u011Fil: bir kez y\u00F6netici izniyle ayarlanmal\u0131");
        else { swprintf(b, 256, T(L"Ayarlanamad\u0131 (kod %d)"), r.nvCode); detail = b; }
        break;
    case kzd::D_CACHE: {
        title = T(L"Shader \u00D6nbelle\u011Fi");
        if (st == kzd::ST_WAIT) { detail = T(L"Hesaplan\u0131yor..."); break; }
        swprintf(b, 256, T(L"Kozmos: %ls (%llu dosya)  \u2022  NVIDIA DXCache: %ls"), kzd::FmtSize(r.cacheBytes).c_str(), r.cacheFiles,
                 kzd::FmtSize(r.nvCacheBytes).c_str());
        detail = b;
        if (r.brokenFiles) {
            swprintf(b, 256, T(L"  \u2022  %llu bozuk/yar\u0131m dosya: ONAR"), r.brokenFiles);
            detail += b;
        } else {
            detail += T(L"  \u2022  G\u00FCncellemelerde korunur");
        }
        break;
    }
    case kzd::D_DISK:
        title = T(L"Disk Alan\u0131");
        if (st == kzd::ST_WAIT) { detail = T(L"Kontrol ediliyor..."); break; }
        swprintf(b, 256, T(L"Bo\u015F: %ls  \u2022  En az 20 GB \u00F6nerilir (shader \u00F6nbelle\u011Fi b\u00FCy\u00FCr)"), kzd::FmtSize(r.freeBytes).c_str());
        detail = b;
        break;
    case kzd::D_DEFENDER:
        title = T(L"Windows Defender D\u0131\u015Flamas\u0131");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.defenderExcl == 1) detail = T(L"Oyun ve Kozmos klas\u00F6rleri d\u0131\u015Flama listesinde \u2714");
        else detail = T(L"Oyun/Kozmos klas\u00F6rlerini d\u0131\u015Flamalara ekleyerek y\u00FCkleme tak\u0131lmalar\u0131n\u0131 azalt");
        break;
    default: break;
    }
}
static void DrawDiag(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    using namespace kz;
    const FontFamily* df = ui::DisplayFF();
    const FontFamily* bf = ui::BodyFF();
    const INT ds = ui::DisplayStyle();
    const INT bs = ui::BodyStyle();
    SolidBrush white(Color(255, 255, 255, 255)), muted(Color(212, 236, 234, 250)), faint(Color(182, 214, 210, 238));
    Font hintF(bf, std::max(9.4f, 9.8f * s), bs, UnitPoint);
    Font tF(df, 10.8f * s, ds, UnitPoint), dF(bf, std::max(9.4f, 9.8f * s), bs, UnitPoint);
    REAL w = right - cx;
    std::wstring head = S.diagBusy ? T(L"Kontrol ediliyor... (y\u00F6netici gereken i\u015Flemde Windows onay ister)")
                                   : T(L"\u00C7\u00F6kme ve tak\u0131lmalar\u0131n bilinen PC nedenleri. Oyun kapal\u0131yken kontrol et.");
    ui::Text(g, ui::Ellipsize(g, head, hintF, w - 230.0f * s), hintF, cx, cy + 6.0f * s, faint);
    std::wstring rl = T(L"YEN\u0130" L"DEN KONTROL ET");
    REAL rw = 210.0f * s;
    if (!S.diagBusy) ui::GhostBtn(g, HIT_KZ_DIAG_RECHECK, right - rw, cy - 4.0f * s, rw, 36.0f * s, rl, s);
    REAL y = cy + 40.0f * s;
    REAL rowH = std::min(62.0f * s, (bottom - y) / kzd::D__COUNT - 5.0f * s);
    if (rowH < 46.0f * s) rowH = 46.0f * s;
    ULONGLONG tick = GetTickCount64();
    for (int i = 0; i < kzd::D__COUNT; ++i) {
        REAL ry = y + i * (rowH + 6.0f * s);
        if (ry + rowH > bottom + 10.0f * s) break;
        SolidBrush bg(Color(120, 16, 12, 30));
        Pen bd(Color(34, 255, 255, 255), 1.0f * s);
        ui::FillRound(g, cx, ry, w, rowH, 9.0f * s, bg);
        ui::StrokeRound(g, cx, ry, w, rowH, 9.0f * s, bd);
        int st = S.diag.st[i];
        Color dc = st == kzd::ST_OK ? ui::kGreen : st == kzd::ST_WARN ? ui::kGold
                 : st == kzd::ST_BAD ? ui::kRed : st == kzd::ST_NA ? Color(140, 152, 160, 174)
                 : Color(static_cast<BYTE>(120 + 120 * (0.5 + 0.5 * sin(tick / 220.0))), 223, 170, 98);
        SolidBrush db(dc);
        REAL dr = 5.0f * s;
        g.FillEllipse(&db, cx + 18.0f * s, ry + rowH / 2 - dr, dr * 2, dr * 2);
        std::wstring title, detail;
        DiagText(i, title, detail);
        std::vector<std::pair<int, std::wstring>> btns;
        if (!S.diagBusy) DiagButtons(i, btns);
        // sagdan sola dugmeler
        REAL bx = cx + w - 14.0f * s, bh = 32.0f * s;
        Font bfBtn(df, 9.4f * s, ds, UnitPoint);
        for (int k = (int)btns.size() - 1; k >= 0; --k) {
            REAL bw = ui::TextW(g, btns[k].second, bfBtn) + 28.0f * s;
            bx -= bw;
            bool danger = (btns[k].first == kzd::OP_CACHE_CLEAR);
            ui::GhostBtn(g, HIT_KZ_DIAG_BTN + i * 4 + k, bx, ry + (rowH - bh) / 2, bw, bh, btns[k].second, s, danger);
            bx -= 8.0f * s;
        }
        REAL tx = cx + 44.0f * s, tw = std::max(120.0f * s, bx - tx - 10.0f * s);
        ui::Text(g, ui::Ellipsize(g, title, tF, tw), tF, tx, ry + rowH / 2 - 22.0f * s, white);
        ui::Text(g, ui::Ellipsize(g, detail, dF, tw), dF, tx, ry + rowH / 2 + 1.0f * s, st == kzd::ST_OK ? muted : (st == kzd::ST_WAIT || st == kzd::ST_NA ? faint : white));
    }
}
static void DiagClick(HWND hwnd, int item, int k) {
    using namespace kz;
    std::vector<std::pair<int, std::wstring>> btns;
    DiagButtons(item, btns);
    if (k < 0 || k >= (int)btns.size()) return;
    int c = btns[k].first;
    if (c == DC_OPEN_PF) ShellExecuteW(hwnd, L"open", (kzd::SysDir() + L"\\SystemPropertiesPerformance.exe").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    else if (c == DC_OPEN_HAGS) ShellExecuteW(hwnd, L"open", L"ms-settings:display-advancedgraphics", nullptr, nullptr, SW_SHOWNORMAL);
    else if (c == DC_OPEN_CACHE) {
        std::wstring d = S.p.base + L"\\cache-vodka";
        if (!IsDir(d)) d = S.p.base;
        ShellExecuteW(hwnd, L"open", d.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    } else if (c == DC_CLEAR_ARM) {
        S.clearArmUntil = GetTickCount64() + 5000;
        ShowToast(T(L"T\u00FCm shader \u00F6nbelle\u011Fi silinecek (kay\u0131tlar korunur). Onaylamak i\u00E7in tekrar t\u0131kla."));
    } else {
        S.clearArmUntil = 0;
        StartDiag(hwnd, c);
    }
}
static void OnDiagDone(const kzd::Result& r) {
    using namespace kz;
    S.diag = r;
    S.diagBusy = false;
    if (r.op == kzd::OP_CHECK) return;
    if (r.opResult == 3) { ShowToast(T(L"Oyun a\u00E7\u0131kken yap\u0131lamaz")); return; }
    if (r.opResult == 2) { ShowToast(T(L"Y\u00F6netici onay\u0131 verilmedi")); return; }
    if (r.opResult == 1) { ShowToast(T(L"\u0130\u015Flem ba\u015F" L"ar\u0131s\u0131z oldu")); return; }
    wchar_t b[200] = {};
    switch (r.op) {
    case kzd::OP_PAGEFILE_AUTO: ShowToast(T(L"Sanal bellek Windows y\u00F6netimine al\u0131nd\u0131 \u2714 (yeniden ba\u015Flat\u0131nca ge\u00E7" L"erli)")); break;
    case kzd::OP_PAGEFILE_32G: ShowToast(T(L"Ak\u0131ll\u0131 SSD Sanal Bellek RAM'ine g\u00F6re ayarland\u0131 \u2714 (yeniden ba\u015Flatma sonras\u0131 tam etkin)")); break;
    case kzd::OP_DEFENDER_EXCL: ShowToast(T(L"Oyun ve Kozmos klas\u00F6rleri Defender d\u0131\u015Flamalar\u0131na eklendi \u2714")); break;
    case kzd::OP_PRELAUNCH_FIX: ShowToast(T(L"Ak\u0131ll\u0131 Bellek Optimizasyonu + Defender d\u0131\u015Flamas\u0131 uyguland\u0131 \u2714")); break;
    case kzd::OP_HAGS_ON: ShowToast(T(L"HAGS a\u00E7\u0131ld\u0131 \u2714 (yeniden ba\u015Flat\u0131nca ge\u00E7" L"erli)")); break;
    case kzd::OP_GPU_PREF: ShowToast(T(L"Oyun y\u00FCksek performansl\u0131 karta atand\u0131 \u2714")); break;
    case kzd::OP_NVPROF: ShowToast(T(L"NVIDIA shader heap profili ayarland\u0131 \u2714")); break;
    case kzd::OP_CACHE_REPAIR:
        swprintf(b, 200, T(L"\u00D6nbellek onar\u0131ld\u0131: %llu bozuk dosya kald\u0131r\u0131ld\u0131"), r.opCount);
        ShowToast(b);
        break;
    case kzd::OP_CACHE_CLEAR:
        swprintf(b, 200, T(L"Shader \u00F6nbelle\u011Fi temizlendi (%llu dosya). \u0130lk a\u00E7\u0131l\u0131\u015F uzun s\u00FCrebilir."), r.opCount);
        ShowToast(b);
        break;
    default: break;
    }
}
static void DrawSystemTab(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    using namespace kz;
    {
        // ust sag: Puan & Oneri | PC Tanilama
        Font pf(ui::DisplayFF(), 9.0f * s, ui::DisplayStyle(), UnitPoint);
        const wchar_t* lbl[2] = {L"Puan & \u00D6neri", L"PC Tan\u0131lama"};
        REAL pw = 148.0f * s, ph = 32.0f * s, py = cy - 42.0f * s, gap = 8.0f * s;
        StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
        for (int i = 0; i < 2; ++i) {
            REAL x = right - (2 - i) * pw - (1 - i) * gap;
            bool on = (S.sysView == i), hv = g_hoverId == HIT_KZ_SYS_VIEW + i;
            if (on) {
                const ui::AccentTheme& th = ui::Theme();
                SolidBrush b(th.top);
                Pen bp(th.rim, 1.0f);
                ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
                ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, bp);
                SolidBrush dt(Color(255, 255, 255, 255));
                g.DrawString(T(lbl[i]), -1, &pf, RectF(x, py, pw, ph), &sfC, &dt);
            } else {
                SolidBrush b(hv ? ui::kSurfaceHi : ui::kSurface);
                Pen pn(ui::kBorder, 1.0f);
                ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
                ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, pn);
                SolidBrush wb(ui::kSub);
                g.DrawString(T(lbl[i]), -1, &pf, RectF(x, py, pw, ph), &sfC, &wb);
            }
            g_hitZones.push_back({HIT_KZ_SYS_VIEW + i, RectF(x, py, pw, ph)});
        }
    }
    if (S.sysView == 1) { DrawDiag(g, cx, cy, right, bottom, s); return; }
    const kzsc::Rec& rc = S.rec;
    const FontFamily* hf = ui::DisplayFF();
    const FontFamily* sf = ui::BodyFF();
    const INT ds = ui::DisplayStyle();
    const INT bs = ui::BodyStyle();
    SolidBrush white(ui::kText), muted(ui::kSub), faint(ui::kDim), cyanBr(ui::kGold);
    // sol: puan
    REAL lw = std::min(520.0f * s, (right - cx) * 0.44f);
    Font big(hf, 46.0f * s, ds, UnitPoint), of100(sf, 15.0f * s, bs, UnitPoint);
    std::wstring sc = std::to_wstring(rc.total);
    ui::Eyebrow(g, T(L"S\u0130STEM PUANI"), cx, cy, s, false);
    ui::Text(g, sc, big, cx - 2.0f * s, cy + 20.0f * s, white);
    REAL bw = ui::TextW(g, sc, big);
    ui::Text(g, L"/100", of100, cx + bw + 6.0f * s, cy + 56.0f * s, muted);
    // dort kademeli cubuk
    REAL barY = cy + 114.0f * s, segGap = 8.0f * s, segW = (lw - 3 * segGap) / 4, segH = 6.0f * s;
    Font fSmall(sf, std::max(9.6f, 10.0f * s), bs, UnitPoint);
    for (int i = 0; i < 4; ++i) {
        REAL x = cx + i * (segW + segGap);
        if (i <= rc.tier) {
            SolidBrush b(ui::kGold);
            ui::FillRound(g, x, barY, segW, segH, 3.0f * s, b);
        } else {
            SolidBrush b(Color(255, 32, 36, 46));
            ui::FillRound(g, x, barY, segW, segH, 3.0f * s, b);
        }
        std::wstring ln = T(kLevelNames[i]);
        ui::Text(g, ln, fSmall, x + (segW - ui::TextW(g, ln, fSmall)) / 2, barY + 12.0f * s, i == rc.tier ? white : faint);
    }
    // parca parca
    REAL ry = barY + 50.0f * s;
    Font lab(hf, 11.8f * s, ds, UnitPoint), val(sf, std::max(10.2f, 10.8f * s), bs, UnitPoint);
    struct Part { const wchar_t* name; std::wstring info; int pts, max; };
    wchar_t thr[96] = {};
    swprintf(thr, 96, T(L"%d i\u015F par\u00E7" L"ac\u0131\u011F\u0131"), S.hw.threads);
    std::wstring cpuInfo = (S.hw.cpuName.empty() ? std::wstring() : S.hw.cpuName + L"  \u2022  ") + thr;
    std::wstring gpuInfo = S.hw.gpuName + L"  \u2022  " + std::to_wstring((S.hw.vramMB + 512) / 1024) + L" GB";
    std::wstring ramInfo = std::to_wstring((S.hw.ramMB + 512) / 1024) + L" GB";
    const Part parts[3] = {{L"\u0130\u015Flemci", cpuInfo, rc.cpu, 45}, {L"Ekran Kart\u0131", gpuInfo, rc.gpu, 40}, {L"Bellek (RAM)", ramInfo, rc.ram, 15}};
    for (const Part& p : parts) {
        std::wstring nm = T(p.name);
        ui::Text(g, nm, lab, cx, ry, white);
        std::wstring pts = std::to_wstring(p.pts) + L" / " + std::to_wstring(p.max);
        ui::Text(g, pts, lab, cx + lw - ui::TextW(g, pts, lab), ry, white);
        ui::Text(g, ui::Ellipsize(g, p.info, val, lw), val, cx, ry + 22.0f * s, muted);
        SolidBrush tb(Color(30, 255, 255, 255));
        ui::FillRound(g, cx, ry + 44.0f * s, lw, 5.0f * s, 2.5f * s, tb);
        std::unique_ptr<LinearGradientBrush> fb(ui::Vice(cx, cx + lw));
        ui::FillRound(g, cx, ry + 44.0f * s, std::max(5.0f * s, lw * p.pts / p.max), 5.0f * s, 2.5f * s, *fb);
        ry += 68.0f * s;
    }

    // sag: onerilen ayarlar + seviye secimi
    REAL rx = cx + lw + 46.0f * s, rw = right - rx;
    if (rw < 300.0f * s) return;
    ui::Eyebrow(g, T(L"\u00D6NER\u0130LEN AYARLAR"), rx, cy, s);
    int lv = std::max(0, std::min(3, S.sysLevel));
    int md = std::max(0, std::min(1, S.sysMode));
    kzsc::SimResult sim = kzsc::Simulate(S.hw, md, lv, SelVal(R_RES));
    REAL boxY = cy + 30.0f * s;
    REAL rowH = 39.0f * s;
    SolidBrush boxBg(Color(18, 255, 255, 255));
    Pen boxBd(Color(34, 255, 255, 255), 1.0f * s);
    ui::FillRound(g, rx, boxY, rw, rowH * 5 + 16.0f * s, 6.0f * s, boxBg);
    ui::StrokeRound(g, rx, boxY, rw, rowH * 5 + 16.0f * s, 6.0f * s, boxBd);
    int fgm = kzsc::FgMult(sim.fg);
    std::wstring fgv;
    if (fgm <= 1) {
        wchar_t ob[64] = {};
        swprintf(ob, 64, T(L"Kapal\u0131 (saf ~%d FPS)"), sim.estOutFps);
        fgv = ob;
    } else {
        wchar_t ob[64] = {};
        swprintf(ob, 64, T(L"%dX (\u00E7\u0131k\u0131\u015F ~%d FPS)"), fgm, sim.estOutFps);
        fgv = ob;
    }
    std::wstring upv = std::string(sim.upscaler) == "dlss" ? L"DLSS" : (std::string(sim.upscaler) == "xess" ? L"XeSS" : L"FSR");
    std::string umStr = sim.upMode ? sim.upMode : "quality";
    const wchar_t* umLbl = (umStr == "native") ? L"Yerel (DLAA)" : (umStr == "balanced") ? L"Dengeli" : (umStr == "performance") ? L"Performans" : L"Kalite";
    upv += L"  \u2022  " + std::wstring(T(umLbl));
    std::string tdStr = sim.texDetail ? sim.texDetail : "full";
    std::wstring texv = T(tdStr == "2 levels down" ? L"2 Seviye D\u00FC\u015F\u00FCk" : tdStr == "1 level down" ? L"1 Seviye D\u00FC\u015F\u00FCk" : L"Tam");
    struct KV { const wchar_t* k; std::wstring v; };
    const KV kv[5] = {{L"Kalite Paketi", std::wstring(T(kLevelNames[lv]))},
                      {L"Temel FPS S\u0131n\u0131r\u0131", std::to_wstring(sim.targetFps) + L" FPS"},
                      {L"Kare Olu\u015Fturma", fgv},
                      {L"\u00D6l\u00E7" L"ekleyici", upv},
                      {L"Doku Detay\u0131", texv}};
    Font kf(sf, 11.8f * s, bs, UnitPoint), vf(hf, 11.8f * s, ds, UnitPoint);
    for (int i = 0; i < 5; ++i) {
        REAL y = boxY + 8.0f * s + i * rowH;
        if (i > 0) { SolidBrush ln(Color(20, 255, 255, 255)); g.FillRectangle(&ln, rx + 18.0f * s, y, rw - 36.0f * s, 1.0f * s); }
        ui::Text(g, T(kv[i].k), kf, rx + 20.0f * s, y + (rowH - kf.GetHeight(&g)) / 2, muted);
        std::wstring v = ui::Ellipsize(g, kv[i].v, vf, rw * 0.6f);
        REAL star = (i == 0 && lv == rc.tier) ? 22.0f * s : 0.0f;
        ui::Text(g, v, vf, rx + rw - 20.0f * s - star - ui::TextW(g, v, vf), y + (rowH - vf.GetHeight(&g)) / 2, white);
        if (star > 0) { SolidBrush sb(Color(255, 255, 209, 102)); ui::StarIcon(g, rx + rw - 20.0f * s - 7.0f * s, y + rowH / 2, 7.0f * s, sb); }
    }

    REAL my = boxY + rowH * 5 + 22.0f * s;
    ui::Eyebrow(g, T(L"AKICILIK MODU"), rx, my, s, false);
    REAL mpy = my + 18.0f * s, mw = (rw - 10.0f * s) / 2, mh = 36.0f * s;
    Font pf(hf, 10.2f * s, ds, UnitPoint);
    StringFormat sfCSys; sfCSys.SetAlignment(StringAlignmentCenter); sfCSys.SetLineAlignment(StringAlignmentCenter);
    const wchar_t* fluidLbl = (S.hw.monHz >= 165) ? L"Ak\u0131c\u0131l\u0131k (120\u2013180 Hz)"
                            : (S.hw.monHz >= 100) ? L"Ak\u0131c\u0131l\u0131k (120 Hz)"
                                                  : L"Ak\u0131c\u0131l\u0131k";
    const wchar_t* modeLabels[2] = {L"Kalite", fluidLbl};
    for (int i = 0; i < 2; ++i) {
        REAL x = rx + i * (mw + 10.0f * s);
        bool on = i == md, hv = g_hoverId == HIT_KZ_SYS_MODE + i;
        if (on) {
            const ui::AccentTheme& th = ui::Theme();
            SolidBrush b(th.top);
            Pen bp(th.rim, 1.0f);
            ui::FillRound(g, x, mpy, mw, mh, 6.0f * s, b);
            ui::StrokeRound(g, x, mpy, mw, mh, 6.0f * s, bp);
            SolidBrush dt(Color(255, 255, 255, 255));
            g.DrawString(T(modeLabels[i]), -1, &pf, RectF(x, mpy, mw, mh), &sfCSys, &dt);
        } else {
            SolidBrush b(hv ? ui::kSurfaceHi : ui::kSurface);
            Pen pn(ui::kBorder, 1.0f);
            ui::FillRound(g, x, mpy, mw, mh, 6.0f * s, b);
            ui::StrokeRound(g, x, mpy, mw, mh, 6.0f * s, pn);
            g.DrawString(T(modeLabels[i]), -1, &pf, RectF(x, mpy, mw, mh), &sfCSys, &muted);
        }
        g_hitZones.push_back({HIT_KZ_SYS_MODE + i, RectF(x, mpy, mw, mh)});
    }
    std::wstring simLine = kzsc::SimulationNote(S.hw, md, lv, SelVal(R_RES));
    ui::Text(g, ui::Ellipsize(g, simLine, fSmall, rw), fSmall, rx, mpy + mh + 6.0f * s, cyanBr);

    REAL ly = mpy + mh + 28.0f * s;
    ui::Eyebrow(g, T(L"SEV\u0130YE"), rx, ly, s, false);
    REAL py = ly + 18.0f * s, pg = 8.0f * s, pw = (rw - 3 * pg) / 4, ph = 36.0f * s;
    for (int i = 0; i < 4; ++i) {
        REAL x = rx + i * (pw + pg);
        bool on = i == lv, hv = g_hoverId == HIT_KZ_SYS_LEVEL + i;
        if (on) {
            const ui::AccentTheme& th = ui::Theme();
            SolidBrush b(th.top);
            Pen bp(th.rim, 1.0f);
            ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
            ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, bp);
            SolidBrush dt(Color(255, 255, 255, 255));
            g.DrawString(T(kLevelNames[i]), -1, &pf, RectF(x, py, pw, ph), &sfCSys, &dt);
        } else {
            SolidBrush b(hv ? ui::kSurfaceHi : ui::kSurface);
            Pen pn(ui::kBorder, 1.0f);
            ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
            ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, pn);
            g.DrawString(T(kLevelNames[i]), -1, &pf, RectF(x, py, pw, ph), &sfCSys, &muted);
        }
        g_hitZones.push_back({HIT_KZ_SYS_LEVEL + i, RectF(x, py, pw, ph)});
    }
    REAL ay = py + ph + 14.0f * s;
    std::wstring al = T(L"Bu Ayarlar\u0131 Uygula");
    REAL aw = std::max(210.0f * s, ui::TextW(g, al, pf) + 48.0f * s);
    if (ay + 42.0f * s <= bottom + 8.0f * s) ui::PrimaryBtn(g, HIT_KZ_SYS_APPLY, rx, ay, std::min(aw, rw), 42.0f * s, al, s);
    REAL ny = ry + 4.0f * s;
    if (ny + 56.0f * s <= bottom + 8.0f * s) {
        wchar_t simNote[320] = {};
        swprintf(simNote, 320, T(L"Tahmini VRAM: ~%.1f GB / %.0f GB  \u2022  Darbo\u011Faz: %ls  \u2022  Ekran: %dx%d @ %d Hz\r\nKalite: y\u00FCksek tavan + 2X (temiz g\u00F6r\u00FCnt\u00FC)  \u2022  Ak\u0131c\u0131l\u0131k: serbest tavan + 3X/4X (120\u2013180 Hz)."),
                 static_cast<double>(sim.estVramMB) / 1024.0, static_cast<double>(S.hw.vramMB) / 1024.0,
                 W(sim.bottleneck).c_str(), S.hw.monW, S.hw.monH, S.hw.monHz);
        g.DrawString(simNote, -1, &val, RectF(cx, ny, lw, 68.0f * s), nullptr, &faint);
    }
}

static void DrawSupportTab(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    const FontFamily* df = ui::DisplayFF();
    const FontFamily* bf = ui::BodyFF();
    const INT ds = ui::DisplayStyle();
    const INT bs = ui::BodyStyle();
    SolidBrush white(ui::kText);
    SolidBrush bodyBr(ui::kSub);
    SolidBrush mutedBr(ui::kDim);
    SolidBrush goldBr(ui::kGold);
    Font bodyF(bf, std::max(9.0f, 9.4f * s), bs, UnitPoint);
    Font eyeF(df, std::max(7.8f, 8.2f * s), ds, UnitPoint);
    Font urlF(df, 9.2f * s, ds, UnitPoint);

    REAL totalW = right - cx;
    REAL gap = 14.0f * s;
    REAL colW = (totalW - gap) * 0.5f;
    REAL topH = std::min(194.0f * s, (bottom - cy - gap * 2.0f) * 0.42f);
    REAL midH = std::min(172.0f * s, (bottom - cy - topH - gap * 2.0f) * 0.68f);
    REAL botY = cy + topH + gap + midH + gap;
    REAL botH = std::max(64.0f * s, bottom - botY);

    auto drawCard = [&](REAL x, REAL y, REAL w, REAL h, const wchar_t* title, const wchar_t* body) {
        ui::GlassCard(g, x, y, w, h, 9.0f * s);
        ui::Text(g, T(title), eyeF, x + 20.0f * s, y + 14.0f * s, goldBr);
        g.DrawString(T(body), -1, &bodyF, RectF(x + 20.0f * s, y + 36.0f * s, w - 40.0f * s, h - 46.0f * s), nullptr, &bodyBr);
    };

    drawCard(cx, cy, colW, topH, L"TOPLULUK V\u0130ZYONU",
             L"Kozmos; GTA VI'y\u0131 PC'de y\u00FCksek ak\u0131c\u0131l\u0131k, \u00F6zel optimizasyonlar, Co-op / Multiplayer, Kozmos Men\u00FC (F4), F10 canl\u0131 ayarlar, Polis Modu (T / Y), T\u00FCrk\u00E7e aray\u00FCz, altyaz\u0131 ve dublajla en iyi deneyime ula\u015Ft\u0131rmak i\u00E7in geli\u015Ftirilen ba\u011F\u0131ms\u0131z bir projedir.");

    drawCard(cx + colW + gap, cy, colW, topH, L"T\u00DCRK\u00C7E DUBLAJ VE MAL\u0130YET",
             L"Projedeki en b\u00FCy\u00FCk emek ve b\u00FCt\u00E7e kalemi tam T\u00FCrk\u00E7e dublajd\u0131r. Do\u011Fal karakter seslendirmeleri, sahne bazl\u0131 zamanlama senkronu ve ses \u00FCretim servisleri y\u00FCksek maliyet gerektirir. T\u00FCm hik\u00E2yeyi tamamlamak topluluk deste\u011Fiyle m\u00FCmk\u00FCn olur.");

    // Orta genis kart: Discord + GitHub eylemleri
    REAL my = cy + topH + gap;
    ui::GlassCard(g, cx, my, totalW, midH, 9.0f * s);
    ui::Text(g, T(L"DESTEK, G\u00DCNCELLEME VE KAYNAK"), eyeF, cx + 20.0f * s, my + 14.0f * s, goldBr);
    g.DrawString(T(L"G\u00F6n\u00FCll\u00FC destek, g\u00FCncel s\u00FCr\u00FCm duyurular\u0131 ve hata bildirimleri i\u00E7in Discord sunucumuza kat\u0131labilir; a\u00E7\u0131k g\u00FCncelleme s\u00FCr\u00FCmlerine GitHub \u00FCzerinden ula\u015Fabilirsin."),
                 -1, &bodyF, RectF(cx + 20.0f * s, my + 38.0f * s, totalW - 40.0f * s, 54.0f * s), nullptr, &bodyBr);
    REAL btnY = my + midH - 52.0f * s;
    ui::DiscordBtn(g, HIT_BTN_DISCORD, cx + 20.0f * s, btnY, 210.0f * s, 36.0f * s, T(L"Discord Sunucusu"), s);
    REAL gx = cx + 20.0f * s + 222.0f * s;
    REAL gw = 200.0f * s;
    float ghv = g_animUi.GetHover(HIT_BTN_GITHUB);
    Color gBgC(255, static_cast<BYTE>(24 + 10 * ghv), static_cast<BYTE>(27 + 11 * ghv), static_cast<BYTE>(34 + 15 * ghv));
    Color gBdC(255, static_cast<BYTE>(43 + 23 * ghv), static_cast<BYTE>(48 + 24 * ghv), static_cast<BYTE>(61 + 30 * ghv));
    SolidBrush gb(gBgC); Pen gp(gBdC, 1.0f);
    ui::FillRound(g, gx, btnY, gw, 36.0f * s, 7.0f * s, gb);
    ui::StrokeRound(g, gx, btnY, gw, 36.0f * s, 7.0f * s, gp);
    ui::GitHubIcon(g, gx + 24.0f * s, btnY + 18.0f * s, 8.2f * s, Color(255, 220, 224, 234), gBgC);
    StringFormat sfL; sfL.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(T(L"GitHub Deposu"), -1, &urlF, RectF(gx + 42.0f * s, btnY, gw - 50.0f * s, 36.0f * s), &sfL, &white);
    g_hitZones.push_back({HIT_BTN_GITHUB, RectF(gx, btnY, gw, 36.0f * s)});

    REAL ux = gx + gw + 18.0f * s;
    if (cx + totalW - ux > 160.0f * s) {
        g.DrawString(L"discord.gg/xC7tJPDtSa\r\ngithub.com/kozmoslauncher-max", -1, &bodyF,
                     RectF(ux, btnY - 2.0f * s, cx + totalW - ux - 16.0f * s, 42.0f * s), nullptr, &mutedBr);
    }

    // Alt acik kaynak bildirimi
    ui::GlassCard(g, cx, botY, totalW, botH, 9.0f * s);
    ui::Text(g, T(L"A\u00C7IK KAYNAK & ATIFLAR"), eyeF, cx + 20.0f * s, botY + 12.0f * s, goldBr);
    g.DrawString(T(L"Altyap\u0131 & At\u0131flar: VODKA 0.9.2 (GPL-3.0) \u2022 Florinida FR \u2022 Kerosene (MIT) \u2022 VIbrant FR \u2022 Homestead (Seven) \u2022 ViceHook (MIT) \u2022 SDL3 (zlib) \u2022 miniz (MIT). T\u00FCrk\u00E7e dublaj, aray\u00FCz, optimizasyon ve polis geni\u015Fletmeleri: Kozmos."),
                 -1, &bodyF, RectF(cx + 20.0f * s, botY + 32.0f * s, totalW - 40.0f * s, botH - 38.0f * s), nullptr, &bodyBr);
}

static void DrawModsCatalog(Graphics& g, REAL px, REAL py, REAL pw, REAL ph, REAL s) {
    using namespace kz;
    const FontFamily* df = ui::DisplayFF();
    const FontFamily* bf = ui::BodyFF();
    const INT ds = ui::DisplayStyle();
    const INT bs = ui::BodyStyle();
    Font titleF(df, 24.0f * s, ds, UnitPoint);
    Font subF(bf, std::max(10.0f, 10.4f * s), bs, UnitPoint);
    Font catF(df, std::max(9.2f, 9.6f * s), ds, UnitPoint);
    Font cardF(df, 11.4f * s, ds, UnitPoint);
    Font cardSubF(bf, std::max(9.6f, 10.0f * s), bs, UnitPoint);
    Font detTitleF(df, 17.0f * s, ds, UnitPoint);
    Font btnF(df, 10.4f * s, ds, UnitPoint);
    SolidBrush whiteBr(ui::kText);
    SolidBrush mutedBr(ui::kSub);
    SolidBrush dimBr(Color(255, 146, 155, 172));
    SolidBrush goldBr(ui::kGold);
    SolidBrush greenBr(Color(255, 110, 231, 168));
    SolidBrush aboutBr(Color(255, 206, 213, 224));
    StringFormat sfC; sfC.SetAlignment(StringAlignmentCenter); sfC.SetLineAlignment(StringAlignmentCenter);
    StringFormat sfL; sfL.SetLineAlignment(StringAlignmentCenter); sfL.SetFormatFlags(StringFormatFlagsNoWrap); sfL.SetTrimming(StringTrimmingEllipsisCharacter);

    // Header
    ui::Text(g, T(L"Modlar"), titleF, px, py - 2.0f * s, whiteBr);
    ui::Text(g, T(L"Oyun i\u00E7i ara\u00E7lar, polis modu, ara\u00E7 paketleri ve eklentiler  \u2022  Canl\u0131 kontrol: F3"), subF, px, py + 28.0f * s, mutedBr);

    // Top-right action buttons
    auto miniBtn = [&](int id, REAL x, REAL y, REAL w, REAL h, const wchar_t* lbl) {
        float hv = g_animUi.GetHover(id);
        SolidBrush bg(Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(34 + 15 * hv)));
        Pen bd(Color(255, static_cast<BYTE>(43 + 22 * hv), static_cast<BYTE>(48 + 23 * hv), static_cast<BYTE>(61 + 28 * hv)), 1.0f);
        ui::FillRound(g, x, y, w, h, 7.0f * s, bg);
        ui::StrokeRound(g, x, y, w, h, 7.0f * s, bd);
        g.DrawString(T(lbl), -1, &btnF, RectF(x, y, w, h), &sfC, &whiteBr);
        g_hitZones.push_back({id, RectF(x, y, w, h)});
    };
    REAL bx = px + pw;
    bx -= 118.0f * s; miniBtn(HIT_MOD_FOLDER_BTN, bx, py + 4.0f * s, 118.0f * s, 32.0f * s, L"Mod Klas\u00F6r\u00FC");
    bx -= 86.0f * s + 8.0f * s; miniBtn(HIT_MOD_REFRESH_BTN, bx, py + 4.0f * s, 86.0f * s, 32.0f * s, L"Yenile");
    bx -= 108.0f * s + 8.0f * s; miniBtn(HIT_MOD_ADD_BTN, bx, py + 4.0f * s, 108.0f * s, 32.0f * s, L"+ Mod Ekle");

    REAL bodyY = py + 58.0f * s;
    REAL bodyH = std::max(160.0f * s, ph - 58.0f * s);
    REAL detW = std::min(332.0f * s, pw * 0.35f);
    REAL gridW = pw - detW - 16.0f * s;

    // Build toggleable mod list
    struct ModMeta { int slot; const ModItem* m; int cat; Color cTop; Color cBot; int iconKind; const wchar_t* title; const wchar_t* sub; const wchar_t* keys; const wchar_t* desc; };
    bool polDllOn = Exists(S.p.base + L"\\mods\\Florinida FR.dll") && (ReadModToggleIni(S.p.base, L"police", 0) != 0);
    std::vector<ModMeta> items;
    int slotIdx = 0;
    for (const auto& m : S.mods) {
        if (m.locked) continue;
        ModMeta mm{slotIdx++, &m, 4, Color(255, 46, 142, 168), Color(255, 30, 102, 124), 8, L"", L"", L"", L""};
        if (!_wcsicmp(m.name.c_str(), L"@TurkishDub")) {
            mm.cat = 0; mm.cTop = Color(255, 240, 134, 38); mm.cBot = Color(255, 192, 86, 20); mm.iconKind = 9;
            mm.title = L"T\u00FCrk\u00E7e Dublaj";
            mm.sub = m.on ? L"Aktif  \u2022  Varsay\u0131lan A\u00E7\u0131k" : L"Kapal\u0131 (Orijinal Ses)";
            mm.keys = L"Yeniden ba\u015Flat\u0131nca uygulan\u0131r  \u2022  \u0130ste\u011Fe ba\u011Fl\u0131";
            mm.desc = L"Kozmos'un haz\u0131rlad\u0131\u011F\u0131 T\u00FCrk\u00E7e karakter seslendirmeleri. Varsay\u0131lan olarak a\u00E7\u0131kt\u0131r; kapat\u0131ld\u0131\u011F\u0131nda oyun orijinal seslendirmeye d\u00F6ner. Polis Modu ve ara\u00E7lar etkilenmez.";
        } else if (!_wcsicmp(m.name.c_str(), L"@TurkishSub")) {
            mm.cat = 0; mm.cTop = Color(255, 34, 178, 126); mm.cBot = Color(255, 20, 128, 92); mm.iconKind = 10;
            mm.title = L"T\u00FCrk\u00E7e Altyaz\u0131 & Metin";
            mm.sub = m.on ? L"Aktif  \u2022  Varsay\u0131lan A\u00E7\u0131k" : L"Kapal\u0131 (Orijinal Metin)";
            mm.keys = L"Yeniden ba\u015Flat\u0131nca uygulan\u0131r  \u2022  \u0130ste\u011Fe ba\u011Fl\u0131";
            mm.desc = L"Oyun i\u00E7i altyaz\u0131lar, g\u00F6rev metinleri ve aray\u00FCz \u00E7evirileri. Varsay\u0131lan olarak a\u00E7\u0131kt\u0131r; kapat\u0131ld\u0131\u011F\u0131nda oyun kendi orijinal dil metinlerine d\u00F6ner.";
        } else if (!_wcsicmp(m.name.c_str(), L"Florinida FR")) {
            mm.cat = 1; mm.cTop = Color(255, 52, 108, 240); mm.cBot = Color(255, 32, 72, 194); mm.iconKind = 0;
            mm.title = L"Polis Modu (Kozmos TR)";
            mm.sub = m.on ? L"Aktif  \u2022  Telsiz [T] / Tablet [Y]" : L"Kapal\u0131";
            mm.keys = L"[T] Telsiz   [Y] Tablet & Garaj   [9] Radar   [0] Etkile\u015Fim";
            mm.desc = L"Florinida FR tabanl\u0131 Kozmos T\u00FCrk\u00E7e s\u00FCr\u00FCm\u00FC: T\u00FCrk\u00E7e telsizli devriye, trafik \u00E7evirme, kelep\u00E7e & nakil, otomatik duba barikat\u0131, alkolmetre, \u00E7ekici/ambulans, odak etkile\u015Fimleri ve MDT mahkeme sistemi.";
        } else if (!_wcsicmp(m.name.c_str(), L"@VehiclesMod")) {
            mm.cat = 2; mm.cTop = Color(255, 218, 110, 34); mm.cBot = Color(255, 166, 72, 18); mm.iconKind = 3;
            mm.title = L"Ara\u00E7 Modu (Sivil Ara\u00E7lar)";
            mm.sub = m.on ? L"Tam Paket (8 ara\u00E7 aktif)" : (polDllOn ? L"Kapal\u0131  \u2022  Polis/Taksi Aktif" : L"Kapal\u0131 (Vanilya)");
            mm.keys = L"Yeniden ba\u015Flat\u0131nca aktif olur  \u2022  RPF Profili";
            mm.desc = m.on
                ? L"Tam paket A\u00C7IK: Ford Focus Polis, Fiat Egea Taksi v5 ve 6 sivil ara\u00E7 (Passat, Megane IV, BMW G20, Leon FR, Golf R, Civic EK9) + T\u00FCrk plakalar\u0131 aktif."
                : (polDllOn
                    ? L"Sivil ara\u00E7lar KAPALI (police_only): Yaln\u0131zca Ford Focus Polis ve Fiat Egea Taksi v5 + T\u00FCrk plakalar\u0131 aktif kal\u0131r; 6 sivil ara\u00E7 orijinal vanilya halindedir."
                    : L"Ara\u00E7 Modu ve Polis Modu kapal\u0131: t\u00FCm ara\u00E7lar orijinal vanilya halinde \u00E7al\u0131\u015F\u0131r.");
        } else if (!_wcsicmp(m.name.c_str(), L"KozmosMenu")) {
            mm.cat = 2; mm.cTop = Color(255, 56, 118, 242); mm.cBot = Color(255, 34, 78, 198); mm.iconKind = 4;
            mm.title = L"Kozmos Men\u00FC (F4)";
            mm.sub = m.on ? L"Aktif  \u2022  [F4] Mod Men\u00FCs\u00FC" : L"Kapal\u0131";
            mm.keys = L"[F4] Men\u00FC   [V] 1. \u015Eah\u0131s Kamera";
            mm.desc = L"Kerosene (MIT) tabanl\u0131 T\u00FCrk\u00E7e mod men\u00FCs\u00FC: Ara\u00E7 \u00E7a\u011F\u0131rma (profil duyarl\u0131 etiketler), hava/zaman, \u0131\u015F\u0131nlanma, karakter d\u00FCzenleme ve geli\u015Fmi\u015F 1. \u015Fah\u0131s kamera modu.";
        } else if (!_wcsicmp(m.name.c_str(), L"KozmosKeys")) {
            mm.cat = 2; mm.cTop = Color(255, 32, 166, 126); mm.cBot = Color(255, 20, 122, 92); mm.iconKind = 5;
            mm.title = L"Kozmos Tu\u015Flar & Panel";
            mm.sub = m.on ? L"Aktif  \u2022  [F3] Canl\u0131 Anahtar" : L"Kapal\u0131";
            mm.keys = L"[F3] Mod Paneli   [1/2/3] Sinyal / D\u00F6rtl\u00FC";
            mm.desc = L"Oyun i\u00E7inde modlar\u0131 canl\u0131 a\u00E7\u0131p kapatan F3 y\u00F6netim paneli ile sol/sa\u011F/d\u00F6rtl\u00FC ara\u00E7 sinyalleri.";
        } else if (!_wcsicmp(m.name.c_str(), L"KozmosSpotify")) {
            mm.cat = 3; mm.cTop = Color(255, 34, 178, 96); mm.cBot = Color(255, 22, 130, 68); mm.iconKind = 6;
            mm.title = L"Kozmos M\u00FCzik (Spotify)";
            mm.sub = m.on ? L"Aktif  \u2022  [Home] M\u00FCzik Paneli" : L"Kapal\u0131";
            mm.keys = L"[Home] Oynat\u0131c\u0131 & Telefon \u0130konu";
            mm.desc = L"Oyun i\u00E7i m\u00FCzik kontrol\u00FC, par\u00E7a ge\u00E7i\u015Fi ve minimal oynat\u0131c\u0131 aray\u00FCz\u00FC.";
        } else if (!_wcsicmp(m.name.c_str(), L"KozmosCoop")) {
            mm.cat = 3; mm.cTop = Color(255, 76, 98, 238); mm.cBot = Color(255, 48, 66, 192); mm.iconKind = 7;
            mm.title = L"Kozmos Co-op (Beta)";
            mm.sub = m.on ? L"Aktif  \u2022  [F2] \u00C7ok Oyunculu" : L"Kapal\u0131";
            mm.keys = L"[F2] Oturum Paneli";
            mm.desc = L"A\u00E7\u0131k kaynak \u00E7ok oyunculu eklentisi (Beta): Arkada\u015Flar\u0131nla ayn\u0131 d\u00FCnyada serbest dola\u015F\u0131m i\u00E7in.";
        } else if (!_wcsicmp(m.name.c_str(), L"VIbrantFR")) {
            mm.cat = 1; mm.cTop = Color(255, 224, 76, 92); mm.cBot = Color(255, 174, 46, 62); mm.iconKind = 1;
            mm.title = L"VIbrant FR (\u00C7akar I\u015F\u0131klar\u0131)";
            mm.sub = m.on ? L"Aktif  \u2022  Yans\u0131mal\u0131 \u00E7akar" : L"Kapal\u0131";
            mm.keys = L"[F2] Desen de\u011Fi\u015Ftir (Ayd\u0131nlatma)";
            mm.desc = L"Orijinal VIbrant FR eklentisi: Polis ara\u00E7lar\u0131 i\u00E7in geli\u015Fmi\u015F tavan \u00E7akar\u0131 ve \u00E7evre yans\u0131ma \u0131\u015F\u0131\u011F\u0131.";
        } else if (!_wcsicmp(m.name.c_str(), L"homestead")) {
            mm.cat = 1; mm.cTop = Color(255, 224, 118, 40); mm.cBot = Color(255, 174, 78, 20); mm.iconKind = 2;
            mm.title = L"Homestead (Ev & Mobilya)";
            mm.sub = m.on ? L"Aktif  \u2022  Telefon uygulamas\u0131" : L"Kapal\u0131";
            mm.keys = L"Oyun i\u00E7i telefon uygulamas\u0131";
            mm.desc = L"Resm\u00EE Homestead da\u011F\u0131t\u0131m\u0131 (Seven): Ev sat\u0131n alma, 400+ mobilya yerle\u015Ftirme ve ki\u015Fisel garaj sistemi.";
        } else {
            mm.title = m.name.c_str();
            mm.sub = m.on ? L"Aktif" : L"Kapal\u0131";
            mm.keys = L"mods klas\u00F6r\u00FC eklentisi";
            mm.desc = L"Kullan\u0131c\u0131 taraf\u0131ndan eklenen eklenti (.asi / .dll).";
        }
        items.push_back(mm);
    }

    if (items.empty()) {
        ui::GlassCard(g, px, bodyY, gridW, 120.0f * s, 9.0f * s);
        ui::Text(g, T(L"A\u00E7\u0131l\u0131p kapat\u0131labilen mod bulunamad\u0131."), subF, px + 20.0f * s, bodyY + 46.0f * s, mutedBr);
        return;
    }
    if (S.modSel < 0 || S.modSel >= static_cast<int>(items.size())) S.modSel = 0;

    static const wchar_t* kCats[5] = {
        L"KOZMOS \u00D6ZEL  \u2022  DUBLAJ & ALTYAZI",
        L"POL\u0130S & OYNANI\u015E", L"ARA\u00C7LAR & ARAY\u00DCZ", L"\u00C7OK OYUNCULU & M\u00DCZ\u0130K", L"D\u0130\u011EER EKLENT\u0130LER"
    };
    REAL colGap = 12.0f * s, cardH = 66.0f * s;
    REAL cardW = (gridW - colGap - 10.0f * s) * 0.5f;
    REAL totalH = 0.0f;
    for (int cat = 0; cat < 5; ++cat) {
        int cnt = 0;
        for (auto& it : items) if (it.cat == cat) ++cnt;
        if (!cnt) continue;
        totalH += 24.0f * s + ((cnt + 1) / 2) * (cardH + 10.0f * s) + 12.0f * s;
    }
    S.modScrollMax = std::max(0, static_cast<int>(ceilf(totalH - bodyH)));
    S.modScroll = std::max(0, std::min(S.modScroll, S.modScrollMax));

    GraphicsState clip = g.Save();
    g.SetClip(RectF(px - 2.0f * s, bodyY, gridW + 4.0f * s, bodyH));
    REAL cy = bodyY - static_cast<REAL>(S.modScroll);
    for (int cat = 0; cat < 5; ++cat) {
        std::vector<const ModMeta*> group;
        for (const auto& it : items) if (it.cat == cat) group.push_back(&it);
        if (group.empty()) continue;
        ui::Text(g, T(kCats[cat]), catF, px + 2.0f * s, cy + 4.0f * s, cat == 0 ? goldBr : dimBr);
        cy += 24.0f * s;
        for (size_t i = 0; i < group.size(); ++i) {
            const ModMeta* mm = group[i];
            int col = static_cast<int>(i % 2);
            REAL x = px + col * (cardW + colGap);
            REAL y = cy;
            if (y + cardH >= bodyY - 4.0f && y <= bodyY + bodyH + 4.0f) {
                bool sel = (mm->slot == S.modSel);
                int hid = HIT_MOD_CARD_BASE + mm->slot;
                float hv = g_animUi.GetHover(hid);
                if (sel) {
                    SolidBrush cBg(Color(255, 30, 34, 46));
                    Pen cBd(ui::kGold, 1.3f);
                    ui::FillRound(g, x, y, cardW, cardH, 9.0f * s, cBg);
                    ui::StrokeRound(g, x, y, cardW, cardH, 9.0f * s, cBd);
                } else if (cat == 0) {
                    SolidBrush cBg(Color(255, static_cast<BYTE>(26 + 8 * hv), static_cast<BYTE>(27 + 9 * hv), static_cast<BYTE>(34 + 12 * hv)));
                    Pen cBd(Color(255, static_cast<BYTE>(96 + 50 * hv), static_cast<BYTE>(74 + 36 * hv), static_cast<BYTE>(46 + 20 * hv)), 1.0f);
                    ui::FillRound(g, x, y, cardW, cardH, 9.0f * s, cBg);
                    ui::StrokeRound(g, x, y, cardW, cardH, 9.0f * s, cBd);
                } else if (hv > 0.04f) {
                    SolidBrush cBg(Color(static_cast<BYTE>(210 * hv), 25, 29, 39));
                    Pen cBd(Color(static_cast<BYTE>(180 * hv), 52, 58, 74), 1.0f);
                    ui::FillRound(g, x, y, cardW, cardH, 9.0f * s, cBg);
                    ui::StrokeRound(g, x, y, cardW, cardH, 9.0f * s, cBd);
                }
                // Vibrant rounded-squircle vector icon badge
                ui::DrawModIconBadge(g, x + 10.0f * s, y + 12.0f * s, 42.0f * s, 9.0f * s, mm->cTop, mm->cBot, mm->iconKind);
                // Text
                g.DrawString(T(mm->title), -1, &cardF, RectF(x + 62.0f * s, y + 12.0f * s, cardW - 116.0f * s, 22.0f * s), &sfL, &whiteBr);
                g.DrawString(T(mm->sub), -1, &cardSubF, RectF(x + 62.0f * s, y + 35.0f * s, cardW - 116.0f * s, 18.0f * s), &sfL, mm->m->on ? &greenBr : &mutedBr);
                // Smooth animated pill toggle switch (38x20)
                float tt = g_animUi.GetToggle(HIT_MOD_TOGGLE_BASE + mm->slot, mm->m->on);
                REAL swW = 38.0f * s, swH = 20.0f * s;
                REAL swX = x + cardW - swW - 12.0f * s, swY = y + (cardH - swH) * 0.5f;
                SolidBrush swBg(Color(255,
                    static_cast<BYTE>(kzfx::Lerp(40.0f, 46.0f, tt)),
                    static_cast<BYTE>(kzfx::Lerp(45.0f, 146.0f, tt)),
                    static_cast<BYTE>(kzfx::Lerp(58.0f, 94.0f, tt))));
                ui::FillRound(g, swX, swY, swW, swH, swH * 0.5f, swBg);
                REAL kn = 14.0f * s;
                REAL knX = kzfx::Lerp(swX + 3.0f * s, swX + swW - kn - 3.0f * s, tt);
                SolidBrush knBr(Color(255,
                    static_cast<BYTE>(kzfx::Lerp(152.0f, 248.0f, tt)),
                    static_cast<BYTE>(kzfx::Lerp(160.0f, 250.0f, tt)),
                    static_cast<BYTE>(kzfx::Lerp(176.0f, 252.0f, tt))));
                g.FillEllipse(&knBr, knX, swY + 3.0f * s, kn, kn);

                REAL top = std::max(y, bodyY), bot = std::min(y + cardH, bodyY + bodyH);
                if (bot > top + 2.0f) g_hitZones.push_back({hid, RectF(x, top, cardW, bot - top)});
                REAL swTop = std::max(swY - 8.0f * s, bodyY), swBot = std::min(swY + swH + 8.0f * s, bodyY + bodyH);
                if (swBot > swTop + 2.0f) g_hitZones.push_back({HIT_MOD_TOGGLE_BASE + mm->slot, RectF(swX - 8.0f * s, swTop, swW + 16.0f * s, swBot - swTop)});
            }
            if (col == 1 || i + 1 == group.size()) cy += cardH + 10.0f * s;
        }
        cy += 12.0f * s;
    }
    g.Restore(clip);

    if (S.modScrollMax > 0) {
        REAL sbX = px + gridW - 4.0f * s, thumbH = std::max(28.0f * s, bodyH * bodyH / std::max(bodyH, totalH));
        REAL thumbY = bodyY + (bodyH - thumbH) * static_cast<REAL>(S.modScroll) / static_cast<REAL>(S.modScrollMax);
        SolidBrush trk(Color(255, 24, 27, 34)), thm(Color(255, 58, 65, 80));
        ui::FillRound(g, sbX, bodyY, 4.0f * s, bodyH, 2.0f * s, trk);
        ui::FillRound(g, sbX, thumbY, 4.0f * s, thumbH, 2.0f * s, thm);
    }

    // Right Detail Inspector Panel
    const ModMeta& cur = items[S.modSel];
    REAL dx = px + gridW + 16.0f * s;
    ui::GlassCard(g, dx, bodyY, detW, bodyH, 10.0f * s);
    REAL pad = 20.0f * s;
    ui::DrawModIconBadge(g, dx + pad, bodyY + pad, 48.0f * s, 10.0f * s, cur.cTop, cur.cBot, cur.iconKind);
    g.DrawString(T(cur.title), -1, &detTitleF, RectF(dx + pad + 60.0f * s, bodyY + pad + 2.0f * s, detW - pad * 2 - 60.0f * s, 26.0f * s), &sfL, &whiteBr);
    ui::Text(g, T(kCats[cur.cat]), cardSubF, dx + pad + 60.0f * s, bodyY + pad + 29.0f * s, mutedBr);

    // Vibrant ON/OFF toggle button
    REAL tbY = bodyY + pad + 64.0f * s;
    std::wstring tLbl = cur.m->on ? T(L"A\u00E7\u0131k  \u2022  Kapat") : T(L"Aktifle\u015Ftir");
    float hvT = g_animUi.GetHover(HIT_MOD_TOGGLE_SEL);
    if (cur.m->on) {
        SolidBrush ob(Color(255, static_cast<BYTE>(30 + 8 * hvT), static_cast<BYTE>(84 + 12 * hvT), static_cast<BYTE>(56 + 10 * hvT)));
        Pen op(Color(255, 66, 196, 126), 1.0f);
        ui::FillRound(g, dx + pad, tbY, detW - pad * 2, 38.0f * s, 7.0f * s, ob);
        ui::StrokeRound(g, dx + pad, tbY, detW - pad * 2, 38.0f * s, 7.0f * s, op);
        g.DrawString(tLbl.c_str(), -1, &btnF, RectF(dx + pad, tbY, detW - pad * 2, 38.0f * s), &sfC, &greenBr);
    } else {
        SolidBrush cb(Color(255, static_cast<BYTE>(std::min(255.0f, 228.0f + 16.0f * hvT)), static_cast<BYTE>(std::min(255.0f, 114.0f + 16.0f * hvT)), static_cast<BYTE>(std::min(255.0f, 32.0f + 12.0f * hvT))));
        Pen cp(Color(255, 246, 154, 72), 1.0f);
        ui::FillRound(g, dx + pad, tbY, detW - pad * 2, 38.0f * s, 7.0f * s, cb);
        ui::StrokeRound(g, dx + pad, tbY, detW - pad * 2, 38.0f * s, 7.0f * s, cp);
        g.DrawString(tLbl.c_str(), -1, &btnF, RectF(dx + pad, tbY, detW - pad * 2, 38.0f * s), &sfC, &whiteBr);
    }
    g_hitZones.push_back({HIT_MOD_TOGGLE_SEL, RectF(dx + pad, tbY, detW - pad * 2, 38.0f * s)});

    const wchar_t* warnMsg = T(L"Mod de\u011Fi\u015Fiklikleri oyun kapal\u0131yken g\u00FCvenle uygulan\u0131r. Polis Modu kapal\u0131yken Taksi & Polis arac\u0131 da kapal\u0131 kal\u0131r.");
    bool isHs = !_wcsicmp(cur.m->name.c_str(), L"homestead");
    REAL warnW = detW - pad * 2.0f;
    REAL warnH = 44.0f * s;
    if (!isHs) {
        RectF wmr{};
        g.MeasureString(warnMsg, -1, &cardSubF, RectF(0.0f, 0.0f, std::max(80.0f * s, warnW - 44.0f * s), 200.0f * s), &wmr);
        warnH = std::max(74.0f * s, wmr.Height + 26.0f * s);
    }
    REAL warnY = bodyY + bodyH - warnH - pad;

    REAL sy = tbY + 54.0f * s;
    SolidBrush divBr(Color(255, 38, 43, 56));
    g.FillRectangle(&divBr, dx + pad, sy, warnW, 1.0f);
    sy += 14.0f * s;
    ui::Text(g, T(L"KISAYOLLAR"), catF, dx + pad, sy, goldBr);
    sy += 20.0f * s;
    StringFormat sfWrap;
    sfWrap.SetTrimming(StringTrimmingEllipsisWord);
    g.DrawString(T(cur.keys), -1, &subF, RectF(dx + pad, sy, warnW, 40.0f * s), &sfWrap, &whiteBr);
    sy += 46.0f * s;
    ui::Text(g, T(L"HAKKINDA"), catF, dx + pad, sy, dimBr);
    sy += 20.0f * s;
    REAL descH = std::max(44.0f * s, warnY - sy - 14.0f * s);
    g.DrawString(T(cur.desc), -1, &subF, RectF(dx + pad, sy, warnW, descH), &sfWrap, &aboutBr);

    if (!HomesteadInstalled() && isHs) {
        miniBtn(HIT_MOD_HS_INSTALL, dx + pad, warnY, (warnW - 8.0f * s) * 0.5f, 34.0f * s, L"Homestead Kur");
        miniBtn(HIT_MOD_HS_PAGE, dx + pad + (warnW - 8.0f * s) * 0.5f + 8.0f * s, warnY, (warnW - 8.0f * s) * 0.5f, 34.0f * s, L"Resm\u00EE Sayfa");
    } else if (isHs) {
        miniBtn(HIT_MOD_HS_INSTALL, dx + pad, warnY, (warnW - 8.0f * s) * 0.5f, 34.0f * s, L"G\u00FCncelle");
        miniBtn(HIT_MOD_HS_REMOVE, dx + pad + (warnW - 8.0f * s) * 0.5f + 8.0f * s, warnY, (warnW - 8.0f * s) * 0.5f, 34.0f * s, L"Kald\u0131r");
    } else {
        SolidBrush wBg(Color(255, 36, 29, 20));
        Pen wBd(Color(255, 120, 86, 38), 1.0f);
        ui::FillRound(g, dx + pad, warnY, warnW, warnH, 8.0f * s, wBg);
        ui::StrokeRound(g, dx + pad, warnY, warnW, warnH, 8.0f * s, wBd);
        REAL wx = dx + pad + 18.0f * s, wy = warnY + 22.0f * s;
        PointF tri[3] = {PointF(wx, wy - 7.0f * s), PointF(wx + 7.5f * s, wy + 6.0f * s), PointF(wx - 7.5f * s, wy + 6.0f * s)};
        Pen wp(Color(255, 238, 198, 134), 1.4f * s);
        wp.SetLineJoin(LineJoinRound);
        g.DrawPolygon(&wp, tri, 3);
        g.DrawLine(&wp, wx, wy - 2.5f * s, wx, wy + 1.5f * s);
        SolidBrush wDot(Color(255, 238, 198, 134));
        g.FillEllipse(&wDot, wx - 1.0f * s, wy + 3.0f * s, 2.0f * s, 2.0f * s);
        SolidBrush wTxt(Color(255, 238, 198, 134));
        g.DrawString(warnMsg, -1, &cardSubF, RectF(dx + pad + 32.0f * s, warnY + 11.0f * s, warnW - 44.0f * s, warnH - 18.0f * s), &sfWrap, &wTxt);
    }
}

static void DrawSettings(Graphics& g, REAL px, REAL py, REAL pw, REAL ph, REAL s) {
    using namespace kz;
    const FontFamily* ff = ui::BodyFF();
    const FontFamily* hf = ui::DisplayFF();
    const FontFamily* sf = ui::BodyFF();
    const INT ds = ui::DisplayStyle();
    const INT bs = ui::BodyStyle();
    Font titleFont(hf, 24.0f * s, ds, UnitPoint);
    Font labelFont(hf, 11.6f * s, ds, UnitPoint);
    Font hintFont(sf, std::max(9.6f, 10.0f * s), bs, UnitPoint);
    Font optFont(hf, 10.6f * s, ds, UnitPoint);
    Font infoFont(sf, std::max(10.0f, 10.6f * s), bs, UnitPoint);
    SolidBrush whiteBr(ui::kText);
    SolidBrush mutedBr(ui::kSub);
    SolidBrush cyanBr(ui::kGold);
    SolidBrush pinkBr(ui::kGold);
    StringFormat sfCenter;
    sfCenter.SetAlignment(StringAlignmentCenter);
    sfCenter.SetLineAlignment(StringAlignmentCenter);
    StringFormat sfLeftMid;
    sfLeftMid.SetLineAlignment(StringAlignmentCenter);
    sfLeftMid.SetFormatFlags(StringFormatFlagsNoWrap);
    StringFormat sfRightMid;
    sfRightMid.SetAlignment(StringAlignmentFar);
    sfRightMid.SetLineAlignment(StringAlignmentCenter);
    sfRightMid.SetFormatFlags(StringFormatFlagsNoWrap);

    ui::GlassCard(g, px, py, pw, ph, 10.0f * s);

    REAL cx = px + 24.0f * s, cy = py + 16.0f * s;
    REAL optX = cx + 324.0f * s;
    REAL contentRight = px + pw - 24.0f * s;
    REAL bh = 42.0f * s, bwSave = 196.0f * s, bwBack = 132.0f * s;
    REAL by = py + ph - bh - 16.0f * s;
    REAL bxSave = px + pw - bwSave - 24.0f * s;
    REAL bxBack = bxSave - bwBack - 10.0f * s;

    if (S.tab == T_DESTEK) {
        g.DrawString(T(kTabNames[S.tab]), -1, &titleFont, PointF(cx, cy - 2.0f * s), &whiteBr);
        cy += 42.0f * s;
        DrawSupportTab(g, cx, cy, contentRight, by - 14.0f * s, s);
    } else {
        // Centered gliding pill sub-tab strip
        static const Tab kSetTabs[6] = {T_SISTEM, T_GRAFIK, T_EKRAN, T_KONTROL, T_COOP, T_GUNCEL};
        Font tabF(hf, std::max(10.8f, 11.2f * s), ds, UnitPoint);
        REAL tabH = 36.0f * s;
        REAL totalTW = 0.0f;
        REAL tabWidths[6] = {};
        for (int i = 0; i < 6; ++i) {
            tabWidths[i] = ui::TextW(g, T(kTabNames[kSetTabs[i]]), tabF) + 28.0f * s;
            totalTW += tabWidths[i] + (i > 0 ? 8.0f * s : 0.0f);
        }
        REAL tx0 = cx + std::max(0.0f, (contentRight - cx - totalTW) * 0.5f);
        REAL tx = tx0;
        for (int i = 0; i < 6; ++i) {
            if (S.tab == kSetTabs[i]) g_animUi.SetSettingsTabTarget(tx, tabWidths[i]);
            tx += tabWidths[i] + 8.0f * s;
        }
        // Dark track behind sub-tabs
        SolidBrush trkBg(Color(255, 16, 19, 27));
        Pen trkBd(Color(255, 36, 42, 56), 1.0f);
        DrawRoundFilled(g, tx0 - 5.0f * s, cy - 3.0f * s, totalTW + 10.0f * s, tabH + 6.0f * s, 9.0f * s, trkBg, &trkBd);
        // Gliding active accent pill
        if (g_animUi.setTabW > 2.0f) {
            const ui::AccentTheme& th = ui::Theme();
            LinearGradientBrush actBr(PointF(g_animUi.setTabX, cy), PointF(g_animUi.setTabX, cy + tabH), th.top, th.bot);
            Pen actPen(th.rim, 1.0f);
            DrawRoundFilled(g, g_animUi.setTabX, cy, g_animUi.setTabW, tabH, 7.0f * s, actBr, &actPen);
        }
        tx = tx0;
        for (int i = 0; i < 6; ++i) {
            Tab tb = kSetTabs[i];
            std::wstring lbl = T(kTabNames[tb]);
            int hid = HIT_KZ_TAB_BASE + static_cast<int>(tb);
            bool active = (S.tab == tb);
            float hv = g_animUi.GetHover(hid);
            REAL tw = tabWidths[i];
            if (!active && hv > 0.04f) {
                SolidBrush ob(Color(static_cast<BYTE>(130 * hv), 34, 39, 52));
                ui::FillRound(g, tx, cy, tw, tabH, 7.0f * s, ob);
            }
            SolidBrush tBr(active ? Color(255, 255, 255, 255)
                                  : Color(255, static_cast<BYTE>(176 + 70 * hv), static_cast<BYTE>(184 + 66 * hv), static_cast<BYTE>(200 + 54 * hv)));
            g.DrawString(lbl.c_str(), -1, &tabF, RectF(tx, cy, tw, tabH), &sfCenter, &tBr);
            g_hitZones.push_back({hid, RectF(tx, cy, tw, tabH)});
            tx += tw + 8.0f * s;
        }
        SolidBrush baseLine(Color(255, 32, 36, 46));
        g.FillRectangle(&baseLine, cx, cy + tabH + 10.0f * s, contentRight - cx, 1.0f);
        cy += tabH + 20.0f * s;
    }
    if (S.tab == T_SISTEM) DrawSystemTab(g, cx, cy, contentRight, by - 14.0f * s, s);

    kzsc::SimResult liveSim{};
    bool hasLiveSim = false;
    bool isStudioGfx = (S.tab == T_GRAFIK);
    bool isStudioScr = (S.tab == T_EKRAN);
    bool isStudioCtrlOpts = (S.tab == T_KONTROL && S.ctrlView == 1);
    bool useModernCtrl = (S.tab == T_GRAFIK || S.tab == T_EKRAN || isStudioCtrlOpts || S.tab == T_COOP || S.tab == T_GUNCEL);
    REAL gfxListRight = contentRight;
    if (S.tab == T_KONTROL) {
        const ui::AccentTheme& th = ui::Theme();
        REAL pH = 34.0f * s, pW1 = 232.0f * s, pW2 = 250.0f * s, gap = 8.0f * s;
        for (int vi = 0; vi < 2; ++vi) {
            REAL vx = cx + (vi == 0 ? 0.0f : pW1 + gap);
            REAL vw = (vi == 0 ? pW1 : pW2);
            bool act = (S.ctrlView == vi);
            int hid = HIT_KZ_CTRL_VIEW + vi;
            float hv = g_animUi.GetHover(hid);
            std::wstring lbl = vi == 0 ? T(L"TU\u015E ATAMALARI (T\u00DC" L"M TU\u015ELAR)") : T(L"ETK\u0130NLE\u015ET\u0130RME & HASSAS\u0130YET");
            if (act) {
                LinearGradientBrush ab(PointF(vx, cy), PointF(vx, cy + pH), th.top, th.bot);
                Pen ap(th.rim, 1.0f);
                DrawRoundFilled(g, vx, cy, vw, pH, 7.0f * s, ab, &ap);
                g.DrawString(lbl.c_str(), -1, &optFont, RectF(vx, cy, vw, pH), &sfCenter, &whiteBr);
            } else {
                SolidBrush ib(Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(28 + 11 * hv), static_cast<BYTE>(38 + 14 * hv)));
                Pen ip(Color(255, static_cast<BYTE>(44 + 20 * hv), static_cast<BYTE>(50 + 22 * hv), static_cast<BYTE>(64 + 24 * hv)), 1.0f);
                DrawRoundFilled(g, vx, cy, vw, pH, 7.0f * s, ib, &ip);
                g.DrawString(lbl.c_str(), -1, &optFont, RectF(vx, cy, vw, pH), &sfCenter, &mutedBr);
            }
            g_hitZones.push_back({hid, RectF(vx, cy, vw, pH)});
        }
        bool kmOn = SelVal(R_C_ENABLED) != "0";
        bool extOn = SelVal(R_C_NATIVEACT) != "0";
        std::wstring stTxt = std::wstring(T(L"Klavye & Fare: ")) + (kmOn ? T(L"A\u00C7IK") : T(L"KAPALI"))
            + L"  \u2022  " + T(L"Ekstra PC Tu\u015Flar\u0131: ") + (extOn ? T(L"A\u00C7IK") : T(L"KAPALI"));
        g.DrawString(stTxt.c_str(), -1, &infoFont, RectF(cx + pW1 + pW2 + gap + 12.0f * s, cy, contentRight - (cx + pW1 + pW2 + gap + 12.0f * s), pH), &sfRightMid, &cyanBr);
        cy += pH + 10.0f * s;
    }
    if (isStudioGfx) {
        const ui::AccentTheme& th = ui::Theme();
        kzsf::Safe sfBar = kzsf::Profile(S.hw);
        Row* prB = FindRow(R_PRESET);
        int curPreset = (prB && prB->sel >= 0 && prB->sel <= 4) ? prB->sel : 4;
        int simTier = (curPreset >= 0 && curPreset < 4) ? curPreset : (S.hw.bottleneckClass == 0 ? 0 : 2);
        liveSim = kzsc::SimulateCurrent(S.hw, simTier, SelVal(R_RES), SelVal(R_UPMODE), SelVal(R_TEXDETAIL),
                                        atoi(SelVal(R_FPS).c_str()), SelVal(R_FG), sfBar.rtLow);
        hasLiveSim = true;

        // Right-hand Sidebar: Compact Telemetry + Vertical 5-Preset Stack + Reset Button
        const REAL sideGap = 16.0f * s;
        const REAL sideW = std::max(336.0f * s, std::min(404.0f * s, (contentRight - cx) * 0.35f));
        const REAL sideX = contentRight - sideW;
        const REAL sideTop = cy;
        const REAL sideBot = by - 14.0f * s;
        const REAL sideH = std::max(260.0f * s, sideBot - sideTop);
        gfxListRight = sideX - sideGap;

        const REAL sPad = 14.0f * s;
        const REAL sInW = sideW - sPad * 2.0f;

        // 1) Compact VRAM + Live FPS Card
        REAL teleH = 104.0f * s;
        SolidBrush teleBg(Color(255, 17, 20, 29));
        Pen teleBd(Color(255, 39, 45, 60), 1.0f);
        DrawRoundFilled(g, sideX, sideTop, sideW, teleH, 11.0f * s, teleBg, &teleBd);

        std::wstring gpuName = S.hw.gpuName.empty() ? std::wstring(L"GPU") : S.hw.gpuName;
        std::wstring conTxt = (SelVal(R_CONSOLE) == "series-s") ? L"Series S" : L"Series X";
        Font teleTitleF(hf, 10.6f * s, ds, UnitPoint);
        Font teleSubF(sf, 9.0f * s, bs, UnitPoint);
        Font tinyF(hf, 8.6f * s, ds, UnitPoint);
        g.DrawString(ui::Ellipsize(g, gpuName, teleTitleF, sInW).c_str(), -1, &teleTitleF,
                     RectF(sideX + sPad, sideTop + 12.0f * s, sInW, 20.0f * s), &sfLeftMid, &whiteBr);
        wchar_t simLineBuf[140]{};
        swprintf(simLineBuf, 140, T(L"~%d \u2192 ~%d FPS  \u2022  %d Hz  \u2022  %ls"),
                 liveSim.estBaseFps, liveSim.estOutFps, S.hw.monHz, conTxt.c_str());
        g.DrawString(ui::Ellipsize(g, simLineBuf, teleSubF, sInW).c_str(), -1, &teleSubF,
                     RectF(sideX + sPad, sideTop + 34.0f * s, sInW, 18.0f * s), &sfLeftMid, &cyanBr);

        int estMB = liveSim.estVramMB;
        unsigned long long totMB = S.hw.vramMB > 0 ? S.hw.vramMB : 8192ull;
        double estGB = estMB / 1024.0, totGB = totMB / 1024.0;
        double ratio = std::min(1.08, (double)estMB / (double)totMB);
        Color barCol = (ratio > 0.90) ? ui::kRed : (ratio > 0.78) ? ui::kGold : ui::kGreen;
        SolidBrush vcBr(barCol);
        ui::Text(g, T(L"BELLEK (VRAM)"), tinyF, sideX + sPad, sideTop + 59.0f * s, mutedBr);
        wchar_t vVal[64]{};
        swprintf(vVal, 64, L"%.1f / %.1f GB", estGB, totGB);
        g.DrawString(vVal, -1, &tinyF, RectF(sideX + sPad, sideTop + 57.0f * s, sInW, 18.0f * s), &sfRightMid, &whiteBr);
        REAL trY = sideTop + 81.0f * s, trH = 7.5f * s;
        SolidBrush trBg(Color(255, 30, 35, 47));
        ui::FillRound(g, sideX + sPad, trY, sInW, trH, 3.8f * s, trBg);
        ui::FillRound(g, sideX + sPad, trY, std::max(10.0f * s, static_cast<REAL>(sInW * std::min(1.0, ratio))), trH, 3.8f * s, vcBr);
        SolidBrush tickBr(Color(225, 255, 255, 255));
        g.FillRectangle(&tickBr, sideX + sPad + sInW * 0.85f, trY - 2.0f * s, 2.0f, trH + 4.0f * s);

        // 2) Bottom Reset Button (redundant quick-suggest buttons removed)
        REAL qH = 36.0f * s;
        REAL quickY = sideTop + sideH - qH;
        ui::GhostBtn(g, HIT_KZ_RESET_GRAPHICS, sideX, quickY, sideW, qH, T(L"Varsay\u0131lana S\u0131f\u0131rla"), s);

        // 3) Vertical 5-Preset Card Stack (full-box active gradient, no thin top bar)
        static const wchar_t* kPresetLbls[5] = {
            L"En Y\u00FCksek FPS", L"Performans", L"Dengeli", L"Kalite", L"\u00D6zel"
        };
        static const wchar_t* kPresetSubs[5] = {
            L"Maksimum ak\u0131c\u0131l\u0131k", L"Y\u00FCksek FPS", L"Series X dengi", L"Net g\u00F6r\u00FCnt\u00FC", L"Elle ayarl\u0131"
        };
        REAL pCardTop = sideTop + teleH + 10.0f * s;
        REAL pCardBot = quickY - 10.0f * s;
        REAL pCardH = std::max(180.0f * s, pCardBot - pCardTop);
        SolidBrush dockBg(Color(255, 17, 20, 29));
        Pen dockBd(Color(255, 39, 45, 60), 1.0f);
        DrawRoundFilled(g, sideX, pCardTop, sideW, pCardH, 11.0f * s, dockBg, &dockBd);

        ui::Text(g, T(L"PROF\u0130LLER"), tinyF, sideX + sPad, pCardTop + 12.0f * s, cyanBr);
        REAL itemTop = pCardTop + 34.0f * s;
        REAL itemGap = 6.0f * s;
        REAL itemAvail = std::max(140.0f * s, (pCardTop + pCardH - 12.0f * s) - itemTop);
        REAL itemH = std::max(30.0f * s, (itemAvail - itemGap * 4.0f) / 5.0f);
        Font pTileF(hf, 10.4f * s, ds, UnitPoint);
        Font pSubF(sf, 8.6f * s, bs, UnitPoint);
        SolidBrush warmSubBr(Color(235, 255, 244, 232));
        for (int i = 0; i < 5; ++i) {
            REAL ix = sideX + sPad;
            REAL iy = itemTop + i * (itemH + itemGap);
            int hid = HIT_KZ_PRESET_TILE + i;
            bool act = (curPreset == i);
            float hv = g_animUi.GetHover(hid);
            if (act) {
                LinearGradientBrush ab(PointF(ix, iy), PointF(ix, iy + itemH), th.top, th.bot);
                Pen ap(th.rim, 1.2f);
                DrawRoundFilled(g, ix, iy, sInW, itemH, 8.0f * s, ab, &ap);
                REAL tyOff = (itemH - 34.0f * s) * 0.5f;
                g.DrawString(T(kPresetLbls[i]), -1, &pTileF, RectF(ix + 12.0f * s, iy + tyOff, sInW - 24.0f * s, 18.0f * s), &sfLeftMid, &whiteBr);
                g.DrawString(T(kPresetSubs[i]), -1, &pSubF, RectF(ix + 12.0f * s, iy + tyOff + 17.0f * s, sInW - 24.0f * s, 16.0f * s), &sfLeftMid, &warmSubBr);
            } else {
                SolidBrush ib(Color(255, static_cast<BYTE>(23 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(38 + 14 * hv)));
                Pen ip(Color(255, static_cast<BYTE>(38 + 20 * hv), static_cast<BYTE>(44 + 22 * hv), static_cast<BYTE>(58 + 26 * hv)), 1.0f);
                DrawRoundFilled(g, ix, iy, sInW, itemH, 8.0f * s, ib, &ip);
                SolidBrush tb(Color(255, static_cast<BYTE>(194 + 54 * hv), static_cast<BYTE>(200 + 50 * hv), static_cast<BYTE>(214 + 38 * hv)));
                REAL tyOff = (itemH - 34.0f * s) * 0.5f;
                g.DrawString(T(kPresetLbls[i]), -1, &pTileF, RectF(ix + 12.0f * s, iy + tyOff, sInW - 24.0f * s, 18.0f * s), &sfLeftMid, &tb);
                g.DrawString(T(kPresetSubs[i]), -1, &pSubF, RectF(ix + 12.0f * s, iy + tyOff + 17.0f * s, sInW - 24.0f * s, 16.0f * s), &sfLeftMid, &mutedBr);
            }
            g_hitZones.push_back({hid, RectF(ix, iy, sInW, itemH)});
        }
    } else if (isStudioScr) {
        // Original Kozmos Display Summary Strip
        const ui::AccentTheme& th = ui::Theme();
        REAL barW = contentRight - cx;
        REAL scrH = 52.0f * s;
        SolidBrush sBg(Color(255, 17, 20, 29));
        Pen sBd(Color(255, 39, 45, 60), 1.0f);
        DrawRoundFilled(g, cx, cy, barW, scrH, 10.0f * s, sBg, &sBd);
        SolidBrush accentEdge(th.bright);
        ui::FillRound(g, cx + 1.0f, cy + 9.0f * s, 4.0f * s, scrH - 18.0f * s, 2.0f * s, accentEdge);
        Font sTitleF(hf, 11.2f * s, ds, UnitPoint);
        Font sSubF(sf, 9.2f * s, bs, UnitPoint);
        wchar_t monBuf[128]{};
        swprintf(monBuf, 128, T(L"Ekran: %dx%d  \u2022  %d Hz"), S.hw.monW, S.hw.monH, S.hw.monHz);
        g.DrawString(monBuf, -1, &sTitleF, RectF(cx + 18.0f * s, cy, barW * 0.45f, scrH), &sfLeftMid, &whiteBr);
        g.DrawString(T(L"\u00C7\u00F6z\u00FCn\u00FCrl\u00FCk buradan, FPS s\u0131n\u0131r\u0131 F10'dan canl\u0131 de\u011Fi\u015Fir"),
                     -1, &sSubF, RectF(cx + barW * 0.42f, cy, barW * 0.58f - 18.0f * s, scrH), &sfRightMid, &cyanBr);
        cy += scrH + 12.0f * s;
    }

    auto gfxSectionFor = [](RowId id) -> int {
        switch (id) {
        case R_SIMPLE_MODE: case R_PRESET: case R_UPSCALER: case R_UPMODE: case R_SHARP: case R_TEXDETAIL: return 0;
        case R_FPS: case R_FG: case R_FGEN: case R_REFLEX: return 1;
        case R_MBLUR: case R_RAINFIX: case R_DOF: case R_HEAT: case R_VIG: case R_AIMVIG: case R_DARKEDGE: case R_FPFOV: return 2;
        default: return 3;
        }
    };
    auto scrSectionFor = [](RowId id) -> int {
        switch (id) {
        case R_RES: case R_DISPLAY: case R_CONSOLE: case R_STREAM: return 0;
        default: return 1;
        }
    };
    auto ctrlSectionFor = [](RowId id) -> int {
        switch (id) {
        case R_C_ENABLED: case R_C_NATIVEAIM: case R_C_MENUMOUSE: case R_C_NATIVEACT: case R_C_AUTOPAD: case R_C_PROMPTS: return 0;
        case R_C_AIMSENS: case R_C_STICKSENS: case R_C_INVERTY: case R_C_WHEELWEP: case R_C_SPRINTMODE: case R_C_WALKSCALE: return 1;
        default: return 2;
        }
    };
    static const wchar_t* kGfxSecTitle[4] = {
        L"G\u00D6R\u00DCNT\u00DC KAL\u0130TES\u0130 & \u00D6L\u00C7EKLEME",
        L"KARE OLU\u015ETURMA & GEC\u0130KME",
        L"EFEKTLER & G\u00D6R\u00DCN\u00DCM",
        L"DONANIM \u00D6ZEL & HDR"
    };
    static const wchar_t* kScrSecTitle[2] = {
        L"EKRAN & \u00C7\u00D6Z\u00DCN\u00DCRL\u00DCK",
        L"BA\u015ELATICI & TEMA"
    };
    static const wchar_t* kCtrlSecTitle[3] = {
        L"ETK\u0130NLE\u015ET\u0130RME & GENEL KONTROLLER",
        L"FARE, N\u0130\u015EAN & YAYA HAREKET\u0130",
        L"ARA\u00C7 S\u00DCR\u00DC\u015E\u00DC & HAVA ARA\u00C7LARI"
    };
    auto isBoolToggleRow = [](const Row& r) -> bool {
        if (r.kind != K_CHOICE || r.opts.size() != 2) return false;
        std::string a = Lower(r.opts[0].value), b = Lower(r.opts[1].value);
        return (a == "off" && b == "on") || (a == "on" && b == "off") ||
               (a == "0" && b == "1") || (a == "1" && b == "0");
    };
    auto boolRowIsOn = [](const Row& r) -> bool {
        if (r.sel < 0 || r.sel >= (int)r.opts.size()) return false;
        std::string v = Lower(r.opts[r.sel].value);
        return v == "on" || v == "1";
    };

    bool useRowScroll = (S.tab != T_SISTEM && S.tab != T_DESTEK && (S.tab != T_KONTROL || S.ctrlView == 1));
    REAL listTop = cy, listBottom = by - 14.0f * s;
    REAL listH = std::max(100.0f * s, listBottom - listTop);
    struct ModPill { int slot; REAL rx, ry, w, h; std::wstring label; bool on; };
    std::vector<ModPill> modPills;
    REAL modPillsH = 0.0f;
    if (S.tab == T_OYUN) {
        REAL maxModW = (gfxListRight - 14.0f * s) - cx;
        REAL pxM = 0.0f, pyM = 0.0f, phM = 34.0f * s, stepY = 40.0f * s;
        int slot = 0;
        for (const auto& m : S.mods) {
            if (m.locked) continue;
            std::wstring lab = ui::Upper(ModLabel(m)) + (m.on ? L"  \u25CF " + std::wstring(T(L"A\u00C7IK")) : L"  \u25CB " + std::wstring(T(L"KAPALI")));
            RectF mm;
            g.MeasureString(lab.c_str(), -1, &optFont, PointF(0, 0), &mm);
            REAL pwM = std::min(maxModW, mm.Width + 28.0f * s);
            if (pxM > 0.0f && pxM + pwM > maxModW) { pxM = 0.0f; pyM += stepY; }
            modPills.push_back({slot++, pxM, pyM, pwM, phM, lab, m.on});
            pxM += pwM + 8.0f * s;
        }
        if (!modPills.empty()) modPillsH = pyM + stepY + 2.0f * s;
    }
    REAL totalRowH = 0.0f;
    if (useRowScroll) {
        int lastSec = -1;
        for (size_t ri = 0; ri < S.rows.size(); ++ri) {
            const Row& r = S.rows[ri];
            if (r.tab != S.tab) continue;
            if (isStudioGfx && (r.id == R_SIMPLE_MODE || r.id == R_PRESET)) continue;
            if (S.tab == T_KONTROL && S.ctrlView == 0 && r.id != R_KEYS) continue;
            if (S.tab == T_KONTROL && S.ctrlView == 1 && r.id == R_KEYS) continue;
            if ((r.id == R_UPD_AUTO || r.id == R_UPD_CHANNEL) && IsKozmosCore()) continue;
            if (isStudioGfx && r.kind != K_INFO) {
                int sc = gfxSectionFor(r.id);
                if (sc != lastSec) { totalRowH += 30.0f * s; lastSec = sc; }
            } else if (isStudioScr && r.kind != K_INFO) {
                int sc = scrSectionFor(r.id);
                if (sc != lastSec) { totalRowH += 30.0f * s; lastSec = sc; }
            } else if (isStudioCtrlOpts && r.kind != K_INFO) {
                int sc = ctrlSectionFor(r.id);
                if (sc != lastSec) { totalRowH += 30.0f * s; lastSec = sc; }
            }
            if (r.kind == K_INFO) {
                totalRowH += 26.0f * s + static_cast<REAL>(r.lines.size()) * 22.0f * s
                           + (r.id == R_MODS ? modPillsH : 0.0f)
                           + ((r.id == R_UPD_PKG && S.ghInstalling) ? 40.0f * s : 0.0f) + 6.0f * s
                           + (r.actions.empty() ? 0.0f : 44.0f * s) + 14.0f * s;
            } else {
                totalRowH += 68.0f * s;
            }
        }
        S.tabScrollMax = std::max(0, static_cast<int>(ceilf(totalRowH - listH)));
        S.tabScroll = std::max(0, std::min(S.tabScroll, S.tabScrollMax));
    } else {
        S.tabScroll = 0;
        S.tabScrollMax = 0;
    }

    REAL rowRight = (useRowScroll && S.tabScrollMax > 0) ? (gfxListRight - 14.0f * s) : gfxListRight;
    GraphicsState listClip = 0;
    if (useRowScroll) {
        listClip = g.Save();
        g.SetClip(RectF(cx - 4.0f * s, listTop, (rowRight - cx) + 8.0f * s, listH));
        cy = listTop - static_cast<REAL>(S.tabScroll);
    }

    auto pushRowHit = [&](int hid, RectF r) {
        if (!useRowScroll) { g_hitZones.push_back({hid, r}); return; }
        REAL top = std::max(r.Y, listTop);
        REAL bot = std::min(r.Y + r.Height, listBottom);
        if (bot > top + 2.0f) g_hitZones.push_back({hid, RectF(r.X, top, r.Width, bot - top)});
    };

    int curGfxSec = -1;
    Font secHeadF(hf, 9.6f * s, ds, UnitPoint);
    for (size_t ri = 0; ri < S.rows.size(); ++ri) {
        Row& r = S.rows[ri];
        if (r.tab != S.tab) continue;
        if (isStudioGfx && (r.id == R_SIMPLE_MODE || r.id == R_PRESET)) continue;
        if (S.tab == T_KONTROL && S.ctrlView == 0 && r.id != R_KEYS) continue;
        if (S.tab == T_KONTROL && S.ctrlView == 1 && r.id == R_KEYS) continue;
        if ((r.id == R_UPD_AUTO || r.id == R_UPD_CHANNEL) && IsKozmosCore()) continue;
        if (isStudioGfx && r.kind != K_INFO) {
            int sc = gfxSectionFor(r.id);
            if (sc != curGfxSec) {
                curGfxSec = sc;
                if (cy + 26.0f * s >= listTop - 4.0f && cy <= listBottom + 4.0f) {
                    ui::Text(g, T(kGfxSecTitle[sc]), secHeadF, cx + 4.0f * s, cy + 8.0f * s, cyanBr);
                }
                cy += 30.0f * s;
            }
        } else if (isStudioScr && r.kind != K_INFO) {
            int sc = scrSectionFor(r.id);
            if (sc != curGfxSec) {
                curGfxSec = sc;
                if (cy + 26.0f * s >= listTop - 4.0f && cy <= listBottom + 4.0f) {
                    ui::Text(g, T(kScrSecTitle[sc]), secHeadF, cx + 4.0f * s, cy + 8.0f * s, cyanBr);
                }
                cy += 30.0f * s;
            }
        } else if (isStudioCtrlOpts && r.kind != K_INFO) {
            int sc = ctrlSectionFor(r.id);
            if (sc != curGfxSec) {
                curGfxSec = sc;
                if (cy + 26.0f * s >= listTop - 4.0f && cy <= listBottom + 4.0f) {
                    ui::Text(g, T(kCtrlSecTitle[sc]), secHeadF, cx + 4.0f * s, cy + 8.0f * s, cyanBr);
                }
                cy += 30.0f * s;
            }
        }
        if (r.kind == K_INFO) {
            REAL ghBarH = (r.id == R_UPD_PKG && S.ghInstalling) ? 40.0f * s : 0.0f;
            REAL rowHEst = 26.0f * s + static_cast<REAL>(r.lines.size()) * 22.0f * s
                         + (r.id == R_MODS ? modPillsH : 0.0f) + ghBarH + 6.0f * s
                         + (r.actions.empty() ? 0.0f : 44.0f * s) + 14.0f * s;
            if (useRowScroll && (cy + rowHEst < listTop - 4.0f || cy > listBottom + 4.0f)) {
                cy += rowHEst;
                continue;
            }
            g.DrawString(r.label.c_str(), -1, &labelFont, PointF(cx, cy), &whiteBr);
            REAL ly = cy + 26.0f * s;
            for (auto& l : r.lines) {
                g.DrawString(l.c_str(), -1, &infoFont, PointF(cx + 4.0f * s, ly), &mutedBr);
                ly += 22.0f * s;
            }
            if (r.id == R_UPD_PKG && S.ghInstalling) {
                REAL bwBar = std::max(220.0f * s, rowRight - cx - 16.0f * s);
                REAL bhBar = 14.0f * s;
                REAL bxBar = cx + 4.0f * s, byBar = ly + 4.0f * s;
                SolidBrush trBg(Color(255, 30, 34, 44));
                Pen trPen(ui::kBorder, 1.0f);
                DrawRoundFilled(g, bxBar, byBar, bwBar, bhBar, 5.0f * s, trBg, &trPen);
                int pctClamped = std::max(2, std::min(100, S.ghPct));
                REAL fillW = bwBar * (static_cast<REAL>(pctClamped) / 100.0f);
                SolidBrush fillBr(ui::kGold);
                DrawRoundFilled(g, bxBar, byBar, fillW, bhBar, 5.0f * s, fillBr);
                SolidBrush cyBr(ui::kGold);
                g.DrawString(S.ghPhase.c_str(), -1, &infoFont, PointF(bxBar, byBar + bhBar + 4.0f * s), &cyBr);
                ly += 40.0f * s;
            }
            if (r.id == R_MODS && !modPills.empty()) {
                REAL mpTop = ly + 4.0f * s;
                for (const auto& mp : modPills) {
                    int hidM = HIT_KZ_MOD_BASE + mp.slot;
                    float hv = g_animUi.GetHover(hidM);
                    REAL pxM = cx + mp.rx, pyM = mpTop + mp.ry;
                    SolidBrush mb(mp.on
                        ? Color(255, static_cast<BYTE>(22 + 8 * hv), static_cast<BYTE>(48 + 10 * hv), static_cast<BYTE>(36 + 8 * hv))
                        : Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(34 + 15 * hv)));
                    Pen mpPen(mp.on ? Color(255, 58, 152, 102) : ui::kBorder, 1.0f);
                    DrawRoundFilled(g, pxM, pyM, mp.w, mp.h, 7.0f * s, mb, &mpPen);
                    g.DrawString(mp.label.c_str(), -1, &optFont, RectF(pxM, pyM, mp.w, mp.h), &sfCenter, mp.on ? &whiteBr : &mutedBr);
                    pushRowHit(hidM, RectF(pxM, mpTop + mp.ry, mp.w, mp.h));
                }
                ly += modPillsH;
            }
            REAL ax = cx;
            REAL ay = ly + 6.0f * s;
            for (size_t ai = 0; ai < r.actions.size(); ++ai) {
                const auto& act = r.actions[ai];
                RectF m;
                g.MeasureString(act.second.c_str(), -1, &optFont, PointF(0, 0), &m);
                REAL bw = m.Width + 32.0f * s, bhA = 34.0f * s;
                int hid = HIT_KZ_ACTION_BASE + (int)ri * 8 + (int)ai;
                float hv = g_animUi.GetHover(hid);
                bool disabled = S.updBusy && (act.first == A_UPD_CHECK || act.first == A_UPD_NOW || act.first == A_UPD_ROLLBACK);
                bool primary = (act.first == A_UPD_NOW || act.first == A_PKG_RESTART);
                REAL ayBtn = ay;
                if (primary) {
                    const ui::AccentTheme& th = ui::Theme();
                    SolidBrush pb(Color(255, static_cast<BYTE>(std::min(255.0f, th.top.GetR() + 14.0f * hv)), static_cast<BYTE>(std::min(255.0f, th.top.GetG() + 14.0f * hv)), static_cast<BYTE>(std::min(255.0f, th.top.GetB() + 12.0f * hv))));
                    Pen pp(th.rim, 1.0f);
                    DrawRoundFilled(g, ax, ayBtn, bw, bhA, 7.0f * s, pb, &pp);
                    SolidBrush dt(Color(255, 255, 255, 255));
                    g.DrawString(act.second.c_str(), -1, &optFont, RectF(ax, ayBtn, bw, bhA), &sfCenter, &dt);
                } else {
                    SolidBrush bb(disabled ? Color(255, 22, 24, 30) : Color(255, static_cast<BYTE>(24 + 10 * hv), static_cast<BYTE>(27 + 11 * hv), static_cast<BYTE>(34 + 15 * hv)));
                    Pen bp(disabled ? Color(255, 34, 38, 48) : Color(255, static_cast<BYTE>(43 + 22 * hv), static_cast<BYTE>(48 + 23 * hv), static_cast<BYTE>(61 + 28 * hv)), 1.0f);
                    DrawRoundFilled(g, ax, ayBtn, bw, bhA, 7.0f * s, bb, &bp);
                    g.DrawString(act.second.c_str(), -1, &optFont, RectF(ax, ayBtn, bw, bhA), &sfCenter, disabled ? &mutedBr : &whiteBr);
                }
                if (!disabled) pushRowHit(hid, RectF(ax, ay, bw, bhA));
                ax += bw + 10.0f * s;
            }
            cy = ay + (r.actions.empty() ? 0.0f : 44.0f * s) + 14.0f * s;
            continue;
        }
        if (useRowScroll && (cy + 68.0f * s < listTop - 4.0f || cy > listBottom + 4.0f)) {
            cy += 68.0f * s;
            continue;
        }

        // Sleek full-width rounded setting card
        REAL rTextX = cx + 16.0f * s;
        REAL ctrlRight = rowRight - 14.0f * s;
        REAL rowOptX = isStudioGfx ? std::max(cx + 215.0f * s, rowRight - 252.0f * s)
                     : (useModernCtrl ? std::max(cx + 280.0f * s, rowRight - 284.0f * s) : optX);
        bool isMod = (r.kind == K_CHOICE && r.sel != r.loadedSel && r.sel >= 0) || (r.kind == K_TEXT && r.text != r.loadedText);
        {
            SolidBrush rowBg(Color(255, 20, 24, 33));
            Pen rowBd(Color(255, isMod ? 92 : 37, isMod ? 66 : 43, isMod ? 42 : 56), 1.0f);
            DrawRoundFilled(g, cx, cy, rowRight - cx, 60.0f * s, 9.0f * s, rowBg, &rowBd);
        }
        g.DrawString(r.label.c_str(), -1, &labelFont, PointF(rTextX, cy + 9.0f * s), &whiteBr);
        if (isMod) {
            REAL lwLbl = ui::TextW(g, r.label, labelFont);
            SolidBrush modDot(ui::Theme().bright);
            g.FillEllipse(&modDot, rTextX + lwLbl + 8.0f * s, cy + 16.0f * s, 6.5f * s, 6.5f * s);
        }
        std::wstring hintText = r.hint;
        SolidBrush* hintBr = &mutedBr;
        if (r.id == R_FPS) {
            int baseFps = atoi(SelVal(R_FPS).c_str());
            std::string fgVal = Lower(SelVal(R_FG));
            int mult = kzsc::FgMult(fgVal.c_str());
            if (hasLiveSim && baseFps > liveSim.estBaseFps + 4) {
                wchar_t hb[160] = {};
                if (mult > 1)
                    swprintf(hb, 160, T(L"Tavan %d FPS (beklenen temel ~%d \u00D7 %dX = ~%d FPS)"), baseFps, liveSim.estBaseFps, mult, liveSim.estOutFps);
                else
                    swprintf(hb, 160, T(L"Tavan %d FPS (beklenen temel ~%d FPS, FG kapal\u0131)"), baseFps, liveSim.estBaseFps);
                hintText = hb;
                hintBr = &cyanBr;
            } else if (baseFps > 0 && mult > 1) {
                wchar_t hb[128] = {};
                swprintf(hb, 128, T(L"Temel FPS \u2014 %dX ile \u00E7\u0131k\u0131\u015F: ~%d FPS"), mult, baseFps * mult);
                hintText = hb;
                hintBr = &cyanBr;
            } else {
                hintText = T(L"Do\u011Frudan hedef kare h\u0131z\u0131 (Kare Olu\u015Fturma kapal\u0131)");
            }
        }
        if (!hintText.empty() && r.id != R_KEYS) {
            REAL hwMax = std::max(80.0f * s, rowOptX - rTextX - 14.0f * s);
            StringFormat sfH; sfH.SetTrimming(StringTrimmingEllipsisCharacter);
            g.DrawString(hintText.c_str(), -1, &hintFont, RectF(rTextX, cy + 31.0f * s, hwMax, 24.0f * s), &sfH, hintBr);
        }

        if (useModernCtrl && r.kind == K_CHOICE) {
            const ui::AccentTheme& th = ui::Theme();
            REAL midY = cy + 30.0f * s;
            if (isBoolToggleRow(r)) {
                bool isOn = boolRowIsOn(r);
                int hid0 = HIT_KZ_OPT_BASE + (int)ri * 20 + (r.sel == 0 ? 1 : 0);
                float tt = g_animUi.GetToggle(90000 + (int)ri, isOn);
                REAL swW = 48.0f * s, swH = 26.0f * s;
                REAL swX = ctrlRight - swW, swY = midY - swH * 0.5f;
                SolidBrush swBg(Color(255,
                    static_cast<BYTE>(kzfx::Lerp(40.0f, static_cast<float>(th.top.GetR()), tt)),
                    static_cast<BYTE>(kzfx::Lerp(46.0f, static_cast<float>(th.top.GetG()), tt)),
                    static_cast<BYTE>(kzfx::Lerp(60.0f, static_cast<float>(th.top.GetB()), tt))));
                Pen swBd(Color(255,
                    static_cast<BYTE>(kzfx::Lerp(62.0f, static_cast<float>(th.rim.GetR()), tt)),
                    static_cast<BYTE>(kzfx::Lerp(70.0f, static_cast<float>(th.rim.GetG()), tt)),
                    static_cast<BYTE>(kzfx::Lerp(88.0f, static_cast<float>(th.rim.GetB()), tt))), 1.0f);
                DrawRoundFilled(g, swX, swY, swW, swH, swH * 0.5f, swBg, &swBd);
                REAL kn = 18.0f * s;
                REAL knX = kzfx::Lerp(swX + 4.0f * s, swX + swW - kn - 4.0f * s, tt);
                SolidBrush knBr(Color(255, 250, 252, 255));
                g.FillEllipse(&knBr, knX, swY + 4.0f * s, kn, kn);
                std::wstring stLbl = isOn ? T(L"A\u00E7\u0131k") : T(L"Kapal\u0131");
                g.DrawString(stLbl.c_str(), -1, &optFont, RectF(swX - 86.0f * s, swY, 76.0f * s, swH), &sfRightMid, isOn ? &whiteBr : &mutedBr);
                pushRowHit(hid0, RectF(swX - 10.0f * s, swY - 6.0f * s, swW + 20.0f * s, swH + 12.0f * s));
            } else if (r.opts.size() <= 3) {
                REAL pillH = 34.0f * s, pillGap = 6.0f * s;
                REAL totW = std::min(ctrlRight - rowOptX, 248.0f * s);
                REAL pwEach = (totW - pillGap * static_cast<REAL>(r.opts.size() - 1)) / static_cast<REAL>(r.opts.size());
                REAL ox = ctrlRight - totW;
                REAL pyPill = midY - pillH * 0.5f;
                for (size_t oi = 0; oi < r.opts.size(); ++oi) {
                    int hid = HIT_KZ_OPT_BASE + (int)ri * 20 + (int)oi;
                    bool sel = (r.sel == (int)oi);
                    float hv = g_animUi.GetHover(hid);
                    if (sel) {
                        SolidBrush sb(th.top); Pen sp(th.rim, 1.0f);
                        DrawRoundFilled(g, ox, pyPill, pwEach, pillH, 7.0f * s, sb, &sp);
                        SolidBrush dt(Color(255, 255, 255, 255));
                        g.DrawString(ui::Ellipsize(g, r.opts[oi].label, optFont, pwEach - 8.0f * s).c_str(), -1, &optFont, RectF(ox, pyPill, pwEach, pillH), &sfCenter, &dt);
                    } else {
                        SolidBrush ob(Color(255, static_cast<BYTE>(28 + 12 * hv), static_cast<BYTE>(33 + 12 * hv), static_cast<BYTE>(44 + 16 * hv)));
                        Pen op(Color(255, static_cast<BYTE>(48 + 24 * hv), static_cast<BYTE>(55 + 24 * hv), static_cast<BYTE>(70 + 28 * hv)), 1.0f);
                        DrawRoundFilled(g, ox, pyPill, pwEach, pillH, 7.0f * s, ob, &op);
                        g.DrawString(ui::Ellipsize(g, r.opts[oi].label, optFont, pwEach - 8.0f * s).c_str(), -1, &optFont, RectF(ox, pyPill, pwEach, pillH), &sfCenter, &mutedBr);
                    }
                    pushRowHit(hid, RectF(ox, pyPill, pwEach, pillH));
                    ox += pwEach + pillGap;
                }
            } else {
                // Studio < Value > stepper with progress pips
                REAL stW = isStudioGfx ? 240.0f * s : 264.0f * s, stH = 38.0f * s;
                REAL stX = ctrlRight - stW, stY = midY - stH * 0.5f;
                SolidBrush stBg(Color(255, 26, 31, 42));
                Pen stBd(Color(255, 50, 58, 76), 1.0f);
                DrawRoundFilled(g, stX, stY, stW, stH, 8.0f * s, stBg, &stBd);
                REAL arrW = 36.0f * s;
                int hidP = HIT_KZ_STEP_PREV + (int)ri;
                int hidN = HIT_KZ_STEP_NEXT + (int)ri;
                float hvP = g_animUi.GetHover(hidP), hvN = g_animUi.GetHover(hidN);
                if (hvP > 0.04f) { SolidBrush hb(Color(static_cast<BYTE>(170 * hvP), 44, 52, 68)); ui::FillRound(g, stX + 2.0f * s, stY + 2.0f * s, arrW - 4.0f * s, stH - 4.0f * s, 6.0f * s, hb); }
                if (hvN > 0.04f) { SolidBrush hb(Color(static_cast<BYTE>(170 * hvN), 44, 52, 68)); ui::FillRound(g, stX + stW - arrW + 2.0f * s, stY + 2.0f * s, arrW - 4.0f * s, stH - 4.0f * s, 6.0f * s, hb); }
                Pen chP(hvP > 0.1f ? ui::kText : ui::kSub, 1.8f * s); chP.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
                Pen chN(hvN > 0.1f ? ui::kText : ui::kSub, 1.8f * s); chN.SetLineCap(LineCapRound, LineCapRound, DashCapFlat);
                ui::Chevron(g, stX + arrW * 0.5f, midY, 4.4f * s, chP, 1);
                ui::Chevron(g, stX + stW - arrW * 0.5f, midY, 4.4f * s, chN, 2);
                std::wstring valLbl = (r.sel >= 0 && r.sel < (int)r.opts.size()) ? r.opts[r.sel].label : L"-";
                g.DrawString(ui::Ellipsize(g, valLbl, optFont, stW - arrW * 2.0f - 8.0f * s).c_str(), -1, &optFont,
                             RectF(stX + arrW, stY + 1.0f * s, stW - arrW * 2.0f, stH - 12.0f * s), &sfCenter, &whiteBr);
                // Pips underneath value
                int nOpt = static_cast<int>(r.opts.size());
                REAL pW = std::min(16.0f * s, (stW - arrW * 2.0f - 20.0f * s) / std::max(1, nOpt) - 4.0f * s);
                REAL pGap = 4.0f * s;
                REAL pTot = nOpt * pW + (nOpt - 1) * pGap;
                REAL pxP = stX + (stW - pTot) * 0.5f;
                for (int k = 0; k < nOpt; ++k) {
                    SolidBrush pb(k == r.sel ? th.bright : Color(255, 58, 66, 84));
                    ui::FillRound(g, pxP, stY + stH - 8.0f * s, pW, 3.0f * s, 1.5f * s, pb);
                    pxP += pW + pGap;
                }
                pushRowHit(hidP, RectF(stX, stY, arrW, stH));
                pushRowHit(hidN, RectF(stX + stW - arrW, stY, arrW, stH));
            }
        } else if (r.kind == K_CHOICE) {
            REAL ox = (r.id == R_KEYS) ? (cx + 150.0f * s) : optX, oh = 34.0f * s;
            REAL pyPill = cy + 13.0f * s;
            for (size_t oi = 0; oi < r.opts.size(); ++oi) {
                RectF m;
                g.MeasureString(r.opts[oi].label.c_str(), -1, &optFont, PointF(0, 0), &m);
                REAL ow = std::max(m.Width + (r.id == R_KEYS ? 16.0f * s : 24.0f * s), r.id == R_KEYS ? 48.0f * s : 52.0f * s);
                if (ox + ow > ctrlRight) break;
                int hid = HIT_KZ_OPT_BASE + (int)ri * 20 + (int)oi;
                bool sel = (r.sel == (int)oi);
                float hv = g_animUi.GetHover(hid);
                if (sel) {
                    const ui::AccentTheme& th = ui::Theme();
                    SolidBrush sb(th.top);
                    Pen sp(th.rim, 1.0f);
                    DrawRoundFilled(g, ox, pyPill, ow, oh, 6.0f * s, sb, &sp);
                    SolidBrush dt(Color(255, 255, 255, 255));
                    g.DrawString(r.opts[oi].label.c_str(), -1, &optFont, RectF(ox, pyPill, ow, oh), &sfCenter, &dt);
                } else {
                    SolidBrush ob(Color(255, static_cast<BYTE>(28 + 10 * hv), static_cast<BYTE>(32 + 11 * hv), static_cast<BYTE>(42 + 15 * hv)));
                    Pen op(Color(255, static_cast<BYTE>(46 + 22 * hv), static_cast<BYTE>(52 + 22 * hv), static_cast<BYTE>(66 + 26 * hv)), 1.0f);
                    DrawRoundFilled(g, ox, pyPill, ow, oh, 6.0f * s, ob, &op);
                    g.DrawString(r.opts[oi].label.c_str(), -1, &optFont, RectF(ox, pyPill, ow, oh), &sfCenter, &mutedBr);
                }
                pushRowHit(hid, RectF(ox, pyPill, ow, oh));
                ox += ow + 7.0f * s;
            }
            if (r.id == R_KEYS) {
                std::wstring rst = T(L"Varsay\u0131lana S\u0131f\u0131rla");
                std::wstring fix = T(L"Tu\u015Flar\u0131 D\u00FCzelt");
                std::wstring app = S.bindAppendMode ? T(L"2. Tu\u015F: A\u00C7IK") : T(L"2. Tu\u015F Ekle");
                REAL rw = std::max(126.0f * s, ui::TextW(g, rst, optFont) + 18.0f * s);
                REAL fw = std::max(106.0f * s, ui::TextW(g, fix, optFont) + 18.0f * s);
                REAL aw = std::max(104.0f * s, ui::TextW(g, app, optFont) + 18.0f * s);
                REAL rx = ctrlRight - rw;
                if (ox + rw <= ctrlRight) {
                    ui::GhostBtn(g, HIT_KZ_BIND_RESET, rx, pyPill, rw, oh, rst, s);
                    rx -= (fw + 6.0f * s);
                }
                if (rx >= ox) {
                    ui::GhostBtn(g, HIT_KZ_BIND_REPAIR, rx, pyPill, fw, oh, fix, s);
                    rx -= (aw + 6.0f * s);
                }
                if (rx >= ox) {
                    if (S.bindAppendMode) {
                        const ui::AccentTheme& th = ui::Theme();
                        SolidBrush sb(th.top); Pen sp(th.rim, 1.0f);
                        DrawRoundFilled(g, rx, pyPill, aw, oh, 6.0f * s, sb, &sp);
                        SolidBrush dt(Color(255, 255, 255, 255));
                        g.DrawString(app.c_str(), -1, &optFont, RectF(rx, pyPill, aw, oh), &sfCenter, &dt);
                        g_hitZones.push_back({HIT_KZ_BIND_APPEND, RectF(rx, pyPill, aw, oh)});
                    } else {
                        ui::GhostBtn(g, HIT_KZ_BIND_APPEND, rx, pyPill, aw, oh, app, s);
                    }
                }
            }
        } else if (r.kind == K_TEXT) {
            REAL fw = std::min(380.0f * s, ctrlRight - optX), fh = 34.0f * s;
            REAL pyField = cy + 13.0f * s;
            bool foc = (S.focusRow == (int)ri);
            SolidBrush fb(Color(255, 11, 12, 15));
            Pen fp(foc ? ui::kGold : ui::kBorder, (foc ? 1.4f : 1.0f));
            DrawRoundFilled(g, optX, pyField, fw, fh, 6.0f * s, fb, &fp);
            std::wstring disp = r.text + ((foc && (GetTickCount64() / 500) % 2 == 0) ? L"|" : L"");
            g.DrawString(disp.c_str(), -1, &optFont, RectF(optX + 14.0f * s, pyField, fw - 28.0f * s, fh), &sfLeftMid, &whiteBr);
            pushRowHit(HIT_KZ_FIELD_BASE + (int)ri, RectF(optX, pyField, fw, fh));
        }
        cy += 68.0f * s;
    }

    if (useRowScroll) {
        g.Restore(listClip);
        if (S.tabScrollMax > 0) {
            REAL sbX = gfxListRight - 6.0f * s, sbY = listTop + 4.0f * s, sbH = listH - 8.0f * s;
            REAL thumbH = std::max(28.0f * s, sbH * listH / std::max(listH, totalRowH));
            REAL thumbY = sbY + (sbH - thumbH) * static_cast<REAL>(S.tabScroll) / static_cast<REAL>(S.tabScrollMax);
            SolidBrush trk(Color(255, 24, 27, 34)), thm(Color(255, 58, 65, 80));
            ui::FillRound(g, sbX, sbY, 4.0f * s, sbH, 2.0f * s, trk);
            ui::FillRound(g, sbX, thumbY, 4.0f * s, thumbH, 2.0f * s, thm);
        }
    }

    if (S.tab == T_KONTROL && S.ctrlView == 0) {
        struct BindVisRow {
            bool isHeader = false;
            const wchar_t* title = nullptr;
            int biL = -1;
            int biR = -1;
        };
        std::vector<BindVisRow> vrows;
        const wchar_t* lastCat = nullptr;
        for (int i = 0; i < static_cast<int>(S.binds.size()); ) {
            const wchar_t* cat = S.binds[i].category;
            if (cat != lastCat) {
                vrows.push_back({true, cat, -1, -1});
                lastCat = cat;
            }
            int biL = i++;
            int biR = (i < static_cast<int>(S.binds.size()) && S.binds[i].category == cat) ? i++ : -1;
            vrows.push_back({false, nullptr, biL, biR});
        }

        REAL gridX = cx, gridY = cy + 4.0f * s, gridW = contentRight - cx;
        REAL gridH = std::max(140.0f * s, by - gridY - 36.0f * s);
        SolidBrush gBg(Color(150, 9, 7, 18));
        Pen gBd(Color(44, 255, 255, 255), 1.0f * s);
        ui::FillRound(g, gridX, gridY, gridW, gridH, 8.0f * s, gBg);
        ui::StrokeRound(g, gridX, gridY, gridW, gridH, 8.0f * s, gBd);

        REAL pad = 12.0f * s, cellH = 34.0f * s, rowGap = 6.0f * s, colGap = 14.0f * s;
        REAL colW = (gridW - pad * 2 - colGap - 10.0f * s) * 0.5f;
        int visRows = std::max(1, static_cast<int>((gridH - pad * 2 + rowGap) / (cellH + rowGap)));
        int totalRows = static_cast<int>(vrows.size());
        S.bindTotalRows = totalRows;
        S.bindVisRows = visRows;
        S.bindScroll = std::max(0, std::min(S.bindScroll, std::max(0, totalRows - visRows)));

        Font capF(hf, std::max(9.2f, 9.6f * s), ds, UnitPoint);
        for (int rIdx = S.bindScroll; rIdx < std::min(totalRows, S.bindScroll + visRows); ++rIdx) {
            const BindVisRow& vr = vrows[rIdx];
            REAL rowY = gridY + pad + (rIdx - S.bindScroll) * (cellH + rowGap);
            if (vr.isHeader) {
                std::wstring catTitle = vr.title ? T(vr.title) : L"";
                ui::Text(g, catTitle, capF, gridX + pad, rowY + (cellH - capF.GetHeight(&g)) * 0.5f, cyanBr);
                REAL lineX = gridX + pad + 12.0f * s + ui::TextW(g, catTitle, capF);
                REAL lineRight = gridX + gridW - pad - 14.0f * s;
                if (lineRight > lineX + 12.0f * s) {
                    SolidBrush divBr(Color(255, 32, 36, 46));
                    g.FillRectangle(&divBr, lineX, rowY + cellH * 0.5f, lineRight - lineX, 1.0f);
                }
                continue;
            }
            const int pairIdx[2] = {vr.biL, vr.biR};
            for (int cIdx = 0; cIdx < 2; ++cIdx) {
                int bi = pairIdx[cIdx];
                if (bi < 0 || bi >= static_cast<int>(S.binds.size())) continue;
                const KeyBind& kb = S.binds[bi];
                REAL bx = gridX + pad + cIdx * (colW + colGap);
                int hid = HIT_KZ_BIND_BASE + bi;
                bool cap = (!kb.readOnly && S.bindCapture == bi);
                bool hov = (!kb.readOnly && g_hoverId == hid);
                bool mod = (!kb.readOnly && kb.cur != kb.loaded);

                SolidBrush cBg(cap ? Color(255, 38, 32, 24) : (hov ? ui::kSurfaceHi : Color(255, kb.readOnly ? 17 : 22, kb.readOnly ? 20 : 25, kb.readOnly ? 26 : 32)));
                Pen cBd(cap ? ui::kGold : (hov ? Color(255, 62, 68, 84) : (mod ? ui::kGoldDim : Color(255, 37, 41, 52))), (cap ? 1.4f : 1.0f));
                ui::FillRound(g, bx, rowY, colW, cellH, 6.0f * s, cBg);
                ui::StrokeRound(g, bx, rowY, colW, cellH, 6.0f * s, cBd);

                std::wstring actLab = ui::Ellipsize(g, T(kb.label), optFont, colW * 0.56f);
                g.DrawString(actLab.c_str(), -1, &optFont, RectF(bx + 12.0f * s, rowY, colW * 0.56f, cellH), &sfLeftMid, kb.readOnly ? &mutedBr : &whiteBr);

                bool isNone = (Lower(Trim(kb.cur)) == "none" || kb.cur.empty());
                std::wstring keyText = cap ? T(L"TU\u015EA BASIN...") : (isNone ? std::wstring(T(L"Yok")) : W(kb.cur));
                REAL pillW = std::max(88.0f * s, std::min(colW * 0.42f, ui::TextW(g, keyText, optFont) + 20.0f * s));
                REAL pillX = bx + colW - pillW - 7.0f * s, pillY = rowY + 4.0f * s, pillH = cellH - 8.0f * s;
                if (cap) {
                    SolidBrush kBg(Color(42, 223, 170, 98));
                    Pen kBd(ui::kGold, 1.2f);
                    ui::FillRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBg);
                    ui::StrokeRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBd);
                } else {
                    SolidBrush kBg(Color(255, 16, 18, 23));
                    Pen kBd(mod ? ui::kGoldDim : Color(255, 48, 53, 66), 1.0f);
                    ui::FillRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBg);
                    ui::StrokeRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBd);
                }
                g.DrawString(keyText.c_str(), -1, &optFont, RectF(pillX, pillY, pillW, pillH), &sfCenter, cap ? &cyanBr : ((kb.readOnly || isNone) ? &mutedBr : &whiteBr));
                if (!kb.readOnly) g_hitZones.push_back({hid, RectF(bx, rowY, colW, cellH)});
            }
        }
        if (totalRows > visRows) {
            REAL sbX = gridX + gridW - 8.0f * s, sbY = gridY + pad, sbH = gridH - pad * 2;
            REAL thumbH = std::max(24.0f * s, sbH * visRows / totalRows);
            REAL thumbY = sbY + (sbH - thumbH) * S.bindScroll / std::max(1, totalRows - visRows);
            SolidBrush trk(Color(255, 24, 27, 34)), thm(Color(255, 58, 65, 80));
            ui::FillRound(g, sbX, sbY, 4.0f * s, sbH, 2.0f * s, trk);
            ui::FillRound(g, sbX, thumbY, 4.0f * s, thumbH, 2.0f * s, thm);
        }
        std::wstring hintBar = (S.bindCapture >= 0)
            ? T(L"Tu\u015Fa veya fare tekerine bas  \u2022  Delete: Temizle  \u2022  Shift+Tu\u015F: 2. Tu\u015F Ekle  \u2022  ESC: \u0130ptal")
            : T(L"Sol t\u0131k: De\u011Fi\u015Ftir  \u2022  Sa\u011F t\u0131k: Varsay\u0131lana d\u00F6n  \u2022  Tekerlek: Listeyi kayd\u0131r  \u2022  F10: Oyun i\u00E7inde canl\u0131 d\u00FCzenle");
        g.DrawString(hintBar.c_str(), -1, &infoFont, PointF(cx, gridY + gridH + 8.0f * s), S.bindCapture >= 0 ? &cyanBr : &mutedBr);
    }

    bool anyChange = AnyChange();
    ui::GhostBtn(g, HIT_KZ_BACK, bxBack, by, bwBack, bh, anyChange ? T(L"VAZGE\u00C7") : T(L"GER\u0130"), s);
    ui::PrimaryBtn(g, HIT_KZ_SAVE, bxSave, by, bwSave, bh, T(L"AYARLARI KAYDET"), s, false, anyChange);
    if (anyChange) g.DrawString(T(L"Kaydedilmemi\u015F de\u011Fi\u015Fiklikler var"), -1, &hintFont, PointF(cx, by + 13.0f * s), &pinkBr);
}

// Ayarlar ekranindaki tiklama. true: ayarlardan cikildi
static bool SettingsClick(HWND hwnd, int act) {
    using namespace kz;
    if (act >= HIT_KZ_MOD_BASE && act < HIT_KZ_MOD_BASE + 256) {
        ToggleMod(act - HIT_KZ_MOD_BASE);
        S.focusRow = -1;
        return false;
    }
    if (act >= HIT_KZ_BIND_BASE && act < HIT_KZ_MOD_BASE) {
        int bi = act - HIT_KZ_BIND_BASE;
        if (bi >= 0 && bi < (int)S.binds.size() && !S.binds[bi].readOnly) {
            S.bindCapture = (S.bindCapture == bi) ? -1 : bi;
        }
        S.focusRow = -1;
        return false;
    }
    S.bindCapture = -1;
    if (act >= HIT_KZ_CTRL_VIEW && act < HIT_KZ_CTRL_VIEW + 2) {
        S.ctrlView = act - HIT_KZ_CTRL_VIEW;
        S.tabScroll = 0;
        S.tabScrollMax = 0;
        return false;
    }
    if (act == HIT_KZ_BIND_APPEND) {
        S.bindAppendMode = !S.bindAppendMode;
        ShowToast(S.bindAppendMode
            ? T(L"2. Tu\u015F Ekle modu a\u00E7\u0131k: yeni tu\u015F mevcut tu\u015Fun yan\u0131na eklenir")
            : T(L"Tu\u015F De\u011Fi\u015Ftir modu: yeni tu\u015F eskisinin yerini al\u0131r"));
        return false;
    }
    if (act == HIT_KZ_BIND_REPAIR) {
        RepairBindsInLauncher();
        ShowToast(T(L"Eksik ve bozuk tu\u015Flar d\u00FCzeltildi \u2014 KAYDET ile uygula"));
        return false;
    }
    if (act == HIT_KZ_BIND_RESET) {
        std::string curProf = SelVal(R_KEYS);
        if (curProf.empty()) curProf = "kozmos-ozel";
        ResetBindsToDefault(curProf);
        ShowToast(T(L"Varsay\u0131lan tu\u015Flar y\u00FCklendi: KAYDET ile uygula"));
        return false;
    }
    if (act >= HIT_KZ_SYS_LEVEL && act < HIT_KZ_SYS_LEVEL + 4) { S.sysLevel = act - HIT_KZ_SYS_LEVEL; return false; }
    if (act >= HIT_KZ_SYS_MODE && act < HIT_KZ_SYS_MODE + 2) { S.sysMode = act - HIT_KZ_SYS_MODE; S.rec = kzsc::Recommend(S.hw, S.sysMode); return false; }
    if (act == HIT_KZ_SYS_APPLY) { ApplyRecommended(); return false; }
    if (act >= HIT_KZ_SYS_VIEW && act < HIT_KZ_SYS_VIEW + 2) {
        S.sysView = act - HIT_KZ_SYS_VIEW;
        if (S.sysView == 1 && !S.diagStarted) StartDiag(hwnd, kzd::OP_CHECK);
        return false;
    }
    if (act == HIT_KZ_DIAG_RECHECK) { StartDiag(hwnd, kzd::OP_CHECK); return false; }
    if (act >= HIT_KZ_DIAG_BTN && act < HIT_KZ_DIAG_BTN + kzd::D__COUNT * 4) {
        DiagClick(hwnd, (act - HIT_KZ_DIAG_BTN) / 4, (act - HIT_KZ_DIAG_BTN) % 4);
        return false;
    }
    if (act >= HIT_KZ_PRESET_TILE && act < HIT_KZ_PRESET_TILE + 5) {
        int tile = act - HIT_KZ_PRESET_TILE;
        bool isNvRtx = (S.hw.vendor == 0x10DE && S.hw.rtxGen >= 20);
        if (Row* pr = FindRow(R_PRESET)) pr->sel = tile;
        if (tile < 4) {
            OnTierPicked(tile);
            if (tile == 0) {
                if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, "120");
                if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, "performance");
                if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, isNvRtx ? "4x" : "2x");
                if (Row* r = FindRow(R_TEXDETAIL)) r->sel = OptIndex(*r, "1 level down");
            } else if (tile == 1) {
                if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, "120");
                if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, "performance");
                if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, isNvRtx ? "3x" : "2x");
            } else if (tile == 2) {
                if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, "60");
                if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, "balanced");
                if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, "2x");
            } else if (tile == 3) {
                if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, "60");
                if (Row* r = FindRow(R_UPMODE)) r->sel = OptIndex(*r, "quality");
                if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, "2x");
            }
        }
        return false;
    }
    if (act == HIT_KZ_QUICK_FLUID || act == HIT_KZ_QUICK_QUAL || act == HIT_KZ_RESET_GRAPHICS) {
        int sm = (act == HIT_KZ_QUICK_FLUID) ? 0 : (act == HIT_KZ_QUICK_QUAL ? 2 : 1);
        S.sysMode = (act == HIT_KZ_QUICK_FLUID) ? 1 : 0;
        OnSimpleModePicked(sm);
        if (Row* r = FindRow(R_SIMPLE_MODE)) r->sel = sm;
        ShowToast(act == HIT_KZ_QUICK_FLUID ? T(L"Ak\u0131c\u0131l\u0131k \u00F6nerisi y\u00FCklendi \u2014 Kaydet ile uygula")
                : (act == HIT_KZ_QUICK_QUAL ? T(L"Kalite \u00F6nerisi y\u00FCklendi \u2014 Kaydet ile uygula")
                                            : T(L"Grafik ayarlar\u0131 s\u0131f\u0131rland\u0131 \u2014 Kaydet ile uygula")));
        return false;
    }
    if ((act >= HIT_KZ_STEP_PREV && act < HIT_KZ_STEP_PREV + 100) ||
        (act >= HIT_KZ_STEP_NEXT && act < HIT_KZ_STEP_NEXT + 100)) {
        bool isNext = (act >= HIT_KZ_STEP_NEXT);
        int ri = act - (isNext ? HIT_KZ_STEP_NEXT : HIT_KZ_STEP_PREV);
        if (ri >= 0 && ri < (int)S.rows.size() && !S.rows[ri].opts.empty()) {
            Row& r = S.rows[ri];
            int n = static_cast<int>(r.opts.size());
            int cur = (r.sel >= 0 && r.sel < n) ? r.sel : 0;
            r.sel = (cur + (isNext ? 1 : n - 1)) % n;
            if (r.tab == T_GRAFIK && r.id != R_PRESET && r.id != R_SIMPLE_MODE) {
                if (Row* pr = FindRow(R_PRESET)) pr->sel = 4;
            }
            if (r.id == R_ACCENT) { ui::SetAccentByName(r.opts[r.sel].value); BuildBgCaches(hwnd); }
        }
        return false;
    }
    if (act >= HIT_KZ_ACTION_BASE) {
        int ri = (act - HIT_KZ_ACTION_BASE) / 8, ai = (act - HIT_KZ_ACTION_BASE) % 8;
        if (ri >= 0 && ri < (int)S.rows.size() && ai < (int)S.rows[ri].actions.size()) DoAction(hwnd, S.rows[ri].actions[ai].first);
        return false;
    }
    if (act >= HIT_KZ_OPT_BASE) {
        int ri = (act - HIT_KZ_OPT_BASE) / 20, oi = (act - HIT_KZ_OPT_BASE) % 20;
        if (ri >= 0 && ri < (int)S.rows.size() && oi < (int)S.rows[ri].opts.size()) {
            Row& r = S.rows[ri];
            r.sel = oi;
            if (r.id == R_SIMPLE_MODE) OnSimpleModePicked(oi);
            if (r.id == R_PRESET) OnTierPicked(oi);
            if (r.tab == T_GRAFIK && r.id != R_PRESET && r.id != R_SIMPLE_MODE) {
                if (Row* pr = FindRow(R_PRESET)) pr->sel = 4;
            }
            if (r.id == R_ACCENT) { ui::SetAccentByName(r.opts[r.sel].value); BuildBgCaches(hwnd); }
            if (r.id == R_KEYS) LoadBindsFromProfile(r.opts[oi].value, false);
            if (r.id == R_ACCENT) { ui::SetAccentByName(r.opts[oi].value); BuildBgCaches(hwnd); }
        }
        S.focusRow = -1;
        return false;
    }
    if (act >= HIT_KZ_FIELD_BASE) {
        int ri = act - HIT_KZ_FIELD_BASE;
        if (ri >= 0 && ri < (int)S.rows.size() && S.rows[ri].kind == K_TEXT) S.focusRow = ri;
        return false;
    }
    if (act >= HIT_KZ_TAB_BASE) {
        int t = act - HIT_KZ_TAB_BASE;
        if (t >= 0 && t < T__COUNT) {
            S.tab = (Tab)t; S.focusRow = -1; S.tabScroll = 0; S.tabScrollMax = 0;
            g_animUi.TriggerPageTransition();
        }
        return false;
    }
    if (act == HIT_KZ_SAVE) {
        std::wstring err;
        int n = Save(err);
        if (n < 0) ShowToast(T(L"Kaydedilemedi: ") + err);
        else ShowToast(n ? T(L"Ayarlar kaydedildi \u2714") : T(L"De\u011Fi\u015Fiklik yok"));
        return false;
    }
    if (act == HIT_KZ_BACK) return true;
    return false;
}

static void SettingsChar(wchar_t ch) {
    using namespace kz;
    if (S.focusRow < 0 || S.focusRow >= (int)S.rows.size()) return;
    Row& r = S.rows[S.focusRow];
    if (r.kind != K_TEXT) return;
    if (ch == L'\b') { if (!r.text.empty()) r.text.pop_back(); return; }
    if (ch < 32) return;
    if ((int)r.text.size() >= r.maxLen) return;
    if (r.charset == 1 && !(ch >= L'0' && ch <= L'9')) return;
    if (r.charset == 2 && !((ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || ch == L'.' || ch == L'-' || ch == L':')) return;
    if (r.charset == 0 && (ch == L'=' || ch == L'\r' || ch == L'\n')) return;
    r.text.push_back(ch);
}
