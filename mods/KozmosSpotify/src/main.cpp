#include <windows.h>
#include <shlwapi.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../../KozmosMenu/sdk/vicehook/inc/main.h"
#include "../../KozmosKeys/KozmosModBus.h"
#include "audio_engine.h"
#include "game_bridge.h"
#include "spotify_ui.h"
#include "user_data.h"

namespace {

HMODULE g_module = nullptr;
std::atomic<bool> g_stopping{false};
std::atomic<bool> g_initialized{false};

kzmusic::UserData g_data;
kzmusic::AudioEngine g_audio;
kzmusic::GameBridge g_bridge;
kzmusic::SpotifyUI g_ui;

static bool ExistsFileOrDir(const std::wstring& p, bool isDir) {
    DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return false;
    return isDir ? ((a & FILE_ATTRIBUTE_DIRECTORY) != 0) : ((a & FILE_ATTRIBUTE_DIRECTORY) == 0);
}

static std::wstring ModuleDir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(g_module, buf, MAX_PATH);
    PathRemoveFileSpecW(buf);
    return buf;
}

static std::string TrimStr(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n' || s.front() == '"')) s.erase(s.begin());
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '"')) s.pop_back();
    return s;
}

static void ParseIniFile(const std::wstring& path, std::vector<std::pair<std::string, std::string>>& kv) {
    std::string raw;
    if (!kzmusic::ReadWholeFileUtf8(path, raw)) return;
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t nl = raw.find('\n', pos);
        if (nl == std::string::npos) nl = raw.size();
        std::string line = TrimStr(raw.substr(pos, nl - pos));
        pos = nl + 1;
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = kzmusic::ToLowerAsciiTr(TrimStr(line.substr(0, eq)));
        std::string v = TrimStr(line.substr(eq + 1));
        kv.emplace_back(k, v);
    }
}

static int HotkeyFromName(const std::string& raw, std::string& labelOut) {
    std::string k = kzmusic::ToLowerAsciiTr(raw);
    if (k == "home" || k.empty()) { labelOut = "Home"; return VK_HOME; }
    if (k == "end") { labelOut = "End"; return VK_END; }
    if (k == "f1") { labelOut = "F1"; return VK_F1; }
    if (k == "f6") { labelOut = "F6"; return VK_F6; }
    if (k == "f7") { labelOut = "F7"; return VK_F7; }
    if (k == "f8") { labelOut = "F8"; return VK_F8; }
    if (k == "f9") { labelOut = "F9"; return VK_F9; }
    if (k == "f11") { labelOut = "F11"; return VK_F11; }
    if (k == "f12") { labelOut = "F12"; return VK_F12; }
    if (k == "pageup" || k == "pgup") { labelOut = "PgUp"; return VK_PRIOR; }
    if (k == "pagedown" || k == "pgdn") { labelOut = "PgDn"; return VK_NEXT; }
    if (k.size() == 1 && isalpha(uint8_t(k[0]))) {
        labelOut = std::string(1, char(toupper(uint8_t(k[0]))));
        return toupper(uint8_t(k[0]));
    }
    labelOut = "Home";
    return VK_HOME;
}

static std::wstring ResolveGameDir(const std::wstring& modsDir, const std::string& cfgGameDir) {
    if (!cfgGameDir.empty()) {
        std::wstring w = kzmusic::Utf8ToWide(cfgGameDir);
        if (ExistsFileOrDir(w + L"\\audio.rpf", false)) return w;
    }
    std::vector<std::pair<std::string, std::string>> kv;
    ParseIniFile(modsDir + L"\\KozmosRpfMods.ini", kv);
    for (const auto& p : kv) {
        if (p.first == "game_dir" && !p.second.empty()) {
            std::wstring w = kzmusic::Utf8ToWide(p.second);
            if (ExistsFileOrDir(w + L"\\audio.rpf", false)) return w;
        }
    }
    std::string txt;
    if (kzmusic::ReadWholeFileUtf8(modsDir + L"\\..\\game-dir.txt", txt)) {
        std::wstring w = kzmusic::Utf8ToWide(TrimStr(txt));
        if (ExistsFileOrDir(w + L"\\audio.rpf", false)) return w;
    }
    wchar_t exePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    PathRemoveFileSpecW(exePath);
    if (ExistsFileOrDir(std::wstring(exePath) + L"\\audio.rpf", false)) return exePath;
    return L"";
}

static std::wstring ResolveVicerpf(const std::wstring& modsDir, const std::wstring& modRoot) {
    std::wstring p1 = modRoot + L"\\tools\\vicerpf.exe";
    if (ExistsFileOrDir(p1, false)) return p1;
    std::wstring p2 = modsDir + L"\\..\\kozmos\\tools\\vicerpf.exe";
    if (ExistsFileOrDir(p2, false)) return p2;
    std::wstring p3 = L"D:\\KozmosDublaj\\vicerpf\\vicerpf-v0.3.3-windows-x64\\vicerpf.exe";
    if (ExistsFileOrDir(p3, false)) return p3;
    return L"";
}

static std::string ResolveLanguage(const std::wstring& modsDir, const std::string& cfgLang) {
    if (!cfgLang.empty()) {
        std::string l = kzmusic::ToLowerAsciiTr(cfgLang);
        if (l.rfind("en", 0) == 0) return "en";
        if (l.rfind("tr", 0) == 0) return "tr";
    }
    std::vector<std::pair<std::string, std::string>> kv;
    ParseIniFile(modsDir + L"\\KozmosMenu\\settings.ini", kv);
    for (const auto& p : kv) {
        if (p.first == "language" || p.first == "lang") {
            std::string l = kzmusic::ToLowerAsciiTr(p.second);
            if (l.rfind("en", 0) == 0) return "en";
            if (l.rfind("tr", 0) == 0) return "tr";
        }
    }
    return "tr";
}

static void EnsureInitialized() {
    if (g_initialized.exchange(true)) return;

    std::wstring modsDir = ModuleDir();
    std::wstring modRoot = modsDir + L"\\KozmosSpotify";
    SHCreateDirectoryExW(nullptr, modRoot.c_str(), nullptr);

    std::vector<std::pair<std::string, std::string>> kv;
    ParseIniFile(modRoot + L"\\config.ini", kv);

    std::string cfgGame, cfgKey = "Home", cfgLang;
    kzmusic::UiConfig ucfg;
    bool hasPhoneX = false, hasPhoneY = false;
    for (const auto& p : kv) {
        if (p.first == "game_dir") cfgGame = p.second;
        else if (p.first == "hotkey") cfgKey = p.second;
        else if (p.first == "language" || p.first == "lang") cfgLang = p.second;
        else if (p.first == "auto_resume") ucfg.autoResume = (p.second != "0" && kzmusic::ToLowerAsciiTr(p.second) != "false");
        else if (p.first == "auto_resume_radio") ucfg.autoResumeRadio = (p.second != "0" && kzmusic::ToLowerAsciiTr(p.second) != "false");
        else if (p.first == "phone_x") {
            float v = float(atof(p.second.c_str()));
            if (v >= -0.25f && v < 0.96f) { ucfg.phoneIconX = v; hasPhoneX = true; }
        }
        else if (p.first == "phone_y") {
            float v = float(atof(p.second.c_str()));
            if (v >= -0.25f && v < 0.96f) { ucfg.phoneIconY = v; hasPhoneY = true; }
        }
        else if (p.first == "phone_scale") {
            float v = float(atof(p.second.c_str()));
            if (v >= 0.5f && v <= 2.0f) ucfg.phoneIconScale = v;
        }
    }
    // Migrate v1/v2 hardcoded phone presets to automatic 4x4 phone grid mode (0 = auto)
    if (hasPhoneX && hasPhoneY &&
        ((fabsf(ucfg.phoneIconX - 0.448f) < 0.002f && fabsf(ucfg.phoneIconY - 0.625f) < 0.002f) ||
         (fabsf(ucfg.phoneIconX - 0.858f) < 0.002f && fabsf(ucfg.phoneIconY - 0.778f) < 0.002f))) {
        ucfg.phoneIconX = 0.0f;
        ucfg.phoneIconY = 0.0f;
    }

    ucfg.hotkeyVK = HotkeyFromName(cfgKey, ucfg.hotkeyLabel);
    ucfg.lang = ResolveLanguage(modsDir, cfgLang);

    std::wstring gameDir = ResolveGameDir(modsDir, cfgGame);
    std::wstring vicerpf = ResolveVicerpf(modsDir, modRoot);

    g_data.Initialize(modRoot);
    g_audio.Initialize(modRoot, gameDir, vicerpf);
    g_bridge.Initialize(modRoot);
    g_ui.Initialize(modRoot, &g_data, &g_audio, &g_bridge, ucfg);

    char msg[256];
    snprintf(msg, sizeof(msg), "KozmosSpotify: loaded %zu tracks, %zu stations (hotkey=%s)",
             g_data.Tracks().size(), g_data.Stations().size(), ucfg.hotkeyLabel.c_str());
    logLine(msg);
}

static void OnKeyboard(DWORD key, WORD /*repeats*/, BYTE scanCode, BOOL /*isExtended*/,
                       BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow) {
    if (isWithAlt || g_stopping.load() || !g_initialized.load()) return;
    if (!kozmos_bus::isEnabled(kozmos_bus::MOD_SPOTIFY) || kozmos_bus::isPanelOpen()) return;
    g_ui.OnKeyEvent(key, scanCode, wasDownBefore, isUpNow);
}

static void ScriptMain() {
    EnsureInitialized();
    while (!g_stopping.load()) {
        g_audio.NotifyScriptTick();
        if (kozmos_bus::isEnabled(kozmos_bus::MOD_SPOTIFY)) {
            if (kzmusic::GameInViewSafe()) {
                g_bridge.Update();
                g_ui.TickAndDraw();
            }
        } else if (g_ui.IsOpen()) {
            g_ui.SetOpen(false);
        }
        kozmos_bus::setOverlayOpen(kozmos_bus::OVL_SPOTIFY, g_ui.IsOpen());
        WAIT(0);
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        g_module = hModule;
        scriptRegister(hModule, ScriptMain);
        keyboardHandlerRegister(OnKeyboard);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true);
        kozmos_bus::setOverlayOpen(kozmos_bus::OVL_SPOTIFY, false);
        keyboardHandlerUnregister(OnKeyboard);
        scriptUnregister(hModule);
        g_ui.Shutdown();
        g_audio.Shutdown();
    }
    return TRUE;
}
