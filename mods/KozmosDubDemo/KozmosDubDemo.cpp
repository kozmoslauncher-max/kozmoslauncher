#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#pragma pack(push, 1)
struct Entity {
    uint64_t a = 0;
    uint64_t b = 0;
    bool valid() const { return a != 0 || b != 0; }
};
#pragma pack(pop)
static_assert(sizeof(Entity) == 16, "Entity must be 16 bytes");

typedef void (*KeyboardHandler)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended,
                                BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);
typedef void (*FnScriptRegister)(HMODULE module, void (*main)());
typedef void (*FnScriptUnregister)(HMODULE module);
typedef void (*FnScriptWait)(DWORD ms);
typedef void (*FnNativeInit)(uint64_t id);
typedef void (*FnNativePush64)(uint64_t val);
typedef uint64_t* (*FnNativeCall)();
typedef BOOL (*FnNativeExists)(uint64_t id);
typedef void (*FnKeyboardRegister)(KeyboardHandler handler);
typedef void (*FnKeyboardUnregister)(KeyboardHandler handler);
typedef void (*FnDrawRect)(float x, float y, float w, float h, uint32_t rgba);
typedef void (*FnDrawText)(const char* utf8, float x, float y, float size, uint32_t rgba, int align);
typedef int  (*FnCreateTexture)(const char* utf8Path);
typedef void (*FnDrawImage)(int texture, float x, float y, float w, float h, float opacity);
typedef void (*FnBlockGameInput)(uint32_t what);
typedef BOOL (*FnGameInView)();

#pragma pack(push, 1)
struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f, w = 0.f;
};
#pragma pack(pop)
static_assert(sizeof(Vec3) == 16, "Vec3 must be 16 bytes");

static constexpr uint64_t kNatPlayerPedId                = 0x6471F11FF69D8A77ull;
static constexpr uint64_t kNatViPlayerCharacterHash      = 0x6BB683FC651CCE47ull;
static constexpr uint64_t kNatGetEntityCoords            = 0x6C660BB25792A0F9ull;
static constexpr uint64_t kNatIsGameplayCamRendering     = 0xB7CB1BED799F158Eull;
static constexpr uint64_t kNatIsPedRunningMobilePhone    = 0x7D0DA88AD501AD08ull;
static constexpr uint64_t kNatIsScriptedConvPlaying      = 0xD099E30AE1338986ull;
static constexpr uint64_t kNatIsScriptedConvOngoing      = 0xF5F5E1980FE3A8F1ull;
static constexpr uint32_t kCharJason                     = 0x072B3FF4u;

static HMODULE g_thisMod = nullptr;
static FnScriptRegister g_scriptRegister = nullptr;
static FnScriptUnregister g_scriptUnregister = nullptr;
static FnScriptWait g_scriptWait = nullptr;
static FnNativeInit g_nativeInit = nullptr;
static FnNativePush64 g_nativePush64 = nullptr;
static FnNativeCall g_nativeCall = nullptr;
static FnNativeExists g_nativeExists = nullptr;
static FnKeyboardRegister g_kbRegister = nullptr;
static FnKeyboardUnregister g_kbUnregister = nullptr;
static FnDrawRect g_drawRect = nullptr;
static FnDrawText g_drawText = nullptr;
static FnCreateTexture g_createTexture = nullptr;
static FnDrawImage g_drawImage = nullptr;
static FnBlockGameInput g_blockGameInput = nullptr;
static FnGameInView g_gameInView = nullptr;

static std::atomic<bool> g_stopping{false};
static std::atomic<bool> g_cardOpen{false};
static std::atomic<bool> g_dismissed{false};
static std::atomic<ULONGLONG> g_cardOpenedAt{0};
static bool g_texTried = false;
static int g_bgTex = -1;
static bool g_inputBlockedByUs = false;

static std::string TrimStr(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

static std::string LowerStr(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c += ('a' - 'A');
    }
    return s;
}

static std::string IniGetVal(const std::wstring& path, const char* key) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "";
    DWORD sz = GetFileSize(h, nullptr);
    if (sz == INVALID_FILE_SIZE || sz == 0 || sz > (1u << 20)) { CloseHandle(h); return ""; }
    std::string txt(sz, '\0');
    DWORD rd = 0;
    ReadFile(h, &txt[0], sz, &rd, nullptr);
    CloseHandle(h);
    txt.resize(rd);
    std::string kTarget = LowerStr(key);
    size_t a = 0;
    while (a < txt.size()) {
        size_t b = txt.find('\n', a);
        if (b == std::string::npos) b = txt.size();
        std::string line = TrimStr(txt.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        if (LowerStr(TrimStr(line.substr(0, eq))) == kTarget) {
            return LowerStr(TrimStr(line.substr(eq + 1)));
        }
    }
    return "";
}

static std::wstring GetBaseDir() {
    wchar_t modPath[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_thisMod, modPath, MAX_PATH)) return L"";
    std::wstring base(modPath);
    for (int up = 0; up < 2; ++up) {
        size_t sl = base.find_last_of(L"\\/");
        if (sl == std::wstring::npos) return L"";
        base.resize(sl);
    }
    return base;
}

static bool FileExistsW(const std::wstring& path) {
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static bool IsDemoSessionEnabled(const std::wstring& base) {
    if (base.empty()) return false;
    if (FileExistsW(L"D:\\KozmosDublaj\\rpf\\pack\\story000\\story000.rpf")) {
        return false;
    }
    std::wstring cfg = base + L"\\kozmos\\kozmos.ini";
    std::string dil = IniGetVal(cfg, "dil");
    std::string dub = IniGetVal(cfg, "dublaj");
    std::string mod = IniGetVal(cfg, "dublaj_mod");
    if (mod != "demo") return false;
    return (dub == "tr") || ((dub.empty() || dub == "auto") && (dil.empty() || dil == "tr-tr"));
}

static void EnsureDirTree(const std::wstring& dir) {
    if (dir.empty()) return;
    DWORD attr = GetFileAttributesW(dir.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) return;
    size_t sl = dir.find_last_of(L"\\/");
    if (sl != std::wstring::npos && sl > 2) EnsureDirTree(dir.substr(0, sl));
    CreateDirectoryW(dir.c_str(), nullptr);
}

static void WriteMarkerFile(const std::wstring& path) {
    size_t sl = path.find_last_of(L"\\/");
    if (sl != std::wstring::npos) EnsureDirTree(path.substr(0, sl));
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        const char msg[] = "shown=v2\r\n";
        DWORD w = 0;
        WriteFile(h, msg, sizeof(msg) - 1, &w, nullptr);
        CloseHandle(h);
    }
}

static Entity GetPlayerPed() {
    if (!g_nativeInit || !g_nativeCall) return {};
    g_nativeInit(kNatPlayerPedId);
    uint64_t* r = g_nativeCall();
    if (!r) return {};
    Entity e{};
    std::memcpy(&e, r, sizeof(e));
    return e;
}

static uint32_t GetPlayerCharacterHash() {
    if (!g_nativeInit || !g_nativePush64 || !g_nativeCall) return 0;
    g_nativeInit(kNatViPlayerCharacterHash);
    g_nativePush64(0);
    uint64_t* r = g_nativeCall();
    return r ? static_cast<uint32_t>(r[0] & 0xFFFFFFFFull) : 0;
}

static Vec3 GetEntityCoords(const Entity& e) {
    Vec3 out{};
    if (!e.valid() || !g_nativeInit || !g_nativePush64 || !g_nativeCall) return out;
    g_nativeInit(kNatGetEntityCoords);
    g_nativePush64(e.a);
    g_nativePush64(e.b);
    g_nativePush64(0);
    uint64_t* r = g_nativeCall();
    if (r) std::memcpy(&out, r, sizeof(out));
    return out;
}

static bool IsGameplayCamRendering() {
    if (!g_nativeInit || !g_nativeCall) return false;
    g_nativeInit(kNatIsGameplayCamRendering);
    uint64_t* r = g_nativeCall();
    return r && ((r[0] & 0xFFull) != 0);
}

static bool IsPhoneTaskActive(const Entity& ped, bool hasPhoneNat) {
    if (!hasPhoneNat || !ped.valid() || !g_nativeInit || !g_nativePush64 || !g_nativeCall) return false;
    g_nativeInit(kNatIsPedRunningMobilePhone);
    g_nativePush64(ped.a);
    g_nativePush64(ped.b);
    g_nativePush64(0);
    uint64_t* r = g_nativeCall();
    return r && ((r[0] & 0xFFull) != 0);
}

static bool IsScriptedConvActive(bool hasPlayingNat, bool hasOngoingNat) {
    if (!g_nativeInit || !g_nativePush64 || !g_nativeCall) return false;
    if (hasPlayingNat) {
        g_nativeInit(kNatIsScriptedConvPlaying);
        g_nativePush64(0);
        uint64_t* r = g_nativeCall();
        if (r && ((r[0] & 0xFFull) != 0)) return true;
    }
    if (hasOngoingNat) {
        g_nativeInit(kNatIsScriptedConvOngoing);
        g_nativePush64(0);
        uint64_t* r = g_nativeCall();
        if (r && ((r[0] & 0xFFull) != 0)) return true;
    }
    return false;
}

static bool InJasonKeysHouse(float x, float y) {
    float dx = x - (-2300.0f);
    float dy = y - (-5520.0f);
    return (dx * dx + dy * dy) <= (320.0f * 320.0f);
}

static void EnsureBgTexture(const std::wstring& base) {
    if (g_texTried || !g_createTexture) return;
    g_texTried = true;
    std::wstring path = base + L"\\mods\\KozmosDubDemo\\ui\\dublaj_tamam.png";
    if (!FileExistsW(path)) {
        path = base + L"\\kozmos\\tools\\ui_dubdemo\\dublaj_tamam.png";
    }
    if (!FileExistsW(path)) return;
    char utf8[MAX_PATH * 3] = {};
    if (WideCharToMultiByte(CP_UTF8, 0, path.c_str(), -1, utf8, sizeof(utf8), nullptr, nullptr) > 0) {
        g_bgTex = g_createTexture(utf8);
    }
}

static void SetBlockedInput(bool want) {
    if (!g_blockGameInput) return;
    if (want) {
        g_blockGameInput(0xFFFFFFFFu);
        g_inputBlockedByUs = true;
    } else if (g_inputBlockedByUs) {
        g_blockGameInput(0u);
        g_inputBlockedByUs = false;
    }
}

static uint32_t WithAlpha(uint32_t rgba, float a) {
    uint32_t baseA = rgba & 0xFFu;
    uint32_t scaled = static_cast<uint32_t>(static_cast<float>(baseA) * a);
    if (scaled > 255u) scaled = 255u;
    return (rgba & 0xFFFFFF00u) | scaled;
}

static void DrawDemoFullScreen(const std::wstring& base, ULONGLONG now) {
    if (!g_drawText && !g_drawRect && !g_drawImage) return;
    EnsureBgTexture(base);

    ULONGLONG elapsed = now >= g_cardOpenedAt.load() ? (now - g_cardOpenedAt.load()) : 0ull;
    float alpha = elapsed < 350ull ? (static_cast<float>(elapsed) / 350.0f) : 1.0f;
    if (alpha < 0.05f) alpha = 0.05f;
    if (alpha > 1.0f) alpha = 1.0f;

    if (g_bgTex >= 0 && g_drawImage) {
        g_drawImage(g_bgTex, 0.0f, 0.0f, 1.0f, 1.0f, alpha);
    } else if (g_drawRect) {
        g_drawRect(0.0f, 0.0f, 1.0f, 1.0f, WithAlpha(0x0B081AE6u, alpha));
        g_drawRect(0.18f, 0.22f, 0.64f, 0.56f, WithAlpha(0x110D28EEu, alpha));
        g_drawRect(0.22f, 0.22f, 0.56f, 0.004f, WithAlpha(0xFF669CFFu, alpha));
    }

    if (!g_drawText) return;

    const float cx = 0.50f;
    g_drawText(
        reinterpret_cast<const char*>(u8"KOZMOS T\u00DC" "RK\u00C7" "E DUBLAJ"),
        cx, 0.340f, 0.020f, WithAlpha(0xFF7CA8FFu, alpha), 1);

    g_drawText(
        reinterpret_cast<const char*>(u8"T\u00FCrk\u00E7e Dublaj \u00D6nizlemesi Tamamland\u0131"),
        cx, 0.410f, 0.033f, WithAlpha(0xFFFFFFFEu, alpha), 1);

    g_drawText(
        reinterpret_cast<const char*>(u8"Oyun \u0130ngilizce seslendirme + T\u00FCrk\u00E7e altyaz\u0131 ile devam eder."),
        cx, 0.500f, 0.020f, WithAlpha(0xE4E2F6FFu, alpha), 1);

    g_drawText(
        reinterpret_cast<const char*>(u8"discord.gg/xC7tJPDtSa"),
        cx, 0.580f, 0.020f, WithAlpha(0x00F5D4FFu, alpha), 1);

    g_drawText(
        reinterpret_cast<const char*>(u8"[ENTER / SPACE / ESC] Devam Et"),
        cx, 0.660f, 0.018f, WithAlpha(0xC8C4E0FFu, alpha), 1);
}

static void CALLBACK OnKey(DWORD key, WORD, BYTE, BOOL, BOOL, BOOL, BOOL isUpNow) {
    if (isUpNow) return;
    if (g_cardOpen.load() && (key == VK_RETURN || key == VK_SPACE || key == VK_ESCAPE)) {
        ULONGLONG now = GetTickCount64();
        if (now >= g_cardOpenedAt.load() + 600ull) {
            g_dismissed.store(true);
            g_cardOpen.store(false);
        }
    }
}

static void ScriptMain() {
    std::wstring base = GetBaseDir();
    if (!IsDemoSessionEnabled(base)) return;

    std::wstring markerPath = base + L"\\kozmos\\state\\demo-notice-v2-shown.txt";
    if (FileExistsW(markerPath)) return;

    if (!g_nativeExists || !g_nativePush64 ||
        !g_nativeExists(kNatPlayerPedId) ||
        !g_nativeExists(kNatViPlayerCharacterHash) ||
        !g_nativeExists(kNatGetEntityCoords) ||
        !g_nativeExists(kNatIsGameplayCamRendering)) {
        return;
    }
    const bool hasPhoneNat = g_nativeExists(kNatIsPedRunningMobilePhone) != FALSE;
    const bool hasPlayingNat = g_nativeExists(kNatIsScriptedConvPlaying) != FALSE;
    const bool hasOngoingNat = g_nativeExists(kNatIsScriptedConvOngoing) != FALSE;

    bool warmedUp = false;
    bool seenHouseCutscene = false;
    bool seenPhoneCall = false;
    bool shownOnce = false;
    ULONGLONG gameplayWarmStart = 0;
    ULONGLONG cutsceneStart = 0;
    ULONGLONG callActiveStart = 0;
    ULONGLONG callEndedStart = 0;

    while (!g_stopping.load() && !g_dismissed.load()) {
        bool inView = g_gameInView ? (g_gameInView() != FALSE) : true;
        ULONGLONG now = GetTickCount64();

        if (!shownOnce && inView) {
            Entity ped = GetPlayerPed();
            if (ped.valid()) {
                bool gameplayCam = IsGameplayCamRendering();
                if (!warmedUp) {
                    // Require 15s of continuous gameplay after boot/load so startup never triggers the card.
                    if (gameplayCam) {
                        if (gameplayWarmStart == 0) gameplayWarmStart = now;
                        if ((now - gameplayWarmStart) >= 15000ull) {
                            warmedUp = true;
                        }
                    } else {
                        gameplayWarmStart = 0;
                    }
                } else {
                    uint32_t ch = GetPlayerCharacterHash();
                    Vec3 pos = GetEntityCoords(ped);
                    bool atHouse = (ch == kCharJason && InJasonKeysHouse(pos.x, pos.y));
                    if (!gameplayCam) {
                        callActiveStart = 0;
                        callEndedStart = 0;
                        if (atHouse) {
                            if (cutsceneStart == 0) cutsceneStart = now;
                            if ((now - cutsceneStart) >= 8000ull) {
                                seenHouseCutscene = true;
                            }
                        } else {
                            cutsceneStart = 0;
                        }
                    } else {
                        cutsceneStart = 0;
                        if (atHouse) {
                            bool phoneUp = IsPhoneTaskActive(ped, hasPhoneNat);
                            bool convUp = IsScriptedConvActive(hasPlayingNat, hasOngoingNat);
                            bool qualify = seenHouseCutscene ? (phoneUp || convUp) : (phoneUp && convUp);
                            ULONGLONG needMs = seenHouseCutscene ? 3000ull : 5000ull;

                            if (!seenPhoneCall) {
                                if (qualify) {
                                    if (callActiveStart == 0) callActiveStart = now;
                                    if ((now - callActiveStart) >= needMs) {
                                        seenPhoneCall = true;
                                    }
                                } else {
                                    callActiveStart = 0;
                                }
                            } else {
                                if (!phoneUp && !convUp) {
                                    if (callEndedStart == 0) callEndedStart = now;
                                    if ((now - callEndedStart) >= 2000ull) {
                                        shownOnce = true;
                                        WriteMarkerFile(markerPath);
                                        g_cardOpenedAt.store(now);
                                        g_cardOpen.store(true);
                                    }
                                } else {
                                    callEndedStart = 0;
                                }
                            }
                        } else {
                            callActiveStart = 0;
                            callEndedStart = 0;
                        }
                    }
                }
            }
        }

        if (g_cardOpen.load() && inView) {
            SetBlockedInput(true);
            DrawDemoFullScreen(base, now);
        } else {
            SetBlockedInput(false);
        }

        if (g_scriptWait) g_scriptWait(0);
        else Sleep(16);
    }
    SetBlockedInput(false);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_thisMod = hModule;
        DisableThreadLibraryCalls(hModule);
        HMODULE vh = GetModuleHandleW(L"ViceHook.dll");
        if (!vh) vh = LoadLibraryW(L"ViceHook.dll");
        if (!vh) return TRUE;

        g_scriptRegister = reinterpret_cast<FnScriptRegister>(GetProcAddress(vh, "scriptRegister"));
        g_scriptUnregister = reinterpret_cast<FnScriptUnregister>(GetProcAddress(vh, "scriptUnregister"));
        g_scriptWait = reinterpret_cast<FnScriptWait>(GetProcAddress(vh, "scriptWait"));
        g_nativeInit = reinterpret_cast<FnNativeInit>(GetProcAddress(vh, "nativeInit"));
        g_nativePush64 = reinterpret_cast<FnNativePush64>(GetProcAddress(vh, "nativePush64"));
        g_nativeCall = reinterpret_cast<FnNativeCall>(GetProcAddress(vh, "nativeCall"));
        g_nativeExists = reinterpret_cast<FnNativeExists>(GetProcAddress(vh, "nativeExists"));
        g_kbRegister = reinterpret_cast<FnKeyboardRegister>(GetProcAddress(vh, "keyboardHandlerRegister"));
        g_kbUnregister = reinterpret_cast<FnKeyboardUnregister>(GetProcAddress(vh, "keyboardHandlerUnregister"));
        g_drawRect = reinterpret_cast<FnDrawRect>(GetProcAddress(vh, "drawRect"));
        g_drawText = reinterpret_cast<FnDrawText>(GetProcAddress(vh, "drawText"));
        g_createTexture = reinterpret_cast<FnCreateTexture>(GetProcAddress(vh, "createTexture"));
        g_drawImage = reinterpret_cast<FnDrawImage>(GetProcAddress(vh, "drawImage"));
        g_blockGameInput = reinterpret_cast<FnBlockGameInput>(GetProcAddress(vh, "blockGameInput"));
        g_gameInView = reinterpret_cast<FnGameInView>(GetProcAddress(vh, "gameInView"));

        if (g_kbRegister) g_kbRegister(OnKey);
        if (g_scriptRegister) g_scriptRegister(hModule, ScriptMain);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true);
        SetBlockedInput(false);
        if (g_kbUnregister) g_kbUnregister(OnKey);
        if (g_scriptUnregister) g_scriptUnregister(hModule);
    }
    return TRUE;
}
