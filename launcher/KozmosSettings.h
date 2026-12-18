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

#ifndef KOZMOS_VERSION
#define KOZMOS_VERSION L"1.0.4"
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
    L"S\x0130STEM", L"GRAF\x0130K", L"EKRAN", L"KONTROLLER", L"CO-OP", L"OYUN & MODLAR", L"G\x00DCNCELLEME", L"DESTEK"};

enum RowId {
    R_SIMPLE_MODE, R_PRESET, R_FPS, R_UPSCALER, R_UPMODE, R_FG, R_FGEN, R_TEXDETAIL, R_DOF, R_HEAT, R_VIG,
    R_AMD_SAFE, R_AMD_GLASS, R_AMD_ALIAS, R_AMD_RDNA,
    R_NR, R_NRSCALE, R_RR, R_FWARP, R_HDR, R_NVRT,
    R_RES, R_DISPLAY, R_CONSOLE, R_STREAM, R_INTRO,
    R_KEYS,
    R_COOP, R_NICK, R_HOST, R_PORT, R_PVP, R_TRAFFIC,
    R_UI_SFX, R_GAMEDIR, R_RPF, R_MODS, R_SAVES,
    R_UPD_DISCORD, R_UPD_PKG, R_UPD_INFO, R_UPD_AUTO, R_UPD_CHANNEL,
    R__COUNT
};
enum RowKind { K_CHOICE, K_TEXT, K_INFO };
enum Action {
    A_NONE, A_PICK_GAMEDIR, A_UPD_CHECK, A_UPD_NOW, A_UPD_ROLLBACK, A_OPEN_LOGS, A_OPEN_FOLDER, A_OPEN_DISCORD,
    A_PKG_INSTALL, A_PKG_ROLLBACK, A_PKG_RESTART, A_PKG_FOLDER, A_GH_CHECK, A_GH_UPDATE,
    A_MOD_T0, A_MOD_T1, A_MOD_T2, A_MOD_T3, A_MOD_T4, A_MOD_ADD, A_MOD_REFRESH, A_MODS_FOLDER,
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

// Kalite paketleri: VODKA settings.ini [untested] anahtarlari (dusuk, orta, yuksek, ultra)
struct TierKV { const char* k; const char* v[4]; };
static const TierKV kTier[] = {
    {"directional_shadow_quality", {"low", "medium", "high", "ultra"}},
    {"global_illumination_quality", {"low", "medium", "high", "ultra"}},
    {"lighting_quality", {"low", "medium", "high", "ultra"}},
    {"local_shadow_quality", {"low", "medium", "high", "ultra"}},
    {"mirror_quality", {"low", "medium", "high", "high"}},
    {"particle_quality", {"low", "medium", "high", "ultra"}},
    {"reflection_quality", {"low", "medium", "high", "ultra"}},
    {"shadow_soft_shadows", {"medium", "medium", "high", "high"}},
    {"tessellation", {"low", "medium", "high", "ultra"}},
    {"tree_quality", {"low", "medium", "high", "high"}},
    {"volumetrics_quality", {"low", "medium", "high", "ultra"}},
    {"water_quality", {"low", "medium", "high", "ultra"}},
    {"decal_quality", {"low", "medium", "high", "ultra"}},
    {"bvh_quality", {"low", "low", "medium", "high"}},
    {"rt_directional_shadows", {"low", "medium", "high", "high"}},
    {"rt_local_shadows", {"low", "medium", "high", "high"}},
    {"rt_dynamic_shadows", {"off", "off", "default", "on"}},
    {"directional_screen_space_shadow_quality", {"0", "0", "0", "0"}},
    {"world_height_shadow_quality", {"0", "0", "0", "0"}},
    {"grass_lod", {"0.5", "0.75", "1", "1.5"}},
    {"lod_scale", {"0.5", "0.75", "1", "1.5"}},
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

struct State {
    Paths p;
    std::vector<Row> rows;
    Tab tab = T_GRAFIK;
    int focusRow = -1;
    std::vector<KeyBind> binds;
    int bindCapture = -1;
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
    int sysLevel = 1;
    int sysMode = 0;
    int sysView = 0;             // 0 puan & oneri, 1 PC tanilama
    kzd::Result diag;
    bool diagBusy = false, diagStarted = false;
    ULONGLONG clearArmUntil = 0;  // TEMIZLE iki adimli onay
    std::vector<ModItem> mods;
    bool pkgRestart = false;
    kzgh::ReleaseInfo ghRel;
    bool ghBusy = false;
    bool ghChecked = false;
    std::wstring ghBusyText;
    bool ghInstalling = false;
    int ghPct = 0;
    std::wstring ghPhase;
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
        else if (S.ghRel.ok && S.ghRel.updateAvailable && !S.ghRel.zipUrl.empty()) st = T(L"YEN\x0130 S\x00DCR\x00DCM HAZIR: v") + W(S.ghRel.version);
        else if (S.ghRel.ok && S.ghRel.updateAvailable) st = T(L"Yeni s\x00FCr\x00FCm v") + W(S.ghRel.version) + T(L" (GitHub'da mevcut)");
        else if (S.ghRel.ok) st = T(L"G\x00FCncel \x2714");
        else if (S.ghChecked && !S.ghRel.error.empty()) st = T(L"Kontrol edilemedi");
        else st = T(L"Kontrol ediliyor...");
        pk->lines.push_back(T(L"Kurulu Kozmos:  v") + ver + L"   \x2022   " + st + (canRb ? T(L"   \x2022  Geri al\x0131nabilir") : std::wstring()));
        pk->lines.push_back(T(L"G\x00FCncellemeler GitHub'dan tek t\x0131kla indirilir (SHA-256 do\x011Frulan\x0131r, eski dosyalar yedeklenir)."));
        pk->actions.clear();
        if (S.pkgRestart) pk->actions.push_back({A_PKG_RESTART, T(L"LAUNCHER'I YEN\x0130" L"DEN BA\x015ELAT")});
        if (!S.ghBusy && S.ghRel.ok && S.ghRel.updateAvailable && !S.ghRel.zipUrl.empty()) {
            pk->actions.push_back({A_GH_UPDATE, T(L"G\x0130THUB'DAN G\x00DCNCELLE (v") + W(S.ghRel.version) + L")"});
        }
        if (!S.ghBusy) pk->actions.push_back({A_GH_CHECK, T(L"G\x00DCNCELLEME KONTROL ET")});
        pk->actions.push_back({A_PKG_INSTALL, T(L"ELLE PAKET SE\x00C7")});
        if (canRb) pk->actions.push_back({A_PKG_ROLLBACK, T(L"SON KURULUMU GER\x0130 AL")});
        pk->actions.push_back({A_PKG_FOLDER, T(L"YEDEK KLAS\x00D6R\x00DC")});
    }
    Row* dsc = FindRow(R_UPD_DISCORD);
    if (dsc) {
        dsc->lines.clear();
        dsc->lines.push_back(T(L"G\x00FCncel Kozmos Launcher s\x00FCr\x00FCmleri, T\x00FCrk\x00E7" L"e dublaj duyurular\x0131 ve proje deste\x011Fi Discord sunucumuzdan payla\x015F\x0131l\x0131r (discord.gg/xC7tJPDtSa)."));
        dsc->lines.push_back(T(L"Projenin b\x00FCt\x00E7" L"e ve dublaj s\x00FCreci hakk\x0131nda ayr\x0131nt\x0131l\x0131 bilgi i\x00E7in DESTEK sekmesine bakabilirsiniz."));
        dsc->actions = {{A_OPEN_DISCORD, T(L"DISCORD'A KATIL")}};
    }
    Row* info = FindRow(R_UPD_INFO);
    if (info && IsKozmosCore()) {
        // Kozmos'un kendi derledigi cekirdek: resmi surum indirilmez, guncellemeler Kozmos paketiyle gelir
        info->lines.clear();
        info->lines.push_back(T(L"Kurulu \x00C7" L"ekirdek:  v") + W(KozmosCoreVersion()) + T(L"   \x2022  Kozmos derlemesi"));
        info->lines.push_back(T(L"\x00C7" L"ekirdek g\x00FCncellemeleri Kozmos g\x00FCncelleme paketiyle gelir. Kaynak kodu ve lisans: kozmos\\licenses\\cekirdek"));
        info->actions.clear();
        info->actions.push_back({A_OPEN_LOGS, T(L"LOG KLAS\x00D6R\x00DC")});
    } else if (info) {
        info->lines.clear();
        std::wstring chName = (Lower(U8(S.updChannel)) == "stable") ? T(L"Onayl\x0131 (arkada\x015F kanal\x0131)") : T(L"En Yeni (test kanal\x0131)");
        info->lines.push_back(T(L"Kurulu \x00C7" L"ekirdek:  v") + (S.updInstalled.empty() ? std::wstring(L"?") : S.updInstalled) + T(L"     Kanal: ") + chName);
        std::wstring durum;
        if (S.updBusy) durum = S.updBusyText;
        else if (S.updAvailable) durum = T(L"YEN\x0130 S\x00DCR\x00DCM HAZIR: v") + S.updTarget;
        else if (!S.updTarget.empty()) durum = T(L"G\x00FCncel (en son: v") + S.updTarget + L")";
        else durum = S.updMessage.empty() ? T(L"Hen\x00FCz kontrol edilmedi") : S.updMessage;
        info->lines.push_back(T(L"Durum:  ") + durum + (S.updLastCheck.empty() ? L"" : (T(L"     Son kontrol: ") + S.updLastCheck)));
        if (!S.updLogTail.empty()) {
            size_t a2 = 0;
            while (a2 < S.updLogTail.size()) {
                size_t b2 = S.updLogTail.find(L'\n', a2);
                if (b2 == std::wstring::npos) b2 = S.updLogTail.size();
                if (b2 > a2) info->lines.push_back(L"\x2022 " + S.updLogTail.substr(a2, b2 - a2));
                a2 = b2 + 1;
            }
        }
        info->actions.clear();
        if (Exists(S.p.updExe)) {
            info->actions.push_back({A_UPD_CHECK, T(L"\x015E\x0130MD\x0130 KONTROL ET")});
            if (S.updAvailable) info->actions.push_back({A_UPD_NOW, T(L"G\x00DCNCELLE (v") + S.updTarget + L")"});
            info->actions.push_back({A_UPD_ROLLBACK, T(L"\x00D6NCEK\x0130 S\x00DCR\x00DCME D\x00D6N")});
        } else {
            info->lines.push_back(T(L"KozmosUpdater.exe bulunamad\x0131 (kozmos klas\x00F6r\x00FC)."));
        }
        info->actions.push_back({A_OPEN_LOGS, T(L"LOG KLAS\x00D6R\x00DC")});
    }
}

// ------------------------------------------------------------------ mod yoneticisi (OYUN & MODLAR)
// .asi eklentileri ".asi" <-> ".asi.off" adlandirmasiyla acilip kapatilir (oyun kapaliyken).
// Kilitli: KozmosRpfMods (dublaj baglantisi), ViceHook (menu yukleyicisi), KozmosDubDemo (dublaj), KozmosCoop (CO-OP sekmesi).
static bool EndsWithI(const std::wstring& s, const wchar_t* e) {
    size_t k = wcslen(e);
    return s.size() >= k && _wcsicmp(s.c_str() + s.size() - k, e) == 0;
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
        else if (!_wcsicmp(m.name.c_str(), L"ViceHook")) { m.locked = true; m.note = T(L"men\x00FC y\x00FCkleyici"); }
        else if (!_wcsicmp(m.name.c_str(), L"KozmosDubDemo")) { m.locked = true; m.note = T(L"dublaj"); }
        else if (!_wcsicmp(m.name.c_str(), L"KozmosCoop")) { m.locked = true; m.note = T(L"CO-OP sekmesi"); }
        bool dup = false;
        for (auto& x : v) if (!_wcsicmp(x.name.c_str(), m.name.c_str()) && !_wcsicmp(x.ext.c_str(), m.ext.c_str())) { dup = true; if (m.on) x = m; }
        if (!dup) v.push_back(m);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    auto rank = [](const ModItem& m) {
        if (!_wcsicmp(m.name.c_str(), L"KozmosMenu")) return 0;
        if (!_wcsicmp(m.name.c_str(), L"KozmosKeys")) return 1;
        if (!_wcsicmp(m.name.c_str(), L"KozmosSpotify")) return 2;
        if (!_wcsicmp(m.name.c_str(), L"Florinida FR")) return 3;
        return m.locked ? 5 : 4;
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
    if (!_wcsicmp(n.c_str(), L"KozmosMenu")) n = T(L"Kozmos Men\x00FC (F4 / F10)");
    else if (!_wcsicmp(n.c_str(), L"KozmosKeys")) n = T(L"Kozmos Tu\x015Flar");
    else if (!_wcsicmp(n.c_str(), L"KozmosSpotify")) n = L"Kozmos M\x00FC" L"zik (Home)";
    else if (!_wcsicmp(n.c_str(), L"Florinida FR")) n = T(L"Kozmos Polis Modu (T)");
    return n;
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
    r->lines.push_back(nT ? T(L"Bir moda t\x0131kla: an\x0131nda a\x00E7\x0131l\x0131r / kapan\x0131r (oyun kapal\x0131yken; sonraki a\x00E7\x0131l\x0131\x015Fta ge\x00E7" L"erli).")
                          : T(L"A\x00E7\x0131l\x0131p kapat\x0131labilen eklenti yok."));
    if (!locked.empty()) r->lines.push_back(T(L"Kilitli:  ") + locked);
    r->actions.push_back({A_MOD_ADD, T(L"+ MOD EKLE")});
    r->actions.push_back({A_MOD_REFRESH, T(L"YEN\x0130LE")});
    r->actions.push_back({A_MODS_FOLDER, T(L"MODS KLAS\x00D6R\x00DC")});
}
static void ToggleMod(int slot) {
    int nT = 0;
    for (auto& m : S.mods) {
        if (m.locked) continue;
        if (nT++ != slot) continue;
        if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\x00E7\x0131kken eklenti de\x011Fi\x015Ftirilemez")); return; }
        std::wstring md = S.p.base + L"\\mods\\";
        std::wstring on = md + m.name + m.ext, off = on + L".off";
        BOOL ok = m.on ? MoveFileExW(on.c_str(), off.c_str(), MOVEFILE_REPLACE_EXISTING) : MoveFileExW(off.c_str(), on.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (ok) ShowToast(ModLabel(m) + (m.on ? T(L": kapat\x0131ld\x0131") : T(L": a\x00E7\x0131ld\x0131")));
        else ShowToast(T(L"Eklenti de\x011Fi\x015Ftirilemedi"));
        RefreshMods();
        return;
    }
}
static void AddModFile(HWND hwnd) {
    if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\x00E7\x0131kken eklenti de\x011Fi\x015Ftirilemez")); return; }
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) return;
    COMDLG_FILTERSPEC fs[2] = {{L"Oyun Modlari (*.asi;*.dll)", L"*.asi;*.dll"}, {L"Tum Dosyalar (*.*)", L"*.*"}};
    dlg->SetFileTypes(2, fs);
    DWORD o = 0;
    dlg->GetOptions(&o);
    dlg->SetOptions(o | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_ALLOWMULTISELECT);
    dlg->SetTitle(T(L"Eklenti se\x00E7 (.asi / .dll)"));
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
        if (j.phase == 1) st = T(L"do\x011Frulan\x0131yor...");
        else if (j.phase == 2) st = T(L"kuruluyor...");
        else if (tot) { swprintf(b, 96, L"%d%%  (%llu / %llu MB)", (int)(got * 100 / tot), got >> 20, tot >> 20); st = std::wstring(T(L"indiriliyor ")) + b; }
        else { swprintf(b, 96, L"%llu MB", got >> 20); st = std::wstring(T(L"indiriliyor ")) + b; }
    } else if (kzrt::Installed(p, S.p.base)) {
        st = T(L"\x2714 kurulu");
    } else if (j.state == 3) {
        std::lock_guard<std::mutex> lk(j.m);
        st = std::wstring(T(L"\x2716 kurulamad\x0131: ")) + j.err;
    } else {
        st = std::wstring(T(L"kurulu de\x011Fil")) + L" (" + size + L")";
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
        r->lines.push_back(RtLine(kzrt::P_RR, T(L"I\x015F\x0131n Yeniden Olu\x015Fturma"), L"~70 MB"));
    } else {
        r->lines.push_back(RtLine(kzrt::P_CORE_AMD, T(L"FSR + XeSS (XeFG)"), L"~35 MB"));
        r->lines.push_back(T(L"AMD / Intel önerisi: Ölçekleyici ve Kare Üretici için XeSS + XeFG (2X), FSR FG takılmalarını önler."));
    }
    r->lines.push_back(T(L"Resmi yay\x0131n adreslerinden indirilir ve SHA-256 ile do\x011Frulan\x0131r."));
    r->actions.clear();
    if (canMultiFg && !kzrt::Busy(kzrt::P_CORE_DLSS) && (!kzrt::Installed(kzrt::P_CORE_DLSS, S.p.base) || Exists(S.p.base + L"\\vodka\\dxgi.dll"))) {
        r->actions.push_back({A_RT_CORE, T(L"DLSS / STREAMLINE KUR")});
    }
    if (!kzrt::Busy(kzrt::P_CORE_AMD) && !kzrt::Installed(kzrt::P_CORE_AMD, S.p.base)) {
        r->actions.push_back({A_RT_AMD, T(L"FSR + XeSS KUR")});
    }
    if (canMultiFg && !kzrt::Busy(kzrt::P_NR) && !kzrt::Installed(kzrt::P_NR, S.p.base)) r->actions.push_back({A_RT_NR, T(L"DLSS 5 MODEL\x0130N\x0130 \x0130ND\x0130R")});
    if (canMultiFg && !kzrt::Busy(kzrt::P_RR) && !kzrt::Installed(kzrt::P_RR, S.p.base)) r->actions.push_back({A_RT_RR, T(L"I\x015EIN YEN\x0130" L"DEN OLU\x015ETURMA \x0130ND\x0130R")});
}
static void StartRuntime(kzrt::Pkg p) {
    if (kzd::GameRunning()) { ShowToast(T(L"Oyun a\x00E7\x0131kken bile\x015F" L"en kurulamaz")); return; }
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
    r->lines.push_back(T(L"Aktif profil:  ") + prof + L"   \x2022  " + cnt + (v.empty() ? std::wstring() : (T(L"   \x2022  Son: ") + StampLabel(v[0]))));
    r->lines.push_back(T(L"Geri y\x00FCkleme mevcut kayd\x0131 silmez: \x00F6nceki durum yeni bir profil olarak eklenir."));
    r->actions = {{A_SAVES_BACKUP, T(L"\x015E\x0130MD\x0130 YEDEKLE")}, {A_SAVES_RESTORE, T(L"\x00D6NCEK\x0130 DURUMU GER\x0130 Y\x00DCKLE")}, {A_SAVES_FOLDER, T(L"YEDEK KLAS\x00D6R\x00DC")}};
}
static void SavesBackupNow() {
    if (g_activeProfile.empty()) { ShowToast(T(L"Aktif profil yok")); return; }
    SyncLiveToProfile(g_activeProfile);
    std::wstring prof = g_kozSavesDir + L"\\" + g_activeProfile;
    std::wstring src = kzs::HasStory(prof) ? prof : g_savesLiveDir;
    auto before = SaveBackups();
    bool ok = kzs::Backup(src, g_backupRoot, g_activeProfile, 5);
    auto after = SaveBackups();
    if (!ok) ShowToast(T(L"Yedeklenecek hik\x00E2ye kayd\x0131 yok"));
    else if (!after.empty() && (before.empty() || after[0] != before[0])) ShowToast(T(L"Kay\x0131t yedeklendi \x2714"));
    else ShowToast(T(L"Yedek zaten g\x00FCncel \x2714"));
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
        if (!kzs::CopyTree(bd, dst) || !kzs::HasStory(dst)) { kzs::DeleteTree(dst); ShowToast(T(L"Yedek geri y\x00FCklenemedi")); return; }
        LoadProfiles();
        ShowToast(T(L"\x00D6nceki durum yeni profil olarak eklendi: ") + name);
        return;
    }
    ShowToast(T(L"Geri y\x00FCklenecek farkl\x0131 bir yedek yok"));
}

static void RefreshGameInfo() {
    Row* g = FindRow(R_GAMEDIR);
    if (g) {
        std::wstring gd = ReadGameDir();
        bool ok = !gd.empty() && Exists(gd + L"\\game_scarlett_master.exe");
        g->lines.clear();
        g->lines.push_back(T(L"Klas\x00F6r:  ") + (gd.empty() ? std::wstring(T(L"(se\x00E7ilmedi)")) : gd));
        g->lines.push_back(ok ? T(L"\x2714 game_scarlett_master.exe bulundu") : T(L"\x2716 game_scarlett_master.exe bu klas\x00F6rde yok!"));
        g->actions = {{A_PICK_GAMEDIR, T(L"KLAS\x00D6R SE\x00C7")}, {A_OPEN_FOLDER, T(L"KOZMOS KLAS\x00D6R\x00DC")}};
    }
    Row* r = FindRow(R_RPF);
    if (r) {
        std::string ini = ReadAll(S.p.rpfIni);
        std::wstring rpfDir = W(IniGet(ini, "rpf_dir"));
        bool dllOn = Exists(S.p.rpfDll), dllOff = Exists(S.p.rpfDllOff);
        r->lines.clear();
        r->lines.push_back(dllOn ? T(L"\x2714 KozmosRpfMods.dll etkin")
                                 : (dllOff ? T(L"\x2022 KozmosRpfMods.dll ge\x00E7ici devre d\x0131\x015F\x0131 (Orijinal ses)")
                                           : T(L"\x2716 KozmosRpfMods.dll yok")));
        if (rpfDir.empty()) r->lines.push_back(T(L"RPF mod klas\x00F6r\x00FC ayarlanmam\x0131\x015F (KozmosRpfMods.ini)"));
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
            r->lines.push_back(T(L"RPF / Dublaj klas\x00F6r\x00FC:  ") + rpfDir + (d ? T(L"   \x2714 eri\x015Filebilir") : T(L"   \x2716 bulunamad\x0131")) +
                               (np ? T(L"   \x2022  Paketler: ") + packs : std::wstring()));
        }
        if (!HasFullDubArchive() && S.dubMod != "full") {
            r->lines.push_back(T(L"Prolog Demo aktif: A\x00E7\x0131l\x0131\x015F sahneleri T\x00FCrk\x00E7" L"e seslidir; tam s\x00FCr\x00FCm deste\x011Fi i\x00E7in Discord'a bekleriz."));
        } else {
            r->lines.push_back(T(L"Bu klas\x00F6re launcher hi\x00E7" L"bir \x015F" L"ey yazmaz; sadece durumunu g\x00F6sterir."));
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
        T(L"Ak\x0131c\x0131l\x0131k, Otomatik (en zay\x0131f bile\x015Fene g\x00F6re) veya Kalite se\x00E7; altta geli\x015Fmi\x015F ayarlar"),
        {{T(L"Ak\x0131c\x0131l\x0131k"), "akicilik"}, {T(L"Otomatik (Donan\x0131ma \x00D6zel)"), "otomatik"}, {T(L"Kalite"), "kalite"}}));
    S.rows.push_back(MkChoice(R_PRESET, T_GRAFIK, T(L"Kalite Paketi"), T(L"G\x00F6lge, \x0131\x015F\x0131k, yans\x0131ma, mesafe ayarlar\x0131n\x0131 toplu se\x00E7" L"er"),
        {{T(L"D\x00FC\x015F\x00FCk"), "dusuk"}, {T(L"Orta"), "orta"}, {T(L"Y\x00FCksek"), "yuksek"}, {L"Ultra", "ultra"}, {T(L"\x00D6zel"), "ozel"}}));
    S.rows.push_back(MkChoice(R_FPS, T_GRAFIK, T(L"FPS S\x0131n\x0131r\x0131"), T(L"Oyunun hedef kare h\x0131z\x0131 (30 / 40 / 60)"),
        {{L"30", "30"}, {L"40", "40"}, {L"60", "60"}}));
    S.rows.push_back(MkChoice(R_UPSCALER, T_GRAFIK, T(L"\x00D6l\x00E7" L"ekleyici"),
        isAmd ? L"AMD Radeon: XeSS (onerilen) veya FSR" : L"NVIDIA: DLSS | AMD / Intel: XeSS veya FSR",
        isAmd
            ? std::vector<Opt>{{L"XeSS", "xess"}, {L"FSR", "fsr"}, {T(L"Oyunun Kendi"), "default"}}
            : std::vector<Opt>{{L"DLSS", "dlss"}, {L"XeSS", "xess"}, {L"FSR", "fsr"}, {T(L"Oyunun Kendi"), "default"}}));
    S.rows.push_back(MkChoice(R_UPMODE, T_GRAFIK, isAmd ? T(L"XeSS / FSR Kalitesi") : T(L"DLSS / XeSS / FSR Kalitesi"),
        T(L"D\x00FC\x015F\x00FCk = daha fazla FPS"),
        {{T(L"Yerel (DLAA)"), "native"}, {T(L"Kalite"), "quality"}, {T(L"Dengeli"), "balanced"}, {T(L"Performans"), "performance"}, {L"Ultra Perf.", "ultra performance"}}));
    S.rows.push_back(MkChoice(R_FG, T_GRAFIK, T(L"Kare Olu\x015Fturma"),
        isAmd ? T(L"AMD'de ilk a\x00E7\x0131l\x0131\x015Ftan sonra 2X XeFG (MFG-Unlocker devre d\x0131\x015F\x0131)")
              : T(L"RTX 20/30/40 i\x00E7in yerle\x015Fik Streamline / MFG k\x00F6pr\x00FCs\x00FC"),
        isNvRtx
            ? std::vector<Opt>{{T(L"Kapal\x0131"), "off"}, {L"2X", "2x"}, {L"3X", "3x"}, {L"4X", "4x"}}
            : std::vector<Opt>{{T(L"Kapal\x0131"), "off"}, {L"2X", "2x"}}));
    S.rows.push_back(MkChoice(R_FGEN, T_GRAFIK, T(L"Kare \x00DCretici"),
        isAmd ? T(L"AMD için XeSS (XeFG) MFG-Unlocker'ı atlayarak daha akıcı çalışır")
              : T(L"AMD için XeSS (XeFG) daha akıcıdır; değiştirince yeniden başlat"),
        isNvRtx
            ? std::vector<Opt>{{T(L"Otomatik"), "default"}, {L"DLSS", "dlss"}, {L"XeSS (XeFG)", "xess"}, {L"FSR", "fsr"}}
            : std::vector<Opt>{{T(L"Otomatik"), "default"}, {L"XeSS (XeFG)", "xess"}, {L"FSR", "fsr"}}));
    S.rows.push_back(MkChoice(R_TEXDETAIL, T_GRAFIK, T(L"Doku Detay\x0131"), T(L"VRAM dolarsa bir seviye d\x00FC\x015F\x00FCr"),
        {{T(L"Tam"), "full"}, {T(L"1 Seviye D\x00FC\x015F\x00FCk"), "1 level down"}, {T(L"2 Seviye D\x00FC\x015F\x00FCk"), "2 levels down"}}));
    S.rows.push_back(MkChoice(R_DOF, T_GRAFIK, T(L"Alan Derinli\x011Fi"), T(L"Bulan\x0131k arka plan efekti"), {{T(L"Kapal\x0131"), "0"}, {T(L"A\x00E7\x0131k"), "1"}}));
    S.rows.push_back(MkChoice(R_HEAT, T_GRAFIK, T(L"Is\x0131 Puslanmas\x0131"), T(L"S\x0131" L"cak hava dalgalanmas\x0131"), {{T(L"Kapal\x0131"), "0"}, {T(L"A\x00E7\x0131k"), "1"}}));
    S.rows.push_back(MkChoice(R_VIG, T_GRAFIK, T(L"Vinyet"), T(L"Ekran kenar\x0131 karartmas\x0131"), {{T(L"Kapal\x0131"), "0"}, {T(L"A\x00E7\x0131k"), "1"}}));
    if (isAmd) {
        S.rows.push_back(MkChoice(R_AMD_SAFE, T_GRAFIK, T(L"AMD G\x00FCvenli Ba\x015Flang\x0131\x00E7"),
            T(L"\x0130lk a\x00E7\x0131l\x0131\x015Fta FSR/FG korumal\x0131 ba\x015Flar (\x00E7\x00F6kme ve eksik dokuyu \x00F6nler)"),
            {{T(L"A\x00E7\x0131k (\u00D6nerilen)"), "1"}, {T(L"Kapal\x0131"), "0"}}));
        S.rows.push_back(MkChoice(R_AMD_GLASS, T_GRAFIK, T(L"AMD Cam Shader Korumas\x0131"),
            T(L"Ara\x00E7 cam\x0131 prepass s\x00FCr\x00FCc\x00FC kilitlenmelerini \x00F6nler (LARP_AMD_GLASS_PREPASS=0)"),
            {{T(L"Korumal\x0131 (\u00D6nerilen)"), "0"}, {T(L"Normal"), "1"}}));
        S.rows.push_back(MkChoice(R_AMD_ALIAS, T_GRAFIK, T(L"AMD Tiled Bellek Payla\x015F\x0131m\x0131"),
            T(L"Dar VRAM'li AMD kartlar i\x00E7in doku/buffer payla\x015F\x0131m\x0131 (LARP_ALIAS_SHARE=1)"),
            {{T(L"Otomatik"), "auto"}, {T(L"A\x00E7\x0131k"), "1"}, {T(L"Kapal\x0131"), "0"}}));
        S.rows.push_back(MkChoice(R_AMD_RDNA, T_GRAFIK, T(L"AMD RDNA S\x00FCr\x00FCc\x00FC D\x0131\x015Flamas\x0131"),
            T(L"RX 6000/7000/9000 s\x00FCr\x00FCc\x00FC tak\x0131lma bayraklar\x0131 (LARP_KILLS_GO_ON=rdna-exclusions)"),
            {{T(L"RDNA Korumas\x0131"), "rdna-exclusions"}, {T(L"Varsay\x0131lan"), "default"}}));
    }
    const std::vector<Opt> onOff = {{T(L"Kapal\x0131"), "off"}, {T(L"A\x00E7\x0131k"), "on"}};
    if (isNvRtx) {  // yalnizca NVIDIA RTX: AMD sistemlerde gizlenir ve yuklenmez
        S.rows.push_back(MkChoice(R_NR, T_GRAFIK, T(L"DLSS 5 N\x00F6ral G\x00F6r\x00FCnt\x00FC (deneysel)"),
            sf.allowNeural
                ? T(L"I\x015F\x0131k ve detay\x0131 geli\x015Fmi\x015F modelle iyile\x015Ftirir; DLSS \x00F6l\x00E7" L"ekleyici ve modeli gerekir")
                : T(L"<=16 GB RAM veya <=10 GB VRAM sistemlerde kapal\x0131 kalmas\x0131 \x00F6nerilir"),
            onOff));
        S.rows.push_back(MkChoice(R_NRSCALE, T_GRAFIK, T(L"DLSS 5 \x00C7\x00F6z\x00FCn\x00FCrl\x00FC\x011F\x00FC"),
            T(L"D\x00FC\x015F\x00FCk = daha az GPU y\x00FCk\x00FC; ekran \x00E7\x00F6z\x00FCn\x00FCrl\x00FC\x011F\x00FC de\x011Fi\x015Fmez"),
            {{L"%100", "100%"}, {L"%75", "75%"}, {L"%50", "50%"}, {L"%25", "25%"}}));
        S.rows.push_back(MkChoice(R_RR, T_GRAFIK, T(L"I\x015F\x0131n Yeniden Olu\x015Fturma"),
            T(L"DLSS ile yans\x0131ma ve g\x00F6lge g\x00FCr\x00FClt\x00FCs\x00FCn\x00FC temizler; bile\x015F" L"eni gerekir"), onOff));
        S.rows.push_back(MkChoice(R_FWARP, T_GRAFIK, T(L"Reflex 2 Frame Warp (deneysel)"),
            T(L"G\x00F6r\x00FCnt\x00FCy\x00FC ni\x015F" L"an\x0131na g\x00F6re kayd\x0131r\x0131r, gecikmeyi azalt\x0131r; FSR/XeSS kare olu\x015Fturma ile \x00E7" L"al\x0131\x015Fmaz"), onOff));
    }
    S.rows.push_back(MkChoice(R_HDR, T_GRAFIK, L"HDR10", T(L"Windows'ta HDR a\x00E7\x0131k olmal\x0131; de\x011Filse SDR'de kal\x0131r"), onOff));
    S.rows.push_back(MkInfo(R_NVRT, T_GRAFIK, T(L"Grafik Bile\x015Fenleri & Temizlik")));

    S.rows.push_back(MkChoice(R_RES, T_EKRAN, T(L"\x00C7\x00F6z\x00FCn\x00FCrl\x00FCk"), T(L"Bir sonraki a\x00E7\x0131l\x0131\x015Fta ge\x00E7" L"erli"),
        {{L"1280x720", "1280x720"}, {L"1920x1080", "1920x1080"}, {L"2560x1440", "2560x1440"}, {L"3440x1440", "3440x1440"}, {L"3840x2160", "3840x2160"}}));
    S.rows.push_back(MkChoice(R_DISPLAY, T_EKRAN, T(L"Ekran Modu"), T(L"\x00C7" L"er\x00E7" L"evesiz = tam ekran (Alt+Enter ile ge\x00E7i\x015F)"),
        {{T(L"\x00C7" L"er\x00E7" L"evesiz Tam Ekran"), "borderless"}, {T(L"Pencereli"), "windowed"}}));
    S.rows.push_back(MkChoice(R_CONSOLE, T_EKRAN, T(L"Konsol Profili"), T(L"Series S: daha hafif, d\x00FC\x015F\x00FCk VRAM i\x00E7in"),
        {{L"Series X", "series-x"}, {L"Series S", "series-s"}}));
    S.rows.push_back(MkChoice(R_STREAM, T_EKRAN, T(L"VRAM Ak\x0131\x015F B\x00FCt\x00E7" L"esi"), T(L"Kart\x0131n belle\x011Fi doluyorsa d\x00FC\x015F\x00FCr (MB)"),
        {{T(L"Varsay\x0131lan"), "default"}, {L"5000", "5000"}, {L"4000", "4000"}, {L"3000", "3000"}, {L"2000", "2000"}}));
    S.rows.push_back(MkChoice(R_INTRO, T_EKRAN, T(L"A\x00E7\x0131l\x0131\x015F Videosu"), T(L"GTA VI giri\x015F animasyonu"),
        {{T(L"G\x00F6ster"), "1"}, {T(L"Atla"), "0"}}));

    Row keys = MkChoice(R_KEYS, T_KONTROL, T(L"Tu\x015F D\x00FCzeni"), T(L"De\x011Fi\x015Fim kaydedince uygulan\x0131r; oyun i\x00E7inde F10 ile de canl\x0131 d\x00FCzenlenebilir"),
        {{T(L"Kozmos \x00D6zel"), "kozmos-ozel"}, {T(L"GTA V Klasik"), "gta5-klasik"}});
    S.rows.push_back(keys);

    S.rows.push_back(MkChoice(R_COOP, T_COOP, L"Co-op (KozmosCoop)", T(L"Kapal\x0131yken eklenti hi\x00E7 y\x00FCklenmez"), {{T(L"A\x00E7\x0131k"), "1"}, {T(L"Kapal\x0131"), "0"}}));
    S.rows.push_back(MkText(R_NICK, T_COOP, T(L"Oyuncu Ad\x0131"), T(L"Di\x011F" L"er oyuncular\x0131n g\x00F6rece\x011Fi isim"), 31, 0));
    S.rows.push_back(MkText(R_HOST, T_COOP, L"Host IP", T(L"Radmin VPN IP'si (\x00F6rn. 26.0.0.1)"), 63, 2));
    S.rows.push_back(MkText(R_PORT, T_COOP, L"Port", T(L"Varsay\x0131lan 7777 (UDP)"), 5, 1));
    S.rows.push_back(MkChoice(R_PVP, T_COOP, T(L"PvP Hasar\x0131"), T(L"Oyuncular birbirine hasar verebilir"), {{T(L"A\x00E7\x0131k"), "1"}, {T(L"Kapal\x0131"), "0"}}));
    S.rows.push_back(MkChoice(R_TRAFFIC, T_COOP, T(L"Ortak Trafik Modu"), T(L"Trafik senkronizasyon modu"), {{T(L"Kapal\x0131"), "0"}, {T(L"A\x00E7\x0131k"), "1"}}));

    S.rows.push_back(MkChoice(R_UI_SFX, T_OYUN, T(L"Aray\x00FCz Sesleri"), T(L"Hafif PS5 tarz\x0131 aray\x00FCz sesleri"),
        {{T(L"A\x00E7\x0131k"), "1"}, {T(L"Kapal\x0131"), "0"}}));
    S.rows.push_back(MkInfo(R_GAMEDIR, T_OYUN, T(L"Oyun Klas\x00F6r\x00FC")));
    S.rows.push_back(MkInfo(R_RPF, T_OYUN, T(L"T\x00FCrk\x00E7" L"e Dublaj / RPF Modlar\x0131")));
    S.rows.push_back(MkInfo(R_MODS, T_OYUN, T(L"Eklentiler (Mod Y\x00F6neticisi)")));
    S.rows.push_back(MkInfo(R_SAVES, T_OYUN, T(L"Kay\x0131t Yedekleri")));

    S.rows.push_back(MkInfo(R_UPD_DISCORD, T_GUNCEL, T(L"Discord & G\x00FCncel Launcher")));
    S.rows.push_back(MkInfo(R_UPD_PKG, T_GUNCEL, T(L"Kozmos G\x00FCncelleme Paketi")));
    S.rows.push_back(MkInfo(R_UPD_INFO, T_GUNCEL, T(L"Kozmos \x00C7" L"ekirdek G\x00FCncelleme")));
    S.rows.push_back(MkChoice(R_UPD_AUTO, T_GUNCEL, T(L"Otomatik G\x00FCncelleme"), T(L"A\x00E7\x0131k: yeni s\x00FCr\x00FCm varsa DEVAM ET'e bas\x0131nca \x00F6nce kurulur"),
        {{T(L"A\x00E7\x0131k"), "1"}, {T(L"Kapal\x0131"), "0"}}));
    S.rows.push_back(MkChoice(R_UPD_CHANNEL, T_GUNCEL, T(L"G\x00FCncelleme Kanal\x0131"), T(L"Onayl\x0131: Kozmos ekibinin test edip onaylad\x0131\x011F\x0131 s\x00FCr\x00FCm"),
        {{T(L"En Yeni"), "latest"}, {T(L"Onayl\x0131"), "stable"}}));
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
    EnsureDirTree(S.p.bindDir);
    if (!Exists(ozel) && Exists(S.p.bindLive)) CopyFileW(S.p.bindLive.c_str(), ozel.c_str(), TRUE);
    if (!Exists(ozel)) WriteAll(ozel, kKozmosDefaultBindings);
    if (!Exists(gta5)) WriteAll(gta5, kGta5Bindings);
}

static void InitBindRows() {
    static const wchar_t* cMove   = L"HAREKET & Y\u00DCR\u00DCY\u00DC\u015E";
    static const wchar_t* cCombat = L"\u00C7ATI\u015EMA & S\u0130LAHLAR";
    static const wchar_t* cVeh    = L"ARA\u00C7 S\u00DCR\u00DC\u015E\u00DC & \u00C7ALMA";
    static const wchar_t* cAir    = L"HAVA ARA\u00C7LARI (U\u00C7AK / HEL\u0130KOPTER)";
    static const wchar_t* cInter  = L"ETK\u0130LE\u015E\u0130M, RADYO & D-PAD";
    static const wchar_t* cCam    = L"KAMERA, MEN\u00DC & BAKI\u015E";
    S.binds = {
        {"MoveUp",               cMove,   L"\u0130leri / Gaz", "", ""},
        {"MoveDown",             cMove,   L"Geri / Fren", "", ""},
        {"MoveLeft",             cMove,   L"Sola Git / Direksiyon", "", ""},
        {"MoveRight",            cMove,   L"Sa\u011Fa Git / Direksiyon", "", ""},
        {"A",                    cMove,   L"Ko\u015F / Z\u0131pla / Onayla (A)", "", ""},
        {"Sprint",               cMove,   L"Otomatik Ko\u015Fma (Sprint)", "", ""},
        {"B",                    cMove,   L"B\u0131rak / Geri Koy / \u0130ptal (B)", "", ""},
        {"LS",                   cMove,   L"Gizlilik / Korna (LS)", "", ""},
        {"Dive",                 cMove,   L"Su Alt\u0131 Dal\u0131\u015F", "", ""},

        {"RT",                   cCombat, L"Ate\u015F Et / Gaz (RT)", "", ""},
        {"LT",                   cCombat, L"Ni\u015Fan Al / Fren (LT)", "", ""},
        {"X",                    cCombat, L"Bagaja / Yerine Koy / \u015Earj\u00F6r (X)", "", ""},
        {"LB",                   cCombat, L"Silah \u00C7ark\u0131 (LB)", "", ""},
        {"RB",                   cCombat, L"Siper Al / El Freni (RB)", "", ""},
        {"QuickThrow",           cCombat, L"H\u0131zl\u0131 Bomba / Patlat", "", ""},
        {"SwitchShoulder",       cCombat, L"Omuz Kameras\u0131 De\u011Fi\u015Ftir", "", ""},
        {"Focus",                cCombat, L"Odak / \u00D6zel Yetenek", "", ""},

        {"Y",                    cVeh,    L"Araca Bin / \u0130n / \u00C7al (Y)", "", ""},
        {"Handbrake",            cVeh,    L"El Freni", "", ""},
        {"VehicleAim",           cVeh,    L"Ara\u00E7 \u0130\u00E7i Ni\u015Fan", "", ""},
        {"Headlights",           cVeh,    L"Farlar", "", ""},
        {"Horn",                 cVeh,    L"Korna", "", ""},
        {"RightStickMouse",      cVeh,    L"Sa\u011F Analog Fare (Ara\u00E7 \u00C7alma)", "", ""},

        {"AircraftYawLeft",      cAir,    L"U\u00E7ak Sola Sapma (Yaw)", "", ""},
        {"AircraftYawRight",     cAir,    L"U\u00E7ak Sa\u011Fa Sapma (Yaw)", "", ""},
        {"AircraftPitchForward", cAir,    L"U\u00E7ak Burun A\u015Fa\u011F\u0131 (Pitch)", "", ""},
        {"AircraftPitchBack",    cAir,    L"U\u00E7ak Burun Yukar\u0131 (Pitch)", "", ""},
        {"AircraftGear",         cAir,    L"\u0130ni\u015F Tak\u0131m\u0131 A\u00E7 / Kapat", "", ""},

        {"DpadLeft",             cInter,  L"Radyo / Ara\u00E7 Men\u00FCs\u00FC (Sol)", "", ""},
        {"DpadRight",            cInter,  L"Bagaj / Kap\u0131 / Etkile\u015Fim (Sa\u011F)", "", ""},
        {"DpadUp",               cInter,  L"Telefon / Yukar\u0131 (\u00DCst)", "", ""},
        {"DpadDown",             cInter,  L"Karakter / Harita (Alt)", "", ""},

        {"RS",                   cCam,    L"Arkaya Bak / Yak\u0131nla\u015Ft\u0131r (RS)", "", ""},
        {"View",                 cCam,    L"Kamera A\u00E7\u0131s\u0131 / Harita (View)", "", ""},
        {"Menu",                 cCam,    L"Duraklatma Men\u00FCs\u00FC (Menu)", "", ""},
        {"LookUp",               cCam,    L"Kameray\u0131 Yukar\u0131 \u00C7evir", "", ""},
        {"LookDown",             cCam,    L"Kameray\u0131 A\u015Fa\u011F\u0131 \u00C7evir", "", ""},
        {"LookLeft",             cCam,    L"Kameray\u0131 Sola \u00C7evir", "", ""},
        {"LookRight",            cCam,    L"Kameray\u0131 Sa\u011Fa \u00C7evir", "", ""},
    };
}

static void LoadBindsFromData(const std::string& iniData, bool resetLoaded, const char* fallbackIni = nullptr) {
    if (S.binds.empty()) InitBindRows();
    const std::string fb = fallbackIni ? fallbackIni : kGta5Bindings;
    for (auto& b : S.binds) {
        std::string v = IniGet(iniData, b.iniKey, "");
        if (v.empty()) v = IniGet(fb, b.iniKey, "none");
        b.cur = v.empty() ? "none" : v;
        if (resetLoaded) b.loaded = b.cur;
    }
}

static void LoadBindsFromProfile(const std::string& profile, bool resetLoaded) {
    EnsureBindingProfiles();
    std::string data;
    if (resetLoaded && Exists(S.p.bindLive)) data = ReadAll(S.p.bindLive);
    if (data.empty()) data = ReadAll(S.p.bindDir + L"\\" + W(profile) + L".ini");
    const char* defIni = (profile == "gta5-klasik") ? kGta5Bindings : kKozmosDefaultBindings;
    if (data.empty()) data = defIni;
    LoadBindsFromData(data, resetLoaded, defIni);
}

static void ResetBindsToDefault(const std::string& profile) {
    const char* defData = (profile == "gta5-klasik") ? kGta5Bindings : kKozmosDefaultBindings;
    LoadBindsFromData(defData, false, defData);
    S.bindCapture = -1;
}

static std::string VkToVodkaKey(WPARAM vk, LPARAM /*lp*/) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk));
    if (vk >= '0' && vk <= '9') return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F12) return "F" + std::to_string((int)(vk - VK_F1 + 1));
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "Numpad" + std::to_string((int)(vk - VK_NUMPAD0));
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

    SetLoadedVal(R_SIMPLE_MODE, IniGet(koz, "basit_profil", "otomatik"));
    SetLoaded(R_PRESET, DetectTier(vs));
    std::string fr = IniGet(vs, "frame_rate", "default");
    SetLoadedVal(R_FPS, fr == "default" ? "30" : fr);
    std::string up = IniGet(vs, "upscaler", "default");
    if (S.hw.vendor == 0x1002 && Lower(up) == "dlss") up = "xess";
    SetLoadedVal(R_UPSCALER, up);
    SetLoadedVal(R_UPMODE, IniGet(vs, "upscaler_mode", "quality"));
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
    SetLoadedVal(R_DOF, envOr("alan_derinligi", "LARP_DEPTH_OF_FIELD", "1"));
    SetLoadedVal(R_HEAT, envOr("isi_pusu", "LARP_HEAT_HAZE", "1"));
    SetLoadedVal(R_VIG, envOr("vinyet", "LARP_VIGNETTE", "1"));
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
                else if (curUp != "dlss" && (fg == "3x" || fg == "4x")) fg = "2x";
                if (!fg.empty()) IniSet(vs, "frame_generation", fg, "picture", true);
                if (fg == "3x" || fg == "4x") {
                    IniSet(vs, "motion_blur", "off", "picture", true);
                    IniSet(vs, "upscaler_sharpening", "0.1", "picture", true);
                    IniSet(vs, "upscaler_sharpener", "rcas", "picture", true);
                    if (curUp == "dlss") IniSet(vs, "reflex", "boost", "picture", true);
                }
            }
            if (Changed(R_TEXDETAIL)) IniSet(vs, "texture_detail", SelVal(R_TEXDETAIL), "picture", true);
            if (Changed(R_NR)) IniSet(vs, "neural_rendering", SelVal(R_NR), "picture", true);
            if (Changed(R_NRSCALE)) IniSet(vs, "neural_rendering_scale", SelVal(R_NRSCALE), "picture", true);
            if (Changed(R_RR)) IniSet(vs, "ray_reconstruction", SelVal(R_RR), "picture", true);
            if (Changed(R_FWARP)) IniSet(vs, "frame_warp", SelVal(R_FWARP), "picture", true);
            if (Changed(R_HDR)) IniSet(vs, "hdr", SelVal(R_HDR), "picture", true);
            if (Changed(R_DISPLAY)) IniSet(vs, "display_mode", SelVal(R_DISPLAY), "picture", true);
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
            }
            if (vs != orig) {
                CopyFileW(S.p.vodkaSettings.c_str(), (S.p.vodkaSettings + L".kozmos.bak").c_str(), FALSE);
                if (!WriteAll(S.p.vodkaSettings, vs)) { err = T(L"Grafik ayar dosyas\x0131 (settings.ini) yaz\x0131lamad\x0131"); return -1; }
                ++wrote;
            }
        }
    }
    // 2) options.ini
    {
        std::string o = ReadAll(S.p.options), orig = o;
        if (Changed(R_STREAM)) IniSet(o, "stream_budget", SelVal(R_STREAM), "", true);
        if (Changed(R_FPS)) IniSet(o, "frame_rate", SelVal(R_FPS), "", true);
        if (o != orig) { if (!WriteAll(S.p.options, o)) { err = T(L"options.ini yaz\x0131lamad\x0131"); return -1; } ++wrote; }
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
        if (ayarKey.empty()) ayarKey = "f12";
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
            "ayar_tusu=" + ayarKey + "\r\n\r\n"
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
        if (k != ReadAll(S.p.kozIni)) { if (!WriteAll(S.p.kozIni, k)) { err = T(L"kozmos.ini yaz\x0131lamad\x0131"); return -1; } ++wrote; }
        kzfx::g_audioEnabled = (SelVal(R_UI_SFX) != "0");
    }
    // 3b) tr_yama.ini & dublaj dll senkronu (secilen dil Turkce ise otomatik etkin)
    {
        bool wantTr = (kzl::g_lang == kzl::L_TR);
        if (Exists(S.p.trYamaIni)) {
            std::string tr = ReadAll(S.p.trYamaIni), origTr = tr;
            IniSet(tr, "enabled", wantTr ? "1" : "0", "tr_yama", true);
            if (tr != origTr) { if (!WriteAll(S.p.trYamaIni, tr)) { err = T(L"tr_yama.ini yaz\x0131lamad\x0131"); return -1; } ++wrote; }
        }
        if (wantTr && Exists(S.p.rpfDllOff) && !Exists(S.p.rpfDll)) {
            MoveFileExW(S.p.rpfDllOff.c_str(), S.p.rpfDll.c_str(), MOVEFILE_REPLACE_EXISTING);
        } else if (!wantTr && Exists(S.p.rpfDll)) {
            MoveFileExW(S.p.rpfDll.c_str(), S.p.rpfDllOff.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
    // 4) tus profili ve ozel tus atamalari
    if (Changed(R_KEYS)) {
        Row* r = FindRow(R_KEYS);
        std::string from = (r->loadedSel >= 0) ? r->opts[r->loadedSel].value : "kozmos-ozel";
        if (!SwitchBindings(from, SelVal(R_KEYS))) { err = T(L"Tu\x015F profili de\x011Fi\x015Ftirilemedi"); return -1; }
        ++wrote;
    }
    {
        bool bindsChanged = false;
        for (const auto& b : S.binds) if (b.cur != b.loaded) { bindsChanged = true; break; }
        if (bindsChanged) {
            EnsureBindingProfiles();
            std::string curProf = SelVal(R_KEYS);
            if (curProf.empty()) curProf = "kozmos-ozel";
            std::wstring profFile = S.p.bindDir + L"\\" + W(curProf) + L".ini";
            auto applyTo = [&](const std::wstring& path) {
                std::string data = ReadAll(path);
                if (data.empty()) data = (curProf == "gta5-klasik") ? kGta5Bindings : kKozmosDefaultBindings;
                for (const auto& b : S.binds) {
                    if (b.cur != b.loaded) IniSet(data, b.iniKey, b.cur, "", true);
                }
                return WriteAll(path, data);
            };
            if (!applyTo(S.p.bindLive)) { err = T(L"bindings.ini yaz\x0131lamad\x0131"); return -1; }
            applyTo(profFile);
            ++wrote;
        }
    }
    // 5) co-op
    {
        std::string c = ReadAll(S.p.coopIni), orig = c;
        if (Changed(R_NICK)) {
            std::string n = U8(FindRow(R_NICK)->text);
            if (Trim(n).empty()) { err = T(L"Oyuncu ad\x0131 bo\x015F olamaz"); return -1; }
            IniSet(c, "nickname", Trim(n), "", false);
        }
        if (Changed(R_HOST)) IniSet(c, "host_ip", Trim(U8(FindRow(R_HOST)->text)), "", false);
        if (Changed(R_PORT)) {
            int pnum = _wtoi(FindRow(R_PORT)->text.c_str());
            if (pnum < 1024 || pnum > 65535) { err = T(L"Port 1024-65535 aras\x0131nda olmal\x0131"); return -1; }
            IniSet(c, "port", std::to_string(pnum), "", false);
        }
        if (Changed(R_PVP)) IniSet(c, "pvp_damage", SelVal(R_PVP), "", false);
        if (Changed(R_TRAFFIC)) IniSet(c, "traffic_mode", SelVal(R_TRAFFIC), "", false);
        if (c != orig) { if (!WriteAll(S.p.coopIni, c)) { err = T(L"KozmosCoop.ini yaz\x0131lamad\x0131"); return -1; } ++wrote; }
        if (Changed(R_COOP)) {
            bool on = SelVal(R_COOP) == "1";
            BOOL ok = on ? MoveFileExW(S.p.coopAsiOff.c_str(), S.p.coopAsi.c_str(), MOVEFILE_REPLACE_EXISTING)
                         : MoveFileExW(S.p.coopAsi.c_str(), S.p.coopAsiOff.c_str(), MOVEFILE_REPLACE_EXISTING);
            if (!ok) { err = T(L"KozmosCoop.asi a\x00E7\x0131l\x0131p/kapat\x0131lamad\x0131"); return -1; }
            ++wrote;
        }
    }
    // 6) updater.ini
    {
        std::string u = ReadAll(S.p.updIni), orig = u;
        if (Changed(R_UPD_AUTO)) IniSet(u, "auto_update", SelVal(R_UPD_AUTO), "updater", false);
        if (Changed(R_UPD_CHANNEL)) IniSet(u, "channel", SelVal(R_UPD_CHANNEL), "updater", false);
        if (u != orig) { if (!WriteAll(S.p.updIni, u)) { err = T(L"updater.ini yaz\x0131lamad\x0131"); return -1; } ++wrote; }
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
    dlg->SetTitle(T(L"GTA VI oyun klas\x00F6r\x00FCn\x00FC se\x00E7 (game_scarlett_master.exe olan klas\x00F6r)"));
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
                    ShowToast(T(L"Bu klas\x00F6rde game_scarlett_master.exe yok!"));
                } else if (_wcsicmp(dir.c_str(), ReadGameDir().c_str()) != 0) {
                    std::string utf = "\xEF\xBB\xBF" + U8(dir) + "\r\n";
                    if (WriteAll(S.p.gameDirTxt, utf)) {
                        // KozmosRpfMods.ini: sadece game_dir guncellenir, rpf_dir'e dokunulmaz
                        std::string ini = ReadAll(S.p.rpfIni);
                        if (!ini.empty()) { IniSet(ini, "game_dir", U8(dir), "", false); WriteAll(S.p.rpfIni, ini); }
                        ShowToast(T(L"Oyun klas\x00F6r\x00FC kaydedildi"));
                        changed = true;
                    } else {
                        ShowToast(T(L"game-dir.txt yaz\x0131lamad\x0131"));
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
    dlg->SetTitle(T(L"Kozmos g\x00FCncelleme paketini se\x00E7"));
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
    case 1: return T(L"Paket a\x00E7\x0131lamad\x0131");
    case 2: return T(L"Ge\x00E7" L"ersiz paket: kozmos-paket.ini yok ya da bozuk");
    case 3: return T(L"Do\x011Frulama ba\x015F" L"ar\x0131s\x0131z: ") + d + T(L"  \x2022  hi\x00E7" L"bir \x015F" L"ey yaz\x0131lmad\x0131");
    case 4: return T(L"Pakette izin verilmeyen dosya: ") + d + T(L"  \x2022  hi\x00E7" L"bir \x015F" L"ey yaz\x0131lmad\x0131");
    case 5: return T(L"Yaz\x0131lamad\x0131: ") + d + T(L"  \x2022  GER\x0130 AL ile eski h\x00E2line d\x00F6nebilirsin");
    case 6: return T(L"Oyun a\x00E7\x0131kken g\x00FCncellenemez");
    case 7: return T(L"Geri al\x0131nacak kurulum yok");
    default: return T(L"\x0130\x015Flem ba\x015F" L"ar\x0131s\x0131z oldu");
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
        swprintf(b, 160, T(L"Kozmos v%ls kuruldu \x2714 (%d dosya)"), r.version.c_str(), r.written);
        std::wstring m = b;
        if (r.exeReplaced) { S.pkgRestart = true; m += T(L"  \x2022  Launcher'\x0131 yeniden ba\x015Flat"); }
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
        ShowToast(T(L"\x00D6nceki Kozmos s\x00FCr\x00FCm\x00FCne d\x00F6n\x00FCld\x00FC") + (r.version.empty() ? std::wstring() : (L" (v" + r.version + L")")) +
                  (r.exeReplaced ? T(L"  \x2022  Launcher'\x0131 yeniden ba\x015Flat") : std::wstring()));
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
        swprintf_s(buf, L"SHA-256 do\x011Frulan\x0131yor... (%%%d)", pct);
    } else if (phase && !strcmp(phase, "verify_done")) {
        swprintf_s(buf, L"Do\x011Frulama tamam, kurulum ba\x015Fl\x0131yor... (%%%d)", pct);
    } else if (totalBytes > 0) {
        double doneMb = static_cast<double>(doneBytes) / (1024.0 * 1024.0);
        double totMb = static_cast<double>(totalBytes) / (1024.0 * 1024.0);
        swprintf_s(buf, L"\x0130ndiriliyor... %.1f / %.1f MB (%%%d)", doneMb, totMb, pct);
    } else {
        swprintf_s(buf, L"GitHub'a ba\x011Flan\x0131l\x0131yor... (%%%d)", pct);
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
        ShowToast(T(L"Oyun a\x00E7\x0131kken g\x00FCncellenemez"));
        return false;
    }
    if (!S.ghRel.ok || !S.ghRel.updateAvailable || S.ghRel.zipUrl.empty()) {
        ShowToast(T(L"\x00D6nce g\x00FCncelleme kontrol\x00FC yap\x0131l\x0131yor..."));
        return StartGithubCheck(hwnd, true);
    }
    GhInstallJob* job = new GhInstallJob{hwnd, S.p.base, S.ghRel, HasFullDubArchive()};
    HANDLE t = CreateThread(nullptr, 0, GhInstallThread, job, 0, nullptr);
    if (!t) { delete job; return false; }
    CloseHandle(t);
    S.ghBusy = true;
    S.ghInstalling = true;
    S.ghPct = 1;
    S.ghPhase = T(L"Ba\x011Flan\x0131l\x0131yor...");
    S.ghBusyText = T(L"GitHub'dan indiriliyor ve kuruluyor...");
    ShowToast(T(L"Kozmos v") + W(S.ghRel.version) + T(L" GitHub'dan indiriliyor..."));
    RefreshUpdateInfo();
    return true;
}

static void DoAction(HWND hwnd, Action a) {
    switch (a) {
    case A_PICK_GAMEDIR: PickGameDir(hwnd); break;
    case A_UPD_CHECK: RunUpdater(hwnd, L"check --force", A_UPD_CHECK, T(L"Kontrol ediliyor...")); break;
    case A_UPD_NOW: RunUpdater(hwnd, L"update", A_UPD_NOW, T(L"Kozmos \x00C7" L"ekirdek g\x00FCncelleniyor, l\x00FCtfen bekle...")); break;
    case A_UPD_ROLLBACK: RunUpdater(hwnd, L"rollback", A_UPD_ROLLBACK, T(L"\x00D6nceki s\x00FCr\x00FCme d\x00F6n\x00FCl\x00FCyor...")); break;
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
        if ((INT_PTR)ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, S.p.base.c_str(), SW_SHOWNORMAL) > 32) DestroyWindow(hwnd);
        break;
    }
    case A_MOD_T0: case A_MOD_T1: case A_MOD_T2: case A_MOD_T3: case A_MOD_T4: ToggleMod(a - A_MOD_T0); break;
    case A_MOD_ADD: AddModFile(hwnd); break;
    case A_MOD_REFRESH: RefreshMods(); ShowToast(T(L"Mod listesi yenilendi")); break;
    case A_MODS_FOLDER: ShellExecuteW(hwnd, L"open", (S.p.base + L"\\mods").c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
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
    HIT_KZ_TAB_BASE = 200,
    HIT_KZ_FIELD_BASE = 500,
    HIT_KZ_OPT_BASE = 1000,    // + row*20 + opt
    HIT_KZ_ACTION_BASE = 2000, // + row*8 + action
    HIT_KZ_SYS_LEVEL = 3000,   // + seviye (0..3)
    HIT_KZ_SYS_MODE = 3050,    // + akicilik modu (0..1)
    HIT_KZ_SYS_APPLY = 3100,
    HIT_KZ_DIAG_RECHECK = 3200,
    HIT_KZ_SYS_VIEW = 3210,    // + 0 puan, 1 tanilama
    HIT_KZ_DIAG_BTN = 3300,    // + madde*4 + dugme
    HIT_KZ_BIND_BASE = 4000,   // + bind idx
    HIT_KZ_MOD_BASE = 5000     // + toggleable mod idx
};

// SISTEM sekmesi: sistem puani, donanim, onerilen ayarlar; seviye artirilip dusurulebilir, UYGULA Grafik'e yazar
static const wchar_t* kLevelNames[4] = {L"D\x00FC\x015F\x00FCk", L"Orta", L"Y\x00FCksek", L"Ultra"};
static void ApplyRecommended() {
    using namespace kz;
    S.rec = kzsc::Recommend(S.hw, S.sysMode);
    int lv = std::max(0, std::min(3, S.sysLevel));
    Row* pr = FindRow(R_PRESET);
    if (pr) { pr->sel = lv; OnTierPicked(lv); }
    if (Row* r = FindRow(R_FPS)) r->sel = OptIndex(*r, std::to_string(S.rec.fps));
    if (Row* r = FindRow(R_FG)) r->sel = OptIndex(*r, S.rec.fg);
    if (Row* r = FindRow(R_UPSCALER)) r->sel = OptIndex(*r, S.rec.upscaler);
    if (Row* r = FindRow(R_FGEN)) r->sel = OptIndex(*r, (std::string(S.rec.upscaler) == "dlss") ? "dlss" : "xess");
    if (S.sysMode == 1 || kzsc::FgMult(S.rec.fg) >= 3) {
        if (Row* r = FindRow(R_DOF)) r->sel = OptIndex(*r, "0");
        if (Row* r = FindRow(R_HEAT)) r->sel = OptIndex(*r, "0");
        if (Row* r = FindRow(R_VIG)) r->sel = OptIndex(*r, "0");
    }
    kzsf::Safe sf = kzsf::Profile(S.hw);
    if (Row* r = FindRow(R_SIMPLE_MODE)) r->sel = OptIndex(*r, "otomatik");
    if (Row* r = FindRow(R_STREAM)) r->sel = OptIndex(*r, sf.stream);
    if (Row* r = FindRow(R_CONSOLE)) r->sel = OptIndex(*r, sf.console);
    if (sf.texDown) if (Row* r = FindRow(R_TEXDETAIL)) r->sel = OptIndex(*r, "1 level down");
    if (!sf.allowNeural) if (Row* r = FindRow(R_NR)) r->sel = OptIndex(*r, "off");
    S.tab = T_GRAFIK;
    if (sf.lowVram || sf.amd) ShowToast(T(L"\x00D6nerilen ayarlar + g\x00FCvenli profil (8 GB VRAM / AMD) se\x00E7ildi: KAYDET ile kaydet"));
    else ShowToast(T(L"\x00D6nerilen ayarlar se\x00E7ildi: KAYDET ile kaydet"));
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
            out.push_back({kzd::OP_PAGEFILE_AUTO, T(L"WINDOWS Y\x00D6NETS\x0130N")});
            out.push_back({DC_OPEN_PF, T(L"AYARI A\x00C7")});
        }
        break;
    case kzd::D_DEFENDER:
        if (st != kzd::ST_OK) {
            out.push_back({kzd::OP_DEFENDER_EXCL, T(L"DI\x015ELAMA EKLE (Y\x00D6NET\x0130" L"C\x0130)")});
        }
        break;
    case kzd::D_HAGS:
        if (st == kzd::ST_WARN) {
            out.push_back({kzd::OP_HAGS_ON, T(L"A\x00C7 (Y\x00D6NET\x0130" L"C\x0130)")});
            out.push_back({DC_OPEN_HAGS, T(L"WINDOWS AYARI")});
        }
        break;
    case kzd::D_GPU:
        if (st == kzd::ST_WARN) out.push_back({kzd::OP_GPU_PREF, T(L"Y\x00DCKSEK PERFORMANS ATA")});
        break;
    case kzd::D_NVPROF:
        if (st == kzd::ST_WARN || st == kzd::ST_BAD) out.push_back({kzd::OP_NVPROF, T(L"TEK TIKLA AYARLA")});
        break;
    case kzd::D_CACHE:
        if (st != kzd::ST_WAIT) {
            out.push_back({kzd::OP_CACHE_REPAIR, T(L"ONAR")});
            bool armed = GetTickCount64() < S.clearArmUntil;
            out.push_back({armed ? kzd::OP_CACHE_CLEAR : DC_CLEAR_ARM, armed ? T(L"EM\x0130N M\x0130S\x0130N? TEKRAR TIKLA") : T(L"TEM\x0130ZLE")});
            out.push_back({DC_OPEN_CACHE, T(L"KLAS\x00D6R")});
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
        swprintf(b, 256, T(L"RAM %llu GB  \x2022  Sanal %llu GB  \x2022  Toplam %llu GB"), (r.ramMB + 512) / 1024, (pf + 512) / 1024, (r.commitMB + 512) / 1024);
        detail = b;
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.commitMB >= 36864) detail += T(L"  \x2022  36+ GB Yeterli \x2714");
        else detail += T(L"  \x2022  <36 GB: 21+ GB oyun y\x00FCk\x00FCnde donmay\x0131 \x00F6nlemek i\x00E7in 24-32 GB \x00F6nerilir");
        break;
    }
    case kzd::D_HAGS:
        title = T(L"Donan\x0131m H\x0131zland\x0131rmal\x0131 GPU Zamanlamas\x0131 (HAGS)");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.hags == 1) detail = T(L"A\x00E7\x0131k \x2714 (kare olu\x015Fturma i\x00E7in gerekli)");
        else if (st == kzd::ST_NA) detail = T(L"NVIDIA kart yok: FSR kare olu\x015Fturma i\x00E7in gerekmez");
        else if (r.hags == 0) detail = T(L"Kapal\x0131: NVIDIA kare olu\x015Fturma i\x00E7in a\x00E7\x0131lmal\x0131 (yeniden ba\x015Flatma gerekir)");
        else detail = T(L"Durum okunamad\x0131: Windows ayar\x0131ndan a\x00E7\x0131k oldu\x011Funu kontrol et");
        break;
    case kzd::D_GPU:
        title = T(L"Y\x00FCksek Performansl\x0131 Ekran Kart\x0131");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.gpuCount <= 1) detail = T(L"Tek ekran kart\x0131: ayar gerekmez \x2714");
        else if (r.gpuPref) detail = T(L"Oyun y\x00FCksek performansl\x0131 karta atanm\x0131\x015F \x2714");
        else detail = T(L"\x0130ki ekran kart\x0131 bulundu: oyun t\x00FCmle\x015Fik karta d\x00FC\x015F" L"ebilir");
        break;
    case kzd::D_NVPROF:
        title = T(L"NVIDIA Shader Heap Profili");
        if (st == kzd::ST_NA) detail = T(L"NVIDIA kart yok ya da \x00E7" L"ekirdek kurulu de\x011Fil: gerekmez");
        else if (st == kzd::ST_WAIT) detail = r.gameRunning ? T(L"Oyun a\x00E7\x0131kken kontrol edilmez") : T(L"Kontrol ediliyor...");
        else if (st == kzd::ST_OK) detail = T(L"Ayarl\x0131 \x2714 (shader tak\x0131lmalar\x0131n\x0131 ve VRAM ta\x015F\x0131mas\x0131n\x0131 azalt\x0131r)");
        else if (st == kzd::ST_WARN) detail = T(L"Ayarl\x0131 de\x011Fil: bir kez y\x00F6netici izniyle ayarlanmal\x0131");
        else { swprintf(b, 256, T(L"Ayarlanamad\x0131 (kod %d)"), r.nvCode); detail = b; }
        break;
    case kzd::D_CACHE: {
        title = T(L"Shader \x00D6nbelle\x011Fi");
        if (st == kzd::ST_WAIT) { detail = T(L"Hesaplan\x0131yor..."); break; }
        swprintf(b, 256, T(L"Kozmos: %ls (%llu dosya)  \x2022  NVIDIA DXCache: %ls"), kzd::FmtSize(r.cacheBytes).c_str(), r.cacheFiles,
                 kzd::FmtSize(r.nvCacheBytes).c_str());
        detail = b;
        if (r.brokenFiles) {
            swprintf(b, 256, T(L"  \x2022  %llu bozuk/yar\x0131m dosya: ONAR"), r.brokenFiles);
            detail += b;
        } else {
            detail += T(L"  \x2022  G\x00FCncellemelerde korunur");
        }
        break;
    }
    case kzd::D_DISK:
        title = T(L"Disk Alan\x0131");
        if (st == kzd::ST_WAIT) { detail = T(L"Kontrol ediliyor..."); break; }
        swprintf(b, 256, T(L"Bo\x015F: %ls  \x2022  En az 20 GB \x00F6nerilir (shader \x00F6nbelle\x011Fi b\x00FCy\x00FCr)"), kzd::FmtSize(r.freeBytes).c_str());
        detail = b;
        break;
    case kzd::D_DEFENDER:
        title = T(L"Windows Defender D\x0131\x015Flamas\x0131");
        if (st == kzd::ST_WAIT) detail = T(L"Kontrol ediliyor...");
        else if (r.defenderExcl == 1) detail = T(L"Oyun ve Kozmos klas\x00F6rleri d\x0131\x015Flama listesinde \x2714");
        else detail = T(L"Oyun/Kozmos klas\x00F6rlerini d\x0131\x015Flamalara ekleyerek y\x00FCkleme tak\x0131lmalar\x0131n\x0131 azalt");
        break;
    default: break;
    }
}
static void DrawDiag(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    using namespace kz;
    FontFamily ff(kzl::UiFont()), sf(ui::SemiFamily());
    SolidBrush white(Color(255, 255, 255, 255)), muted(Color(212, 236, 234, 250)), faint(Color(182, 214, 210, 238));
    Font hintF(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
    Font tF(&ff, 10.8f * s, FontStyleBold, UnitPoint), dF(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
    REAL w = right - cx;
    std::wstring head = S.diagBusy ? T(L"Kontrol ediliyor... (y\x00F6netici gereken i\x015Flemde Windows onay ister)")
                                   : T(L"\x00C7\x00F6kme ve tak\x0131lmalar\x0131n bilinen PC nedenleri. Oyun kapal\x0131yken kontrol et.");
    ui::Text(g, ui::Ellipsize(g, head, hintF, w - 230.0f * s), hintF, cx, cy + 6.0f * s, faint);
    std::wstring rl = T(L"YEN\x0130" L"DEN KONTROL ET");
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
        Color dc = st == kzd::ST_OK ? Color(255, 120, 236, 158) : st == kzd::ST_WARN ? Color(255, 255, 200, 90)
                 : st == kzd::ST_BAD ? Color(255, 255, 92, 116) : st == kzd::ST_NA ? Color(150, 200, 200, 210)
                 : Color(static_cast<BYTE>(120 + 120 * (0.5 + 0.5 * sin(tick / 220.0))), 0, 245, 212);
        SolidBrush db(dc);
        REAL dr = 6.0f * s;
        g.FillEllipse(&db, cx + 18.0f * s, ry + rowH / 2 - dr, dr * 2, dr * 2);
        std::wstring title, detail;
        DiagText(i, title, detail);
        std::vector<std::pair<int, std::wstring>> btns;
        if (!S.diagBusy) DiagButtons(i, btns);
        // sagdan sola dugmeler
        REAL bx = cx + w - 14.0f * s, bh = 34.0f * s;
        FontFamily hf(ui::HeavyFamily());
        Font bf(&hf, 10.6f * s, FontStyleRegular, UnitPoint);
        for (int k = (int)btns.size() - 1; k >= 0; --k) {
            REAL bw = ui::TrackW(g, btns[k].second, bf, 1.5f * s) + 34.0f * s;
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
        ShowToast(T(L"T\x00FCm shader \x00F6nbelle\x011Fi silinecek (kay\x0131tlar korunur). Onaylamak i\x00E7in tekrar t\x0131kla."));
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
    if (r.opResult == 3) { ShowToast(T(L"Oyun a\x00E7\x0131kken yap\x0131lamaz")); return; }
    if (r.opResult == 2) { ShowToast(T(L"Y\x00F6netici onay\x0131 verilmedi")); return; }
    if (r.opResult == 1) { ShowToast(T(L"\x0130\x015Flem ba\x015F" L"ar\x0131s\x0131z oldu")); return; }
    wchar_t b[200] = {};
    switch (r.op) {
    case kzd::OP_PAGEFILE_AUTO: ShowToast(T(L"Sanal bellek Windows y\x00F6netimine al\x0131nd\x0131 \x2714 (yeniden ba\x015Flat\x0131nca ge\x00E7" L"erli)")); break;
    case kzd::OP_PAGEFILE_32G: ShowToast(T(L"24-32 GB SSD Sanal Bellek ayarland\x0131 \x2714 (tam etkinle\x015Fme i\x00E7in PC'yi yeniden ba\x015Flatabilirsin)")); break;
    case kzd::OP_DEFENDER_EXCL: ShowToast(T(L"Oyun ve Kozmos klas\x00F6rleri Defender d\x0131\x015Flamalar\x0131na eklendi \x2714")); break;
    case kzd::OP_PRELAUNCH_FIX: ShowToast(T(L"24-32 GB SSD Sanal Bellek + Defender d\x0131\x015Flamas\x0131 uyguland\x0131 \x2714")); break;
    case kzd::OP_HAGS_ON: ShowToast(T(L"HAGS a\x00E7\x0131ld\x0131 \x2714 (yeniden ba\x015Flat\x0131nca ge\x00E7" L"erli)")); break;
    case kzd::OP_GPU_PREF: ShowToast(T(L"Oyun y\x00FCksek performansl\x0131 karta atand\x0131 \x2714")); break;
    case kzd::OP_NVPROF: ShowToast(T(L"NVIDIA shader heap profili ayarland\x0131 \x2714")); break;
    case kzd::OP_CACHE_REPAIR:
        swprintf(b, 200, T(L"\x00D6nbellek onar\x0131ld\x0131: %llu bozuk dosya kald\x0131r\x0131ld\x0131"), r.opCount);
        ShowToast(b);
        break;
    case kzd::OP_CACHE_CLEAR:
        swprintf(b, 200, T(L"Shader \x00F6nbelle\x011Fi temizlendi (%llu dosya). \x0130lk a\x00E7\x0131l\x0131\x015F uzun s\x00FCrebilir."), r.opCount);
        ShowToast(b);
        break;
    default: break;
    }
}
static void DrawSystemTab(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    using namespace kz;
    {
        // ust sag: PUAN & ONERI | PC TANILAMA
        FontFamily hf(ui::HeavyFamily());
        Font pf(&hf, 9.5f * s, FontStyleRegular, UnitPoint);
        const wchar_t* lbl[2] = {L"PUAN & \x00D6NER\x0130", L"PC TANILAMA"};
        REAL pw = 170.0f * s, ph = 34.0f * s, py = cy - 46.0f * s, gap = 8.0f * s;
        for (int i = 0; i < 2; ++i) {
            REAL x = right - (2 - i) * pw - (1 - i) * gap;
            bool on = (S.sysView == i), hv = g_hoverId == HIT_KZ_SYS_VIEW + i;
            if (on) {
                std::unique_ptr<LinearGradientBrush> b(ui::Vice(x, x + pw));
                ui::FillRound(g, x, py, pw, ph, 6.0f * s, *b);
            } else {
                SolidBrush b(hv ? Color(48, 255, 255, 255) : Color(20, 255, 255, 255));
                ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
                Pen pn(Color(hv ? 140 : 58, 255, 255, 255), 1.0f * s);
                ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, pn);
            }
            std::wstring t = ui::Upper(T(lbl[i]));
            SolidBrush wb(Color(255, 255, 255, 255));
            REAL tw = ui::TrackW(g, t, pf, 1.1f * s);
            ui::Track(g, t, pf, x + (pw - tw) / 2, py + (ph - pf.GetHeight(&g)) / 2, wb, 1.1f * s);
            g_hitZones.push_back({HIT_KZ_SYS_VIEW + i, RectF(x, py, pw, ph)});
        }
    }
    if (S.sysView == 1) { DrawDiag(g, cx, cy, right, bottom, s); return; }
    const kzsc::Rec& rc = S.rec;
    FontFamily ff(kzl::UiFont()), hf(ui::HeavyFamily()), sf(ui::SemiFamily());
    SolidBrush white(Color(255, 255, 255, 255)), muted(Color(212, 236, 234, 250)), faint(Color(182, 214, 210, 238)), cyanBr(Color(255, 110, 235, 225));
    // sol: puan
    REAL lw = std::min(560.0f * s, (right - cx) * 0.44f);
    Font big(&hf, 54.0f * s, FontStyleRegular, UnitPoint), of100(&sf, 17.0f * s, FontStyleRegular, UnitPoint);
    std::wstring sc = std::to_wstring(rc.total);
    ui::Eyebrow(g, T(L"S\x0130STEM PUANI"), cx, cy, s);
    ui::Text(g, sc, big, cx - 3.0f * s, cy + 24.0f * s, white);
    REAL bw = ui::TextW(g, sc, big);
    ui::Text(g, L"/100", of100, cx + bw + 8.0f * s, cy + 70.0f * s, muted);
    // dort kademeli cubuk
    REAL barY = cy + 128.0f * s, segGap = 8.0f * s, segW = (lw - 3 * segGap) / 4, segH = 10.0f * s;
    Font fSmall(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
    for (int i = 0; i < 4; ++i) {
        REAL x = cx + i * (segW + segGap);
        if (i <= rc.tier) {
            std::unique_ptr<LinearGradientBrush> b(ui::Vice(cx, cx + lw));
            ui::FillRound(g, x, barY, segW, segH, 5.0f * s, *b);
        } else {
            SolidBrush b(Color(34, 255, 255, 255));
            ui::FillRound(g, x, barY, segW, segH, 5.0f * s, b);
        }
        std::wstring ln = T(kLevelNames[i]);
        ui::Text(g, ln, fSmall, x + (segW - ui::TextW(g, ln, fSmall)) / 2, barY + 18.0f * s, i == rc.tier ? white : faint);
    }
    // parca parca
    REAL ry = barY + 50.0f * s;
    Font lab(&ff, 10.5f * s, FontStyleBold, UnitPoint), val(&sf, std::max(9.4f, 9.8f * s), FontStyleRegular, UnitPoint);
    struct Part { const wchar_t* name; std::wstring info; int pts, max; };
    wchar_t thr[96] = {};
    swprintf(thr, 96, T(L"%d i\x015F par\x00E7" L"ac\x0131\x011F\x0131"), S.hw.threads);
    std::wstring cpuInfo = (S.hw.cpuName.empty() ? std::wstring() : S.hw.cpuName + L"  \x2022  ") + thr;
    std::wstring gpuInfo = S.hw.gpuName + L"  \x2022  " + std::to_wstring((S.hw.vramMB + 512) / 1024) + L" GB";
    std::wstring ramInfo = std::to_wstring((S.hw.ramMB + 512) / 1024) + L" GB";
    const Part parts[3] = {{L"\x0130\x015Flemci", cpuInfo, rc.cpu, 45}, {L"Ekran Kart\x0131", gpuInfo, rc.gpu, 40}, {L"Bellek (RAM)", ramInfo, rc.ram, 15}};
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
    ui::Eyebrow(g, T(L"\x00D6NER\x0130LEN AYARLAR"), rx, cy, s);
    int lv = std::max(0, std::min(3, S.sysLevel));
    int md = std::max(0, std::min(1, S.sysMode));
    REAL boxY = cy + 30.0f * s;
    REAL rowH = 36.0f * s;
    SolidBrush boxBg(Color(18, 255, 255, 255));
    Pen boxBd(Color(34, 255, 255, 255), 1.0f * s);
    ui::FillRound(g, rx, boxY, rw, rowH * 5 + 16.0f * s, 6.0f * s, boxBg);
    ui::StrokeRound(g, rx, boxY, rw, rowH * 5 + 16.0f * s, 6.0f * s, boxBd);
    int fgm = kzsc::FgMult(rc.fg);
    std::wstring fgv = fgm <= 1 ? std::wstring(T(L"Kapal\x0131")) : (std::to_wstring(fgm) + L"X");
    if (fgm > 1) {
        wchar_t ob[64] = {};
        swprintf(ob, 64, T(L"\x00E7\x0131k\x0131\x015F ~%d FPS"), rc.fps * fgm);
        fgv += L"  (" + std::wstring(ob) + L")";
    }
    std::wstring upv = std::string(rc.upscaler) == "dlss" ? L"DLSS" : (std::string(rc.upscaler) == "xess" ? L"XeSS" : L"FSR");
    upv += L"  \x2022  " + std::wstring(T(lv >= 2 ? L"Kalite" : lv == 1 ? L"Dengeli" : L"Performans"));
    std::wstring texv = T(lv == 0 ? L"1 Seviye D\x00FC\x015F\x00FCk" : L"Tam");
    struct KV { const wchar_t* k; std::wstring v; };
    const KV kv[5] = {{L"Kalite Paketi", std::wstring(T(kLevelNames[lv]))},
                      {L"FPS S\x0131n\x0131r\x0131", std::to_wstring(rc.fps)},
                      {L"Kare Olu\x015Fturma", fgv},
                      {L"\x00D6l\x00E7" L"ekleyici", upv},
                      {L"Doku Detay\x0131", texv}};
    Font kf(&ff, 11.0f * s, FontStyleRegular, UnitPoint), vf(&ff, 11.0f * s, FontStyleBold, UnitPoint);
    for (int i = 0; i < 5; ++i) {
        REAL y = boxY + 8.0f * s + i * rowH;
        if (i > 0) { SolidBrush ln(Color(20, 255, 255, 255)); g.FillRectangle(&ln, rx + 18.0f * s, y, rw - 36.0f * s, 1.0f * s); }
        ui::Text(g, T(kv[i].k), kf, rx + 20.0f * s, y + (rowH - kf.GetHeight(&g)) / 2, muted);
        std::wstring v = ui::Ellipsize(g, kv[i].v, vf, rw * 0.6f);
        REAL star = (i == 0 && lv == rc.tier) ? 22.0f * s : 0.0f;
        ui::Text(g, v, vf, rx + rw - 20.0f * s - star - ui::TextW(g, v, vf), y + (rowH - vf.GetHeight(&g)) / 2, white);
        if (star > 0) { SolidBrush sb(Color(255, 255, 209, 102)); ui::StarIcon(g, rx + rw - 20.0f * s - 7.0f * s, y + rowH / 2, 7.0f * s, sb); }
    }

    REAL my = boxY + rowH * 5 + 26.0f * s;
    Font capF(&hf, 8.8f * s, FontStyleRegular, UnitPoint);
    SolidBrush capBr(Color(170, 255, 255, 255));
    ui::Track(g, T(L"AKICILIK MODU"), capF, rx, my, capBr, 3.0f * s);
    REAL mpy = my + 20.0f * s, mw = (rw - 10.0f * s) / 2, mh = 38.0f * s;
    Font pf(&hf, 9.5f * s, FontStyleRegular, UnitPoint);
    const wchar_t* modeLabels[2] = {L"Dengeli", L"Y\x00FCksek Ak\x0131" L"c\x0131l\x0131k"};
    for (int i = 0; i < 2; ++i) {
        REAL x = rx + i * (mw + 10.0f * s);
        bool on = i == md, hv = g_hoverId == HIT_KZ_SYS_MODE + i;
        if (on) {
            std::unique_ptr<LinearGradientBrush> b(ui::Vice(x, x + mw));
            ui::FillRound(g, x, mpy, mw, mh, 6.0f * s, *b);
        } else {
            SolidBrush b(hv ? Color(48, 255, 255, 255) : Color(20, 255, 255, 255));
            ui::FillRound(g, x, mpy, mw, mh, 6.0f * s, b);
            Pen pn(Color(hv ? 140 : 58, 255, 255, 255), 1.0f * s);
            ui::StrokeRound(g, x, mpy, mw, mh, 6.0f * s, pn);
        }
        std::wstring t = ui::Upper(T(modeLabels[i]));
        REAL star = (i == 1) ? 16.0f * s : 0.0f;
        REAL tw = ui::TrackW(g, t, pf, 1.1f * s), tx = x + (mw - tw - star) / 2;
        ui::Track(g, t, pf, tx, mpy + (mh - pf.GetHeight(&g)) / 2, white, 1.1f * s);
        if (star > 0) { SolidBrush sb(on ? Color(255, 255, 255, 255) : Color(255, 255, 209, 102)); ui::StarIcon(g, tx + tw + 10.0f * s, mpy + mh / 2, 5.2f * s, sb); }
        g_hitZones.push_back({HIT_KZ_SYS_MODE + i, RectF(x, mpy, mw, mh)});
    }
    ui::Text(g, T(L"\x00D6nerilen: Y\x00FCksek Ak\x0131" L"c\x0131l\x0131k \x2014 4X k\x0131r\x0131lmalar\x0131n\x0131 azaltan optimizasyon uygulan\x0131r."), fSmall, rx, mpy + mh + 6.0f * s, cyanBr);

    REAL ly = mpy + mh + 32.0f * s;
    ui::Track(g, T(L"SEV\x0130YE"), capF, rx, ly, capBr, 3.0f * s);
    REAL py = ly + 20.0f * s, pg = 8.0f * s, pw = (rw - 3 * pg) / 4, ph = 36.0f * s;
    for (int i = 0; i < 4; ++i) {
        REAL x = rx + i * (pw + pg);
        bool on = i == lv, hv = g_hoverId == HIT_KZ_SYS_LEVEL + i;
        if (on) {
            std::unique_ptr<LinearGradientBrush> b(ui::Vice(x, x + pw));
            ui::FillRound(g, x, py, pw, ph, 6.0f * s, *b);
        } else {
            SolidBrush b(hv ? Color(48, 255, 255, 255) : Color(20, 255, 255, 255));
            ui::FillRound(g, x, py, pw, ph, 6.0f * s, b);
            Pen pn(Color(hv ? 140 : 58, 255, 255, 255), 1.0f * s);
            ui::StrokeRound(g, x, py, pw, ph, 6.0f * s, pn);
        }
        std::wstring t = ui::Upper(T(kLevelNames[i]));
        REAL star = (i == rc.tier) ? 16.0f * s : 0.0f;
        REAL tw = ui::TrackW(g, t, pf, 1.1f * s), tx = x + (pw - tw - star) / 2;
        ui::Track(g, t, pf, tx, py + (ph - pf.GetHeight(&g)) / 2, white, 1.1f * s);
        if (star > 0) { SolidBrush sb(on ? Color(255, 255, 255, 255) : Color(255, 255, 209, 102)); ui::StarIcon(g, tx + tw + 10.0f * s, py + ph / 2, 5.2f * s, sb); }
        g_hitZones.push_back({HIT_KZ_SYS_LEVEL + i, RectF(x, py, pw, ph)});
    }
    REAL ay = py + ph + 12.0f * s;
    std::wstring al = T(L"BU AYARLARI UYGULA");
    Font abF(&hf, 12.0f * s, FontStyleRegular, UnitPoint);
    REAL aw = std::max(270.0f * s, ui::TrackW(g, al, abF, 2.0f * s) + 70.0f * s);
    if (ay + 48.0f * s <= bottom + 8.0f * s) ui::PrimaryBtn(g, HIT_KZ_SYS_APPLY, rx, ay, std::min(aw, rw), 48.0f * s, al, s);
    REAL ny = ry + 4.0f * s;
    if (ny + 56.0f * s <= bottom + 8.0f * s)
        g.DrawString(T(L"Dengeli: kararl\x0131 FPS, minimum gecikme. Y\x00FCksek Ak\x0131" L"c\x0131l\x0131k (\x00F6nerilen): 4X k\x0131r\x0131lma azalt\x0131" L"c\x0131 optimizasyonla en ak\x0131" L"c\x0131 deneyim."),
                     -1, &val, RectF(cx, ny, lw, 68.0f * s), nullptr, &faint);
}

static void DrawSupportTab(Graphics& g, REAL cx, REAL cy, REAL right, REAL bottom, REAL s) {
    FontFamily hf(ui::HeavyFamily()), sf(ui::SemiFamily());
    SolidBrush white(Color(255, 255, 255, 255));
    SolidBrush bodyBr(Color(232, 234, 232, 248));
    SolidBrush cyanBr(Color(255, 0, 245, 212));
    Font bodyF(&sf, std::max(9.8f, 10.2f * s), FontStyleRegular, UnitPoint);
    Font urlF(&hf, 9.6f * s, FontStyleRegular, UnitPoint);

    REAL rw = right - cx;
    struct CardDef {
        REAL yOff, h;
        const wchar_t* title;
        const wchar_t* body;
        bool hasAction;
    };
    const CardDef cards[4] = {
        {0.0f, 128.0f, L"ZORLU S\u00DCRE\u00C7 VE TOPLULUK V\u0130ZYONU",
         L"Kozmos; GTA VI'y\u0131 PC'de y\u00FCksek ak\u0131c\u0131l\u0131k, \u00F6zel optimizasyonlar, \u00E7evrimi\u00E7i Co-op / Multiplayer altyap\u0131s\u0131, oyun i\u00E7i Kozmos Men\u00FC (F4 hile, ara\u00E7 & mod men\u00FCs\u00FC, F10 grafik & canl\u0131 kontroller, Home m\u00FCzik & h\u0131zl\u0131 ara\u00E7lar), T\u00FCrk\u00E7e aray\u00FCz, T\u00FCrk\u00E7e altyaz\u0131 ve T\u00FCrk\u00E7e dublajla en iyi deneyime ula\u015Ft\u0131rmak i\u00E7in b\u00FCy\u00FCk bir emek ve zaman harcanarak geli\u015Ftirilen ba\u011F\u0131ms\u0131z bir projedir. Projenin kesintisiz s\u00FCrd\u00FCr\u00FClebilmesi ve yeni i\u00E7eriklerin h\u0131zla tamamlanabilmesi topluluk deste\u011Fiyle m\u00FCmk\u00FCn olmaktad\u0131r.",
         false},
        {136.0f, 134.0f, L"T\u00DCRK\u00C7E DUBLAJ VE B\u00DCT\u00C7E MAL\u0130YET\u0130",
         L"Projedeki en a\u011F\u0131r emek ve b\u00FCt\u00E7e kalemi tam T\u00FCrk\u00E7e dublajd\u0131r. Karakterlere uygun do\u011Fal seslendirmeler, sahne bazl\u0131 zamanlama senkronizasyonu ve st\u00FCdyo kalitesindeki ses \u00FCretim servisleri ciddi bir maliyet olu\u015Fturmaktad\u0131r. \u015Eu an a\u00E7\u0131l\u0131\u015F sinematikleri prolog demosu olarak sunulmakta; ana hik\u00E2yedeki t\u00FCm ara sahneleri ve g\u00F6rev diyaloglar\u0131n\u0131 eksiksiz tamamlayabilmemiz i\u00E7in topluluk deste\u011Fi b\u00FCy\u00FCk \u00F6nem ta\u015F\u0131maktad\u0131r.",
         false},
        {278.0f, 146.0f, L"T\u00DCM DESTEK VE G\u00DCNCELLEMELER DISCORD'DA",
         L"Tam T\u00FCrk\u00E7e dublaj\u0131n tamamlanmas\u0131na g\u00F6n\u00FCll\u00FC maddi destek olmak, g\u00FCncel Kozmos Launcher, Multiplayer (Co-op) ve oyun i\u00E7i mod men\u00FCs\u00FC s\u00FCr\u00FCmlerini indirmek, geli\u015Ftirme s\u00FCrecini yak\u0131ndan takip etmek i\u00E7in t\u00FCm destek ve payla\u015F\u0131mlar yaln\u0131zca Discord sunucumuz \u00FCzerinden y\u00FCr\u00FCt\u00FClmektedir.",
         true},
        {432.0f, 74.0f, L"ALTYAPI VE A\u00C7IK KAYNAK B\u0130LD\u0130R\u0130M\u0130",
         L"Altyap\u0131: VODKA (GPL-3.0) \u00E7atal\u0131 Kozmos \u00C7ekirdek; Aray\u00FCz, T\u00FCrk\u00E7e Dublaj, M\u00FCzik, Mod & Kontrol sistemleri Kozmos ekibi taraf\u0131ndan geli\u015Ftirilmi\u015Ftir.",
         false}
    };

    for (const CardDef& cd : cards) {
        REAL y = cy + cd.yOff * s;
        REAL h = cd.h * s;
        if (y + h > bottom + 12.0f * s) h = std::max(64.0f * s, bottom + 8.0f * s - y);
        SolidBrush cBg(Color(145, 16, 12, 30));
        Pen cBd(Color(38, 255, 255, 255), 1.0f * s);
        ui::FillRound(g, cx, y, rw, h, 10.0f * s, cBg);
        ui::StrokeRound(g, cx, y, rw, h, 10.0f * s, cBd);
        std::unique_ptr<LinearGradientBrush> topStripe(ui::Vice(cx + 16.0f * s, cx + 180.0f * s));
        ui::FillRound(g, cx + 18.0f * s, y + 14.0f * s, 26.0f * s, 3.0f * s, 1.5f * s, *topStripe);
        Font eyeF(&hf, 9.0f * s, FontStyleRegular, UnitPoint);
        ui::Track(g, T(cd.title), eyeF, cx + 52.0f * s, y + 9.0f * s, cyanBr, 2.2f * s);
        g.DrawString(T(cd.body), -1, &bodyF, RectF(cx + 18.0f * s, y + 34.0f * s, rw - 36.0f * s, h - (cd.hasAction ? 84.0f * s : 38.0f * s)), nullptr, &bodyBr);

        if (cd.hasAction) {
            REAL btnY = y + h - 48.0f * s;
            std::wstring dl = T(L"DISCORD SUNUCUSUNA KATIL");
            REAL btnW = std::max(270.0f * s, ui::TextW(g, dl, urlF) + 76.0f * s);
            ui::DiscordBtn(g, HIT_BTN_DISCORD, cx + 18.0f * s, btnY, btnW, 38.0f * s, dl, s);

            const wchar_t* urlTxt = L"discord.gg/xC7tJPDtSa";
            REAL ux = cx + 18.0f * s + btnW + 14.0f * s;
            REAL uw = std::min(rw - (ux - cx) - 18.0f * s, ui::TextW(g, urlTxt, urlF) + 36.0f * s);
            if (uw > 120.0f * s) {
                float hv = g_animUi.GetHover(HIT_BTN_DISCORD);
                SolidBrush ub(Color(static_cast<BYTE>(34 + 34 * hv), 255, 255, 255));
                Pen up(Color(static_cast<BYTE>(58 + 90 * hv), 0, 245, 212), 1.0f * s);
                ui::FillRound(g, ux, btnY, uw, 38.0f * s, 10.0f * s, ub);
                ui::StrokeRound(g, ux, btnY, uw, 38.0f * s, 10.0f * s, up);
                StringFormat sfC;
                sfC.SetAlignment(StringAlignmentCenter);
                sfC.SetLineAlignment(StringAlignmentCenter);
                g.DrawString(urlTxt, -1, &urlF, RectF(ux, btnY, uw, 38.0f * s), &sfC, &white);
                g_hitZones.push_back({HIT_BTN_DISCORD, RectF(ux, btnY, uw, 38.0f * s)});
            }
        }
    }
}

static void DrawSettings(Graphics& g, REAL sw, REAL sh, REAL s) {
    using namespace kz;
    g_hitZones.clear();
    FontFamily ff(kzl::UiFont()), hf(ui::HeavyFamily()), sf(ui::SemiFamily());
    Font titleFont(&ff, 16.5f * s, FontStyleBold, UnitPoint);
    Font tabFont(&ff, 10.2f * s, FontStyleBold, UnitPoint);
    Font labelFont(&ff, 10.4f * s, FontStyleBold, UnitPoint);
    Font hintFont(&sf, std::max(8.4f, 8.6f * s), FontStyleRegular, UnitPoint);
    Font optFont(&ff, 9.2f * s, FontStyleBold, UnitPoint);
    Font infoFont(&sf, std::max(9.6f, 9.8f * s), FontStyleRegular, UnitPoint);
    SolidBrush whiteBr(Color(255, 248, 248, 255));
    SolidBrush mutedBr(Color(255, 206, 202, 232));
    SolidBrush cyanBr(Color(255, 110, 235, 225));
    SolidBrush pinkBr(Color(255, 255, 77, 184));
    StringFormat sfCenter;
    sfCenter.SetAlignment(StringAlignmentCenter);
    sfCenter.SetLineAlignment(StringAlignmentCenter);
    StringFormat sfLeftMid;
    sfLeftMid.SetLineAlignment(StringAlignmentCenter);

    // ust bar altindaki alani hafif karart
    {
        SolidBrush bgDim(Color(115, 8, 6, 16));
        g.FillRectangle(&bgDim, 0.0f, 65.0f * s, sw, sh - 65.0f * s);
    }

    // ust sag pencere dugmeleri
    {
        REAL cw = 32.0f * s, ch = 28.0f * s, cyW = 18.0f * s;
        REAL xClose = sw - 22.0f * s - cw;
        REAL xMin = xClose - 6.0f * s - cw;
        ui::WinCtrlBtn(g, HIT_WIN_MIN, xMin, cyW, cw, ch, 0, s, false);
        ui::WinCtrlBtn(g, HIT_WIN_CLOSE, xClose, cyW, cw, ch, 3, s, true);
    }

    REAL leftX = 48.0f * s;
    ui::Eyebrow(g, T(L"AYARLAR"), leftX, 82.0f * s, s);
    (void)cyanBr;

    REAL px = leftX, py = 112.0f * s, pw = sw - 96.0f * s, ph = sh - py - 44.0f * s;
    ui::Panel(g, px, py, pw, ph, s);

    REAL tabX = px + 18.0f * s, tabY = py + 20.0f * s, tabW = 210.0f * s, tabH = 42.0f * s;
    for (int t = 0; t < T__COUNT; ++t) {
        REAL ty = tabY + t * (tabH + 6.0f * s);
        bool sel = (S.tab == t);
        float hv = g_animUi.GetHover(HIT_KZ_TAB_BASE + t);
        REAL offX = sel ? 4.0f * s : 2.5f * hv * s;
        SolidBrush tb(sel ? Color(235, 38, 24, 58) : Color(static_cast<BYTE>(135 + 65 * hv), static_cast<BYTE>(18 + 16 * hv), static_cast<BYTE>(14 + 12 * hv), static_cast<BYTE>(32 + 24 * hv)));
        Pen tp(sel ? Color(85, 255, 255, 255) : Color(static_cast<BYTE>(18 + 65 * hv), 255, 255, 255), 1.0f * s);
        DrawRoundFilled(g, tabX + offX, ty, tabW - offX, tabH, 10.0f * s, tb, &tp);
        if (sel) {
            LinearGradientBrush stripe(PointF(tabX + offX, ty), PointF(tabX + offX, ty + tabH), Color(255, 255, 42, 146), Color(255, 0, 245, 212));
            DrawRoundFilled(g, tabX + offX, ty + 9.0f * s, 4.0f * s, tabH - 18.0f * s, 2.0f * s, stripe);
        }
        std::wstring name = T(kTabNames[t]);
        if (t == T_GUNCEL && S.updAvailable) name += L"  \x25CF";
        g.DrawString(name.c_str(), -1, &tabFont, RectF(tabX + offX + 18.0f * s, ty, tabW - offX - 24.0f * s, tabH), &sfLeftMid, (t == T_GUNCEL && S.updAvailable) ? &pinkBr : &whiteBr);
        g_hitZones.push_back({HIT_KZ_TAB_BASE + t, RectF(tabX, ty, tabW, tabH)});
    }
    if (ph > 440.0f * s) {
        ui::DiscordBtn(g, HIT_BTN_DISCORD, tabX, py + ph - 58.0f * s, tabW, 40.0f * s, L"DISCORD", s);
    }

    REAL cx = tabX + tabW + 30.0f * s, cy = py + 20.0f * s;
    REAL optX = cx + 278.0f * s;
    REAL contentRight = px + pw - 24.0f * s;
    REAL bh = 48.0f * s, bwSave = 200.0f * s, bwBack = 160.0f * s;
    REAL by = py + ph - bh - 18.0f * s;
    REAL bxSave = px + pw - bwSave - 24.0f * s;
    REAL bxBack = bxSave - bwBack - 12.0f * s;

    g.DrawString(T(kTabNames[S.tab]), -1, &titleFont, PointF(cx, cy - 2.0f * s), &whiteBr);
    cy += 42.0f * s;
    if (S.tab == T_SISTEM) DrawSystemTab(g, cx, cy, contentRight, by - 14.0f * s, s);
    if (S.tab == T_DESTEK) DrawSupportTab(g, cx, cy, contentRight, by - 14.0f * s, s);

    if (S.tab == T_GRAFIK) {
        kzsf::Safe sfBar = kzsf::Profile(S.hw);
        Row* prB = FindRow(R_PRESET);
        int tB = (prB && prB->sel >= 0 && prB->sel < 4) ? prB->sel : (S.hw.bottleneckClass == 0 ? 0 : 2);
        int estMB = kzsc::EstimateVramMB(tB, SelVal(R_RES), SelVal(R_TEXDETAIL), SelVal(R_FG), sfBar.rtLow);
        unsigned long long totMB = S.hw.vramMB > 0 ? S.hw.vramMB : 8192ull;
        double estGB = estMB / 1024.0, totGB = totMB / 1024.0;
        double ratio = std::min(1.15, (double)estMB / (double)totMB);
        REAL bwV = contentRight - cx, bhV = 42.0f * s;
        SolidBrush vBg(Color(150, 14, 10, 28));
        Pen vBd(Color(38, 255, 255, 255), 1.0f * s);
        DrawRoundFilled(g, cx, cy, bwV, bhV, 8.0f * s, vBg, &vBd);
        wchar_t vb[160] = {};
        swprintf(vb, 160, T(L"Canl\x0131 VRAM B\x00FCt\x00E7" L"esi: ~%.1f / %.1f GB  \x2022  Donan\x0131m S\x0131n\x0131f\x0131: %ls"),
                 estGB, totGB,
                 S.hw.bottleneckClass == 0 ? T(L"Giri\x015F/Optimizasyon") : (S.hw.bottleneckClass == 2 ? T(L"Y\x00FCksek") : T(L"Orta")));
        Color barCol = (ratio > 0.92) ? Color(255, 255, 86, 118) : (ratio > 0.78) ? Color(255, 255, 198, 86) : Color(255, 0, 232, 196);
        SolidBrush vcBr(barCol);
        ui::Text(g, vb, hintFont, cx + 14.0f * s, cy + 5.0f * s, whiteBr);
        REAL trX = cx + 14.0f * s, trY = cy + 26.0f * s, trW = bwV - 28.0f * s, trH = 7.0f * s;
        SolidBrush trBg(Color(36, 255, 255, 255));
        ui::FillRound(g, trX, trY, trW, trH, 3.5f * s, trBg);
        ui::FillRound(g, trX, trY, std::max(8.0f * s, (REAL)(trW * std::min(1.0, ratio))), trH, 3.5f * s, vcBr);
        cy += bhV + 10.0f * s;
    }

    bool useRowScroll = (S.tab != T_SISTEM && S.tab != T_DESTEK && S.tab != T_KONTROL);
    REAL listTop = cy, listBottom = by - 14.0f * s;
    REAL listH = std::max(100.0f * s, listBottom - listTop);
    struct ModPill { int slot; REAL rx, ry, w, h; std::wstring label; bool on; };
    std::vector<ModPill> modPills;
    REAL modPillsH = 0.0f;
    if (S.tab == T_OYUN) {
        REAL maxModW = (contentRight - 14.0f * s) - cx;
        REAL pxM = 0.0f, pyM = 0.0f, phM = 34.0f * s, stepY = 40.0f * s;
        int slot = 0;
        for (const auto& m : S.mods) {
            if (m.locked) continue;
            std::wstring lab = ui::Upper(ModLabel(m)) + (m.on ? L"  \x25CF " + std::wstring(T(L"A\x00C7IK")) : L"  \x25CB " + std::wstring(T(L"KAPALI")));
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
        for (size_t ri = 0; ri < S.rows.size(); ++ri) {
            const Row& r = S.rows[ri];
            if (r.tab != S.tab) continue;
            if ((r.id == R_UPD_AUTO || r.id == R_UPD_CHANNEL) && IsKozmosCore()) continue;
            if (r.kind == K_INFO) {
                totalRowH += 26.0f * s + static_cast<REAL>(r.lines.size()) * 22.0f * s
                           + (r.id == R_MODS ? modPillsH : 0.0f)
                           + ((r.id == R_UPD_PKG && S.ghInstalling) ? 40.0f * s : 0.0f) + 6.0f * s
                           + (r.actions.empty() ? 0.0f : 44.0f * s) + 14.0f * s;
            } else {
                totalRowH += 50.0f * s;
            }
        }
        S.tabScrollMax = std::max(0, static_cast<int>(ceilf(totalRowH - listH)));
        S.tabScroll = std::max(0, std::min(S.tabScroll, S.tabScrollMax));
    } else {
        S.tabScroll = 0;
        S.tabScrollMax = 0;
    }

    REAL rowRight = (useRowScroll && S.tabScrollMax > 0) ? (contentRight - 14.0f * s) : contentRight;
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

    for (size_t ri = 0; ri < S.rows.size(); ++ri) {
        Row& r = S.rows[ri];
        if (r.tab != S.tab) continue;
        if ((r.id == R_UPD_AUTO || r.id == R_UPD_CHANNEL) && IsKozmosCore()) continue;  // Kozmos cekirdeginde gecersiz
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
                SolidBrush trBg(Color(210, 18, 12, 34));
                Pen trPen(Color(90, 255, 255, 255), 1.0f * s);
                DrawRoundFilled(g, bxBar, byBar, bwBar, bhBar, 7.0f * s, trBg, &trPen);
                int pctClamped = std::max(2, std::min(100, S.ghPct));
                REAL fillW = bwBar * (static_cast<REAL>(pctClamped) / 100.0f);
                LinearGradientBrush fillBr(PointF(bxBar, byBar), PointF(bxBar + bwBar, byBar + bhBar),
                                           Color(255, 255, 60, 172), Color(255, 0, 245, 212));
                DrawRoundFilled(g, bxBar, byBar, fillW, bhBar, 7.0f * s, fillBr);
                SolidBrush cyBr(Color(245, 0, 245, 212));
                g.DrawString(S.ghPhase.c_str(), -1, &infoFont, PointF(bxBar, byBar + bhBar + 4.0f * s), &cyBr);
                ly += 40.0f * s;
            }
            if (r.id == R_MODS && !modPills.empty()) {
                REAL mpTop = ly + 4.0f * s;
                for (const auto& mp : modPills) {
                    int hidM = HIT_KZ_MOD_BASE + mp.slot;
                    float hv = g_animUi.GetHover(hidM);
                    REAL pxM = cx + mp.rx, pyM = mpTop + mp.ry - 1.2f * hv * s;
                    SolidBrush mb(mp.on
                        ? Color(static_cast<BYTE>(200 + 40 * hv), 14, static_cast<BYTE>(54 + 14 * hv), static_cast<BYTE>(48 + 14 * hv))
                        : Color(static_cast<BYTE>(175 + 45 * hv), static_cast<BYTE>(24 + 16 * hv), static_cast<BYTE>(18 + 14 * hv), static_cast<BYTE>(38 + 24 * hv)));
                    Pen mpPen(mp.on
                        ? Color(static_cast<BYTE>(160 + 85 * hv), 0, 245, 212)
                        : Color(static_cast<BYTE>(48 + 110 * hv), 255, 255, 255), 1.0f * s);
                    DrawRoundFilled(g, pxM, pyM, mp.w, mp.h, 9.0f * s, mb, &mpPen);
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
                REAL bw = m.Width + 36.0f * s, bhA = 36.0f * s;
                int hid = HIT_KZ_ACTION_BASE + (int)ri * 8 + (int)ai;
                float hv = g_animUi.GetHover(hid);
                bool disabled = S.updBusy && (act.first == A_UPD_CHECK || act.first == A_UPD_NOW || act.first == A_UPD_ROLLBACK);
                bool primary = (act.first == A_UPD_NOW || act.first == A_PKG_RESTART);
                bool isDiscord = (act.first == A_OPEN_DISCORD);
                REAL ayBtn = ay - (disabled ? 0.0f : 1.5f * hv * s);
                if (primary) {
                    LinearGradientBrush pb(PointF(ax, ayBtn), PointF(ax + bw, ayBtn + bhA),
                                           Color(255, 242, static_cast<BYTE>(56 + 34 * hv), static_cast<BYTE>(158 + 30 * hv)),
                                           Color(255, 255, 146, 86));
                    DrawRoundFilled(g, ax, ayBtn, bw, bhA, 10.0f * s, pb);
                } else if (isDiscord) {
                    LinearGradientBrush db(PointF(ax, ayBtn), PointF(ax + bw, ayBtn + bhA),
                                           Color(255, static_cast<BYTE>(88 + 18 * hv), static_cast<BYTE>(101 + 20 * hv), 242),
                                           Color(255, static_cast<BYTE>(71 + 18 * hv), static_cast<BYTE>(82 + 18 * hv), 214));
                    Pen dp(Color(static_cast<BYTE>(60 + 135 * hv), 255, 255, 255), 1.0f * s);
                    DrawRoundFilled(g, ax, ayBtn, bw, bhA, 10.0f * s, db, &dp);
                } else {
                    SolidBrush bb(disabled ? Color(120, 30, 26, 40) : Color(static_cast<BYTE>(180 + 45 * hv), static_cast<BYTE>(24 + 14 * hv), static_cast<BYTE>(28 + 20 * hv), static_cast<BYTE>(48 + 30 * hv)));
                    Pen bp(disabled ? Color(60, 90, 90, 110) : Color(static_cast<BYTE>(34 + 130 * hv), 255, 255, 255), 1.0f * s);
                    DrawRoundFilled(g, ax, ayBtn, bw, bhA, 10.0f * s, bb, &bp);
                }
                g.DrawString(act.second.c_str(), -1, &optFont, RectF(ax, ayBtn, bw, bhA), &sfCenter, disabled ? &mutedBr : &whiteBr);
                if (!disabled) pushRowHit(hid, RectF(ax, ay, bw, bhA));
                ax += bw + 10.0f * s;
            }
            cy = ay + (r.actions.empty() ? 0.0f : 44.0f * s) + 14.0f * s;
            continue;
        }
        if (useRowScroll && (cy + 50.0f * s < listTop - 4.0f || cy > listBottom + 4.0f)) {
            cy += 50.0f * s;
            continue;
        }

        g.DrawString(r.label.c_str(), -1, &labelFont, PointF(cx, cy + 2.0f * s), &whiteBr);
        if (!r.hint.empty()) g.DrawString(r.hint.c_str(), -1, &hintFont, RectF(cx, cy + 24.0f * s, optX - cx - 12.0f * s, 28.0f * s), nullptr, &mutedBr);

        if (r.kind == K_CHOICE) {
            REAL ox = optX, oh = 34.0f * s;
            for (size_t oi = 0; oi < r.opts.size(); ++oi) {
                RectF m;
                g.MeasureString(r.opts[oi].label.c_str(), -1, &optFont, PointF(0, 0), &m);
                REAL ow = std::max(m.Width + 28.0f * s, 58.0f * s);
                if (ox + ow > rowRight) break;
                int hid = HIT_KZ_OPT_BASE + (int)ri * 20 + (int)oi;
                bool sel = (r.sel == (int)oi);
                float hv = g_animUi.GetHover(hid);
                REAL pyPill = cy - (sel ? 0.0f : 1.2f * hv * s);
                if (sel) {
                    LinearGradientBrush sb(PointF(ox, pyPill), PointF(ox + ow, pyPill + oh), ui::kPink, ui::kOrange);
                    DrawRoundFilled(g, ox, pyPill, ow, oh, 17.0f * s, sb);
                    Pen sr(Color(static_cast<BYTE>(95 + 80 * hv), 255, 255, 255), 1.0f * s);
                    ui::StrokeRound(g, ox, pyPill, ow, oh, 17.0f * s, sr);
                } else {
                    SolidBrush ob(Color(static_cast<BYTE>(175 + 48 * hv), static_cast<BYTE>(22 + 18 * hv), static_cast<BYTE>(16 + 16 * hv), static_cast<BYTE>(38 + 28 * hv)));
                    Pen op(Color(static_cast<BYTE>(34 + 120 * hv), 255, 255, 255), 1.0f * s);
                    DrawRoundFilled(g, ox, pyPill, ow, oh, 17.0f * s, ob, &op);
                }
                g.DrawString(r.opts[oi].label.c_str(), -1, &optFont, RectF(ox, pyPill, ow, oh), &sfCenter, &whiteBr);
                pushRowHit(hid, RectF(ox, cy, ow, oh));
                ox += ow + 8.0f * s;
            }
            if (r.id == R_KEYS) {
                std::wstring rst = T(L"VARSAYILANA SIFIRLA");
                Font gbF(&hf, 10.6f * s, FontStyleRegular, UnitPoint);
                REAL rw = std::max(196.0f * s, ui::TrackW(g, rst, gbF, 1.5f * s) + 34.0f * s);
                if (ox + rw <= rowRight) {
                    ui::GhostBtn(g, HIT_KZ_BIND_RESET, rowRight - rw, cy - 1.0f * s, rw, oh + 2.0f * s, rst, s);
                }
            }
        } else if (r.kind == K_TEXT) {
            REAL fw = std::min(380.0f * s, rowRight - optX), fh = 36.0f * s;
            bool foc = (S.focusRow == (int)ri);
            SolidBrush fb(Color(255, 11, 8, 22));
            Pen fp(foc ? Color(255, 0, 245, 212) : Color(150, 120, 110, 160), (foc ? 1.8f : 1.1f) * s);
            DrawRoundFilled(g, optX, cy - 1.0f * s, fw, fh, 6.0f * s, fb, &fp);
            std::wstring disp = r.text + ((foc && (GetTickCount64() / 500) % 2 == 0) ? L"|" : L"");
            g.DrawString(disp.c_str(), -1, &optFont, RectF(optX + 14.0f * s, cy - 1.0f * s, fw - 28.0f * s, fh), &sfLeftMid, &whiteBr);
            pushRowHit(HIT_KZ_FIELD_BASE + (int)ri, RectF(optX, cy - 1.0f * s, fw, fh));
        }
        cy += 50.0f * s;
    }

    if (useRowScroll) {
        g.Restore(listClip);
        if (S.tabScrollMax > 0) {
            REAL sbX = contentRight - 6.0f * s, sbY = listTop + 4.0f * s, sbH = listH - 8.0f * s;
            REAL thumbH = std::max(28.0f * s, sbH * listH / std::max(listH, totalRowH));
            REAL thumbY = sbY + (sbH - thumbH) * static_cast<REAL>(S.tabScroll) / static_cast<REAL>(S.tabScrollMax);
            SolidBrush trk(Color(34, 255, 255, 255)), thm(ui::A(ui::kPink, 185));
            ui::FillRound(g, sbX, sbY, 4.0f * s, sbH, 2.0f * s, trk);
            ui::FillRound(g, sbX, thumbY, 4.0f * s, thumbH, 2.0f * s, thm);
        }
    }

    if (S.tab == T_KONTROL) {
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

        Font capF(&hf, 8.6f * s, FontStyleRegular, UnitPoint);
        for (int rIdx = S.bindScroll; rIdx < std::min(totalRows, S.bindScroll + visRows); ++rIdx) {
            const BindVisRow& vr = vrows[rIdx];
            REAL rowY = gridY + pad + (rIdx - S.bindScroll) * (cellH + rowGap);
            if (vr.isHeader) {
                std::unique_ptr<LinearGradientBrush> accent(ui::Vice(gridX + pad, gridX + pad + 24.0f * s));
                ui::FillRound(g, gridX + pad, rowY + cellH * 0.5f - 2.0f * s, 18.0f * s, 4.0f * s, 2.0f * s, *accent);
                std::wstring catTitle = vr.title ? T(vr.title) : L"";
                ui::Track(g, catTitle, capF, gridX + pad + 26.0f * s, rowY + (cellH - capF.GetHeight(&g)) * 0.5f, cyanBr, 1.8f * s);
                REAL lineX = gridX + pad + 36.0f * s + ui::TrackW(g, catTitle, capF, 1.8f * s);
                REAL lineRight = gridX + gridW - pad - 14.0f * s;
                if (lineRight > lineX + 12.0f * s) {
                    SolidBrush divBr(Color(34, 255, 255, 255));
                    g.FillRectangle(&divBr, lineX, rowY + cellH * 0.5f, lineRight - lineX, 1.0f * s);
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
                bool cap = (S.bindCapture == bi);
                bool hov = (g_hoverId == hid);
                bool mod = (kb.cur != kb.loaded);

                SolidBrush cBg(cap ? Color(220, 20, 56, 68) : (hov ? Color(200, 34, 25, 58) : Color(150, 20, 15, 36)));
                Pen cBd(cap ? ui::kCyan : (hov ? Color(210, 0, 245, 212) : (mod ? ui::kOrange : Color(42, 255, 255, 255))), (cap ? 1.6f : 1.0f) * s);
                ui::FillRound(g, bx, rowY, colW, cellH, 6.0f * s, cBg);
                ui::StrokeRound(g, bx, rowY, colW, cellH, 6.0f * s, cBd);

                std::wstring actLab = ui::Ellipsize(g, T(kb.label), optFont, colW * 0.54f);
                g.DrawString(actLab.c_str(), -1, &optFont, RectF(bx + 12.0f * s, rowY, colW * 0.54f, cellH), &sfLeftMid, &whiteBr);

                std::wstring keyText = cap ? T(L"TU\x015E" L"A BASIN...") : W(kb.cur);
                REAL pillW = std::max(92.0f * s, std::min(colW * 0.42f, ui::TextW(g, keyText, optFont) + 20.0f * s));
                REAL pillX = bx + colW - pillW - 7.0f * s, pillY = rowY + 4.0f * s, pillH = cellH - 8.0f * s;
                if (cap) {
                    SolidBrush kBg(ui::A(ui::kCyan, 52));
                    Pen kBd(ui::kCyan, 1.3f * s);
                    ui::FillRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBg);
                    ui::StrokeRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBd);
                } else {
                    SolidBrush kBg(Color(195, 14, 10, 26));
                    Pen kBd(mod ? ui::kOrange : Color(76, 255, 255, 255), 1.0f * s);
                    ui::FillRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBg);
                    ui::StrokeRound(g, pillX, pillY, pillW, pillH, 5.0f * s, kBd);
                }
                g.DrawString(keyText.c_str(), -1, &optFont, RectF(pillX, pillY, pillW, pillH), &sfCenter, cap ? &cyanBr : &whiteBr);
                g_hitZones.push_back({hid, RectF(bx, rowY, colW, cellH)});
            }
        }
        if (totalRows > visRows) {
            REAL sbX = gridX + gridW - 8.0f * s, sbY = gridY + pad, sbH = gridH - pad * 2;
            REAL thumbH = std::max(24.0f * s, sbH * visRows / totalRows);
            REAL thumbY = sbY + (sbH - thumbH) * S.bindScroll / std::max(1, totalRows - visRows);
            SolidBrush trk(Color(34, 255, 255, 255)), thm(ui::A(ui::kPink, 180));
            ui::FillRound(g, sbX, sbY, 4.0f * s, sbH, 2.0f * s, trk);
            ui::FillRound(g, sbX, thumbY, 4.0f * s, thumbH, 2.0f * s, thm);
        }
        std::wstring hintBar = (S.bindCapture >= 0)
            ? T(L"Klavye tu\u015Funa veya fare d\u00FC\u011Fmesine bas (Sol T\u0131k i\u00E7in bu kutuya tekrar t\u0131kla)  \u2022  ESC: \u0130ptal")
            : T(L"Tu\x015Fu de\x011Fi\x015Ftirmek i\x00E7in t\x0131kla, kayd\x0131rmak i\x00E7in fare tekerini kullan  \x2022  1/2/3: Sinyal  \x2022  4: HUD  \x2022  F4: Kozmos Men\x00FC");
        g.DrawString(hintBar.c_str(), -1, &infoFont, PointF(cx, gridY + gridH + 8.0f * s), S.bindCapture >= 0 ? &cyanBr : &mutedBr);
    }

    bool anyChange = AnyChange();
    ui::GhostBtn(g, HIT_KZ_BACK, bxBack, by, bwBack, bh, anyChange ? T(L"VAZGE\x00C7") : T(L"GER\x0130"), s);
    ui::PrimaryBtn(g, HIT_KZ_SAVE, bxSave, by, bwSave, bh, T(L"KAYDET"), s, false, anyChange);
    if (anyChange) g.DrawString(T(L"Kaydedilmemi\x015F de\x011Fi\x015Fiklikler var"), -1, &hintFont, PointF(cx, by + 15.0f * s), &pinkBr);
}

// Ayarlar ekranindaki tiklama. true: ayarlardan cikildi
static bool SettingsClick(HWND hwnd, int act) {
    using namespace kz;
    if (act >= HIT_KZ_MOD_BASE && act < HIT_KZ_MOD_BASE + 256) {
        ToggleMod(act - HIT_KZ_MOD_BASE);
        S.focusRow = -1;
        return false;
    }
    if (act >= HIT_KZ_BIND_BASE) {
        int bi = act - HIT_KZ_BIND_BASE;
        if (bi >= 0 && bi < (int)S.binds.size()) S.bindCapture = (S.bindCapture == bi) ? -1 : bi;
        S.focusRow = -1;
        return false;
    }
    S.bindCapture = -1;
    if (act == HIT_KZ_BIND_RESET) {
        std::string curProf = SelVal(R_KEYS);
        if (curProf.empty()) curProf = "kozmos-ozel";
        ResetBindsToDefault(curProf);
        ShowToast(T(L"Varsay\x0131lan tu\x015Flar y\x00FCklendi: KAYDET ile uygula"));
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
            if (r.id == R_KEYS) LoadBindsFromProfile(r.opts[oi].value, false);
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
        if (t >= 0 && t < T__COUNT) { S.tab = (Tab)t; S.focusRow = -1; S.tabScroll = 0; S.tabScrollMax = 0; }
        return false;
    }
    if (act == HIT_KZ_SAVE) {
        std::wstring err;
        int n = Save(err);
        if (n < 0) ShowToast(T(L"Kaydedilemedi: ") + err);
        else ShowToast(n ? T(L"Ayarlar kaydedildi \x2714") : T(L"De\x011Fi\x015Fiklik yok"));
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
