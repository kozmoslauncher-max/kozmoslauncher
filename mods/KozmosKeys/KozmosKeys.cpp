#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include "KozmosModBus.h"

#pragma pack(push, 1)
struct Entity {
    uint64_t a = 0;
    uint64_t b = 0;
    bool valid() const { return a != 0 || b != 0; }
    bool operator==(const Entity& o) const { return a == o.a && b == o.b; }
    bool operator!=(const Entity& o) const { return !(*this == o); }
};
#pragma pack(pop)
static_assert(sizeof(Entity) == 16, "Entity must be 16 bytes");

typedef void (*KeyboardHandler)(DWORD key, WORD repeats, BYTE scanCode, BOOL isExtended,
                                BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow);
typedef void (*FnScriptRegister)(HMODULE module, void (*main)());
typedef void (*FnScriptUnregister)(HMODULE module);
typedef void (*FnScriptWait)(DWORD ms);
typedef void (*FnNativeInit)(uint64_t id);
typedef void (*FnNativePush64)(uint64_t cell);
typedef uint64_t* (*FnNativeCall)();
typedef BOOL (*FnNativeExists)(uint64_t id);
typedef void (*FnKeyboardRegister)(KeyboardHandler handler);
typedef void (*FnKeyboardUnregister)(KeyboardHandler handler);
typedef void (*FnLogLine)(const char* utf8);
typedef void (*FnShowNotification)(const char* utf8);
typedef void (*FnBlockGameInput)(uint32_t what);
typedef void (*FnDrawRect)(float x, float y, float w, float h, uint32_t rgba);
typedef void (*FnDrawText)(const char* utf8, float x, float y, float size, uint32_t rgba, int align);
typedef int (*FnCreateTexture)(const char* utf8Path);
typedef void (*FnDrawImage)(int texture, float x, float y, float w, float h, float opacity);
typedef SHORT (WINAPI* FnGetAsyncKeyState)(int vKey);
typedef BOOL (WINAPI* FnSetWindowTextW)(HWND hWnd, LPCWSTR lpString);

// Verified GTA VI (1.0.2.1) native hashes from ViceHook sdk/inc/natives.h
static constexpr uint64_t kNatPlayerPedId            = 0x6471F11FF69D8A77ull;
static constexpr uint64_t kNatIsPedInAnyVehicle      = 0xE2DA35F466854298ull;
static constexpr uint64_t kNatGetVehiclePedIsUsing   = 0xE5D157829F6B52FEull;
static constexpr uint64_t kNatSetVehicleIndicator    = 0x1561A233A564614Aull;

static HMODULE g_thisModule = nullptr;
static FnScriptRegister g_scriptRegister = nullptr;
static FnScriptUnregister g_scriptUnregister = nullptr;
static FnScriptWait g_scriptWait = nullptr;
static FnNativeInit g_nativeInit = nullptr;
static FnNativePush64 g_nativePush64 = nullptr;
static FnNativeCall g_nativeCall = nullptr;
static FnNativeExists g_nativeExists = nullptr;
static FnKeyboardUnregister g_unregister = nullptr;
static FnLogLine g_logLine = nullptr;
static FnBlockGameInput g_blockGameInput = nullptr;
static FnDrawRect g_drawRect = nullptr;
static FnDrawText g_drawText = nullptr;
static FnCreateTexture g_createTexture = nullptr;
static FnDrawImage g_drawImage = nullptr;

struct KeysUiTex {
    bool tried = false;
    int panel = -1, banner = -1, rowSel = -1, rowIdle = -1, toast = -1;
    int swOn = -1, swOff = -1, swGold = -1, keycap = -1;
};
static KeysUiTex g_uiTex;

static int LoadModUiPng(const wchar_t* fileName) {
    if (!g_createTexture || !g_thisModule) return -1;
    wchar_t modPath[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_thisModule, modPath, MAX_PATH)) return -1;
    wchar_t* slash = wcsrchr(modPath, L'\\');
    if (!slash) return -1;
    *(slash + 1) = L'\0';
    wchar_t full[MAX_PATH] = {};
    swprintf_s(full, L"%sKozmosKeys\\ui\\%s", modPath, fileName);
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) return -1;
    char utf8[MAX_PATH * 3] = {};
    if (!WideCharToMultiByte(CP_UTF8, 0, full, -1, utf8, sizeof(utf8), nullptr, nullptr)) return -1;
    return g_createTexture(utf8);
}

static void EnsureUiTextures() {
    if (g_uiTex.tried || !g_createTexture) return;
    g_uiTex.tried = true;
    g_uiTex.panel   = LoadModUiPng(L"kz_panel.png");
    g_uiTex.banner  = LoadModUiPng(L"kz_banner.png");
    g_uiTex.rowSel  = LoadModUiPng(L"kz_row_sel.png");
    g_uiTex.rowIdle = LoadModUiPng(L"kz_row_idle.png");
    g_uiTex.toast   = LoadModUiPng(L"kz_toast.png");
    g_uiTex.swOn    = LoadModUiPng(L"kz_switch_on.png");
    g_uiTex.swOff   = LoadModUiPng(L"kz_switch_off.png");
    g_uiTex.swGold  = LoadModUiPng(L"kz_switch_gold.png");
    g_uiTex.keycap  = LoadModUiPng(L"kz_keycap.png");
}

static std::atomic<bool> g_modPanelOpen{false};
static std::atomic<int> g_modPanelSel{0};
static std::atomic<ULONGLONG> g_modToastUntil{0};
static char g_modToastText[128] = {};

static std::atomic<bool> g_stopping{false};
static std::atomic<int> g_pendingAction{0}; // 1=Left, 2=Right, 3=Hazards
static std::atomic<ULONGLONG> g_spoofKey2UntilMs{0};
static std::atomic<ULONGLONG> g_allowF7UntilMs{0};

static ULONGLONG g_lastF7Ms = 0;
static ULONGLONG g_lastKey1234Ms = 0;

static Entity g_lastVeh{};
static bool g_leftOn = false;
static bool g_rightOn = false;
static bool g_hazardsOn = false;

static HICON g_iconBig = nullptr;
static HICON g_iconSmall = nullptr;

static FnGetAsyncKeyState g_origGetAsyncKeyState = nullptr;
static void** g_iatAsyncKeySlot = nullptr;

static FnSetWindowTextW g_origSetWindowTextW = nullptr;
static void** g_iatSetWinTextSlot = nullptr;

static HWND g_subclassedHwnd = nullptr;
static WNDPROC g_origWndProc = nullptr;

// Cekirdegin F5 (yaya), F6 (fare imleci) ve F8 (kamera) kisayollari kapali. F7 yalniz V tusu istediginde gecer.
static bool IsBlockedCoreKey(UINT msg, WPARAM vk) {
    if (msg != WM_KEYDOWN && msg != WM_KEYUP && msg != WM_SYSKEYDOWN && msg != WM_SYSKEYUP) return false;
    return vk == VK_F5 || vk == VK_F6 || vk == VK_F8 ||
           (vk == VK_F7 && GetTickCount64() >= g_allowF7UntilMs.load(std::memory_order_relaxed));
}

// Cekirdek kendi pencere islemini bizimkinin ustune koydugu icin tus ona once ulasiyordu.
// Bu kanca iletiyi kuyruktan alinirken, yani butun pencere islemlerinden once bosa cevirir.
static LRESULT CALLBACK CoreKeyMsgHook(int code, WPARAM removed, LPARAM lParam) {
    if (code == HC_ACTION && lParam) {
        MSG* m = reinterpret_cast<MSG*>(lParam);
        if (IsBlockedCoreKey(m->message, m->wParam)) m->message = WM_NULL;
    }
    return CallNextHookEx(nullptr, code, removed, lParam);
}

struct HookedThread { DWORD tid; HHOOK hook; };
static HookedThread g_msgHooks[16] = {};

static void HookThreadMessages(DWORD tid) {
    if (!tid) return;
    HookedThread* bos = nullptr;
    for (auto& h : g_msgHooks) {
        if (h.hook && h.tid == tid) return;
        if (!h.hook && !bos) bos = &h;
    }
    if (!bos) return;
    if (HHOOK k = SetWindowsHookExW(WH_GETMESSAGE, CoreKeyMsgHook, nullptr, tid)) { bos->tid = tid; bos->hook = k; }
}

static BOOL CALLBACK HookChildWindow(HWND h, LPARAM) { HookThreadMessages(GetWindowThreadProcessId(h, nullptr)); return TRUE; }
static BOOL CALLBACK HookTopWindow(HWND h, LPARAM) {
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId()) { HookThreadMessages(tid); EnumChildWindows(h, HookChildWindow, 0); }
    return TRUE;
}

// Oyun penceresi acilistan sonra yeniden kurulabilir: ilk dakika sik, sonra seyrek bakilir.
static DWORD WINAPI CoreKeyWatchThread(LPVOID) {
    for (int i = 0; !g_stopping.load(std::memory_order_relaxed); ++i) {
        for (auto& h : g_msgHooks) {   // biten is parcaciginin yeri bosalir
            if (!h.hook) continue;
            HANDLE t = OpenThread(SYNCHRONIZE, FALSE, h.tid);
            const bool bitti = !t || WaitForSingleObject(t, 0) == WAIT_OBJECT_0;
            if (t) CloseHandle(t);
            if (bitti) { UnhookWindowsHookEx(h.hook); h.hook = nullptr; h.tid = 0; }
        }
        EnumWindows(HookTopWindow, 0);
        Sleep(i < 60 ? 1000 : 5000);
    }
    for (auto& h : g_msgHooks) if (h.hook) { UnhookWindowsHookEx(h.hook); h.hook = nullptr; }
    return 0;
}

static LRESULT CALLBACK HookedGameWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (IsBlockedCoreKey(msg, wParam)) return 0;
    if (g_origWndProc) {
        return CallWindowProcW(g_origWndProc, hwnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void InstallF5WndProcBlock(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd) || g_subclassedHwnd == hwnd) return;
    WNDPROC prev = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(HookedGameWndProc))
    );
    if (prev && prev != HookedGameWndProc) {
        g_origWndProc = prev;
        g_subclassedHwnd = hwnd;
    }
}

static bool StartsWithInsensitive(const char* str, const char* prefix) {
    while (*prefix) {
        char a = *str++;
        char b = *prefix++;
        if (a >= 'A' && a <= 'Z') a += ('a' - 'A');
        if (b >= 'A' && b <= 'Z') b += ('a' - 'A');
        if (a != b) return false;
    }
    return true;
}

static bool RewriteTitleIfNeeded(LPCWSTR src, wchar_t* dst, size_t dstCap) {
    if (!src || !dst || dstCap < 16) return false;
    const wchar_t* p = src;
    bool changed = false;
    size_t out = 0;
    while (*p && out + 1 < dstCap) {
        if (_wcsnicmp(p, L"Americas", 8) == 0) {
            const wchar_t* rep = L"Kozmos";
            for (size_t i = 0; rep[i] && out + 1 < dstCap; ++i) {
                dst[out++] = rep[i];
            }
            p += 8;
            changed = true;
        } else {
            dst[out++] = *p++;
        }
    }
    dst[out] = L'\0';
    return changed;
}

static SHORT WINAPI HookedGetAsyncKeyState(int vKey) {
    if (!g_origGetAsyncKeyState) {
        return 0;
    }
    if ((g_origGetAsyncKeyState(VK_CONTROL) & 0x8000) || (g_origGetAsyncKeyState(VK_MENU) & 0x8000)) {
        return g_origGetAsyncKeyState(vKey);
    }
    if (vKey == VK_F5 || vKey == VK_F6 || vKey == VK_F8 ||
        (vKey == VK_F7 && GetTickCount64() >= g_allowF7UntilMs.load(std::memory_order_relaxed))) {
        return 0;
    }
    if (vKey == 0x31 || vKey == 0x33 || vKey == 0x34) {
        return 0;
    }
    if (vKey == 0x32) {
        if (GetTickCount64() < g_spoofKey2UntilMs.load(std::memory_order_relaxed)) {
            return static_cast<SHORT>(0x8001);
        }
        return 0;
    }
    return g_origGetAsyncKeyState(vKey);
}

static BOOL WINAPI HookedSetWindowTextW(HWND hwnd, LPCWSTR lpString) {
    if (!g_origSetWindowTextW) return FALSE;
    wchar_t buf[512] = {};
    if (RewriteTitleIfNeeded(lpString, buf, 512)) {
        return g_origSetWindowTextW(hwnd, buf);
    }
    return g_origSetWindowTextW(hwnd, lpString);
}

static bool PatchModuleIat(HMODULE targetMod, const char* targetDll, const char* fnName,
                           void* hookFn, void** outOrig, void*** outSlot) {
    if (!targetMod || !targetDll || !fnName || !hookFn || !outOrig || !outSlot) return false;

    auto base = reinterpret_cast<const uint8_t*>(targetMod);
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || !dir.Size) return false;

    bool isUser32 = (_stricmp(targetDll, "USER32.dll") == 0);
    auto imp = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
    for (; imp->Name; ++imp) {
        const char* dllName = reinterpret_cast<const char*>(base + imp->Name);
        bool dllMatch = (_stricmp(dllName, targetDll) == 0) ||
                        (isUser32 && StartsWithInsensitive(dllName, "api-ms-win-"));
        if (!dllMatch) continue;
        if (!imp->OriginalFirstThunk || !imp->FirstThunk) continue;

        auto origThunk = reinterpret_cast<const IMAGE_THUNK_DATA64*>(base + imp->OriginalFirstThunk);
        auto iatThunk = reinterpret_cast<IMAGE_THUNK_DATA64*>(const_cast<uint8_t*>(base) + imp->FirstThunk);

        for (; origThunk->u1.AddressOfData; ++origThunk, ++iatThunk) {
            if (IMAGE_SNAP_BY_ORDINAL64(origThunk->u1.Ordinal)) continue;
            auto byName = reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(base + origThunk->u1.AddressOfData);
            if (std::strcmp(byName->Name, fnName) == 0) {
                DWORD oldProt = 0;
                void** slot = reinterpret_cast<void**>(&iatThunk->u1.Function);
                if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProt)) {
                    *outOrig = *slot;
                    *slot = hookFn;
                    *outSlot = slot;
                    VirtualProtect(slot, sizeof(void*), oldProt, &oldProt);
                    return true;
                }
            }
        }
    }
    return false;
}

static void RestoreIatSlot(void**& slot, void* orig) {
    if (slot && orig) {
        DWORD oldProt = 0;
        if (VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &oldProt)) {
            *slot = orig;
            VirtualProtect(slot, sizeof(void*), oldProt, &oldProt);
        }
        slot = nullptr;
    }
}

static DWORD WINAPI SendF7Thread(LPVOID) {
    UINT scan = MapVirtualKeyW(VK_F7, MAPVK_VK_TO_VSC);
    INPUT downInp = {};
    downInp.type = INPUT_KEYBOARD;
    downInp.ki.wVk = VK_F7;
    downInp.ki.wScan = static_cast<WORD>(scan);

    INPUT upInp = {};
    upInp.type = INPUT_KEYBOARD;
    upInp.ki.wVk = VK_F7;
    upInp.ki.wScan = static_cast<WORD>(scan);
    upInp.ki.dwFlags = KEYEVENTF_KEYUP;

    SendInput(1, &downInp, sizeof(INPUT));
    Sleep(35);
    SendInput(1, &upInp, sizeof(INPUT));
    return 0;
}

struct PanelRow {
    const char* name;
    const char* keys;
    int busSlot; // 0..3 for ModSlot, -1 for Vehicles
};
static constexpr int kPanelRowCount = 5;
static const PanelRow kPanelRows[kPanelRowCount] = {
    {"Kozmos Polis Modu",         "[T] Telsiz  |  [Y] Tablet (MDT) & Garaj  |  [9] Radar",     kozmos_bus::MOD_POLICE},
    {"Kozmos Men\xC3\xBC",        "[F4] Mod Men\xC3\xBCs\xC3\xBC",                             kozmos_bus::MOD_MENU},
    {"Kozmos M\xC3\xBCzik (Spotify)", "[Home] M\xC3\xBCzik & Telefon \xC4\xB0konu",            kozmos_bus::MOD_SPOTIFY},
    {"Kozmos Co-op (Beta)",       "[F2] \xC3\x87ok Oyunculu Panel",                            kozmos_bus::MOD_COOP},
    {"Ara\xC3\xA7 Modu (Sivil Ara\xC3\xA7lar)", "Passat, Megane, BMW, Leon, Golf, Civic (Yeniden ba\xC5\x9Flat\xC4\xB1nca)", -1}
};

static void ToggleSelectedMod() {
    int idx = g_modPanelSel.load(std::memory_order_relaxed);
    if (idx < 0 || idx >= kPanelRowCount) return;
    const PanelRow& row = kPanelRows[idx];
    if (row.busSlot < 0) {
        bool next = !kozmos_bus::isVehiclesEnabled();
        kozmos_bus::setVehiclesEnabled(next);
        snprintf(g_modToastText, sizeof(g_modToastText), "%s: %s — Kaydedildi (Oyunu yeniden başlatınca geçerli olur)",
                 row.name, next ? "AÇIK" : "KAPALI");
        g_modToastUntil.store(GetTickCount64() + 3400, std::memory_order_relaxed);
        return;
    }
    auto slot = static_cast<kozmos_bus::ModSlot>(row.busSlot);
    bool next = !kozmos_bus::isEnabled(slot);
    kozmos_bus::setEnabled(slot, next);
    if (slot == kozmos_bus::MOD_POLICE) {
        if (next) {
            snprintf(g_modToastText, sizeof(g_modToastText), "Kozmos Polis Modu: A\xC3\x87IK  \xE2\x80\xA2  [T] Telsiz ve [Y] MDT aktif");
            g_modToastUntil.store(GetTickCount64() + 2800, std::memory_order_relaxed);
        } else {
            snprintf(g_modToastText, sizeof(g_modToastText), "Kozmos Polis Modu: KAPALI  \xE2\x80\xA2  Taksi & Polis arac\xC4\xB1 da kapat\xC4\xB1ld\xC4\xB1");
            g_modToastUntil.store(GetTickCount64() + 3000, std::memory_order_relaxed);
        }
    } else {
        snprintf(g_modToastText, sizeof(g_modToastText), "%s: %s",
                 row.name, next ? "A\xC3\x87IK" : "KAPALI");
        g_modToastUntil.store(GetTickCount64() + 2400, std::memory_order_relaxed);
    }
}

static void DrawModPanel() {
    if (!g_drawRect || !g_drawText) return;
    EnsureUiTextures();
    const bool hasImg = (g_drawImage != nullptr);
    ULONGLONG now = GetTickCount64();
    if (!g_modPanelOpen.load(std::memory_order_relaxed)) {
        if (now < g_modToastUntil.load(std::memory_order_relaxed) && g_modToastText[0]) {
            const float tx = 0.285f, ty = 0.025f, tw = 0.430f, th = 0.038f;
            if (hasImg && g_uiTex.toast >= 0) {
                g_drawImage(g_uiTex.toast, tx, ty, tw, th, 0.98f);
            } else {
                g_drawRect(tx, ty, tw, th, 0x12141AF0u);
                g_drawRect(tx, ty, tw, 0.0012f, 0x232731FFu);
                g_drawRect(tx, ty + th - 0.0012f, tw, 0.0012f, 0x232731FFu);
                g_drawRect(tx, ty, 0.0028f, th, 0xDFAA62FFu);
            }
            g_drawText(g_modToastText, 0.500f, ty + 0.0095f, 0.0150f, 0xF2F4F8FFu, 1);
        }
        return;
    }

    const float pw = 0.402f;
    const float px = 0.5f - pw * 0.5f;
    const float py = 0.190f;
    const float hdrH = 0.068f;
    const float rowH = 0.060f;
    const float ftrH = 0.040f;
    const float totalH = hdrH + kPanelRowCount * rowH + ftrH + 0.016f;
    const float bwX = 0.0009f;
    const float bwY = 0.0014f;

    // Smoked obsidian glass body
    if (hasImg && g_uiTex.panel >= 0) {
        g_drawImage(g_uiTex.panel, px, py, pw, totalH, 0.97f);
    } else {
        g_drawRect(px - 0.004f, py - 0.005f, pw + 0.008f, totalH + 0.011f, 0x050608B8u);
        g_drawRect(px, py, pw, totalH, 0x0C0E13F5u);
    }

    // Header brushed gunmetal strip
    if (hasImg && g_uiTex.banner >= 0) {
        g_drawImage(g_uiTex.banner, px + 0.003f, py + 0.003f, pw - 0.006f, hdrH - 0.003f, 0.96f);
    } else {
        g_drawRect(px, py, pw, hdrH, 0x111319F8u);
    }
    g_drawRect(px + 0.004f, py + hdrH, pw - 0.008f, bwY, 0xFFFFFF16u);
    g_drawText("KOZMOS MODLAR", px + 0.019f, py + 0.015f, 0.0205f, 0xF2F4F8FFu, 0);
    g_drawText("Canlı aç/kapat  •  Anında kaydedilir", px + 0.019f, py + 0.043f, 0.0130f, 0x9BA3B2FFu, 0);

    // Tactile anodized aluminum F3 keycap button
    const float kw = 0.026f, kh = 0.044f;
    const float kx = px + pw - 0.018f - kw, ky = py + (hdrH - kh) * 0.5f + 0.001f;
    if (hasImg && g_uiTex.keycap >= 0) {
        g_drawImage(g_uiTex.keycap, kx, ky, kw, kh, 0.98f);
    } else {
        g_drawRect(kx, ky, kw, kh, 0x1B1F28FFu);
        g_drawRect(kx, ky, kw, bwY, 0x2E3442FFu);
        g_drawRect(kx, ky + kh - bwY, kw, bwY, 0x2E3442FFu);
        g_drawRect(kx, ky, bwX, kh, 0x2E3442FFu);
        g_drawRect(kx + kw - bwX, ky, bwX, kh, 0x2E3442FFu);
    }
    g_drawText("F3", kx + kw * 0.5f, ky + kh * 0.5f - 0.0095f, 0.0145f, 0xDFAA62FFu, 1);

    int sel = g_modPanelSel.load(std::memory_order_relaxed);
    float ry = py + hdrH + 0.009f;
    for (int i = 0; i < kPanelRowCount; ++i) {
        const PanelRow& row = kPanelRows[i];
        bool active = (i == sel);
        bool isVehRow = (row.busSlot < 0);
        bool on = isVehRow ? kozmos_bus::isVehiclesEnabled()
                           : kozmos_bus::isEnabled(static_cast<kozmos_bus::ModSlot>(row.busSlot));
        bool polKeep = isVehRow && !on && kozmos_bus::isEffectivePoliceActive();
        const float rx = px + 0.012f;
        const float rw = pw - 0.024f;
        const float rh = rowH - 0.005f;
        if (active && hasImg && g_uiTex.rowSel >= 0) {
            g_drawImage(g_uiTex.rowSel, rx, ry, rw, rh, 0.98f);
        } else if (!active && hasImg && g_uiTex.rowIdle >= 0) {
            g_drawImage(g_uiTex.rowIdle, rx, ry, rw, rh, 0.90f);
        } else {
            g_drawRect(rx, ry, rw, rh, active ? 0x181C24F2u : 0x101218D8u);
            if (active) g_drawRect(rx, ry, 0.0028f, rh, 0xDFAA62FFu);
        }
        g_drawText(row.name, rx + 0.015f, ry + 0.0095f, 0.0170f,
                   active ? 0xF2F4F8FFu : 0xD2D7E2FFu, 0);
        g_drawText(row.keys, rx + 0.015f, ry + 0.0325f, 0.0118f,
                   active ? 0xC5CEDDFFu : 0x7E8696FFu, 0);

        // Sculpted sliding toggle switch (2:1 capsule ratio in 16:9 normalized coords)
        const float swH = 0.028f;
        const float swW = swH * 2.0f * (9.0f / 16.0f);
        const float swX = rx + rw - 0.012f - swW;
        const float swY = ry + (rh - swH) * 0.5f;
        const int swTex = on ? g_uiTex.swOn : (polKeep ? g_uiTex.swGold : g_uiTex.swOff);
        if (hasImg && swTex >= 0) {
            g_drawImage(swTex, swX, swY, swW, swH, 0.98f);
        } else {
            g_drawRect(swX, swY, swW, swH, on ? 0x162E23EEu : (polKeep ? 0x282115EEu : 0x191C24EEu));
        }
        const char* stLbl = on ? "AÇIK" : (polKeep ? "POLİS/TAKSİ" : "KAPALI");
        const uint32_t stCol = on ? 0x6BE0A0FFu : (polKeep ? 0xE8C58EFFu : 0x8E96A6FFu);
        g_drawText(stLbl, swX - 0.008f, ry + rh * 0.5f - 0.0082f, polKeep ? 0.0116f : 0.0126f, stCol, 2);

        ry += rowH;
    }

    // Footer bar
    float fy = py + totalH - ftrH;
    g_drawRect(px + 0.004f, fy, pw - 0.008f, bwY, 0xFFFFFF12u);
    g_drawText("↑↓ Gezin   •   Enter / Boşluk Değiştir   •   F3 / Esc Kapat",
               px + pw * 0.5f, fy + 0.0115f, 0.0128f, 0x9BA3B2FFu, 1);

    if (!hasImg || g_uiTex.panel < 0) {
        g_drawRect(px, py, pw, bwY, 0x252934FFu);
        g_drawRect(px, py + totalH - bwY, pw, bwY, 0x252934FFu);
        g_drawRect(px, py, bwX, totalH, 0x252934FFu);
        g_drawRect(px + pw - bwX, py, bwX, totalH, 0x252934FFu);
    }
}

static bool IsGameWindowFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg || IsIconic(fg)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

static SHORT RawAsyncKeyState(int vk) {
    using FnNtAsync = SHORT (WINAPI*)(int);
    static FnNtAsync fn = []() -> FnNtAsync {
        if (HMODULE w = GetModuleHandleW(L"win32u.dll")) {
            if (auto f = reinterpret_cast<FnNtAsync>(GetProcAddress(w, "NtUserGetAsyncKeyState"))) {
                return f;
            }
        }
        return &GetAsyncKeyState;
    }();
    return fn(vk);
}

static void PollModPanelInput() {
    static bool prevF3 = false, prevUp = false, prevDown = false, prevAct = false, prevEsc = false;
    if (!IsGameWindowFocused()) {
        prevF3 = prevUp = prevDown = prevAct = prevEsc = false;
        return;
    }
    auto down = [](int vk) { return (RawAsyncKeyState(vk) & 0x8000) != 0; };
    bool ctrlOrShiftOrAlt = down(VK_CONTROL) || down(VK_SHIFT) || down(VK_MENU);

    // KOZMOS ONLINE: mod paneli sunucuda acilmaz
    bool curF3 = !ctrlOrShiftOrAlt && down(VK_F3) && !kozmos_bus::isOnline();
    if (curF3 && !prevF3) {
        bool next = !g_modPanelOpen.load(std::memory_order_relaxed);
        g_modPanelOpen.store(next, std::memory_order_relaxed);
        kozmos_bus::setPanelOpen(next);
    }
    prevF3 = curF3;

    if (!g_modPanelOpen.load(std::memory_order_relaxed)) {
        prevUp = prevDown = prevAct = prevEsc = false;
        return;
    }

    bool curUp = down(VK_UP) || down('W');
    bool curDown = down(VK_DOWN) || down('S');
    bool curAct = down(VK_RETURN) || down(VK_SPACE) || down(VK_LEFT) || down(VK_RIGHT);
    bool curEsc = down(VK_ESCAPE) || down(VK_BACK);

    if (curEsc && !prevEsc) {
        g_modPanelOpen.store(false, std::memory_order_relaxed);
        kozmos_bus::setPanelOpen(false);
    } else if (curUp && !prevUp) {
        int s = g_modPanelSel.load(std::memory_order_relaxed);
        g_modPanelSel.store((s + kPanelRowCount - 1) % kPanelRowCount, std::memory_order_relaxed);
    } else if (curDown && !prevDown) {
        int s = g_modPanelSel.load(std::memory_order_relaxed);
        g_modPanelSel.store((s + 1) % kPanelRowCount, std::memory_order_relaxed);
    } else if (curAct && !prevAct) {
        ToggleSelectedMod();
    }

    prevUp = curUp;
    prevDown = curDown;
    prevAct = curAct;
    prevEsc = curEsc;
}

static void OnKeyEvent(DWORD key, WORD /*repeats*/, BYTE /*scanCode*/, BOOL /*isExtended*/,
                       BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow || wasDownBefore || isWithAlt) {
        return;
    }
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        return;
    }
    if (key == VK_F3 || g_modPanelOpen.load(std::memory_order_relaxed)) {
        return;
    }

    ULONGLONG now = GetTickCount64();
    // V is bridged exclusively to VODKA native F7 first-person camera (works seamlessly on foot AND in vehicles).
    // Physical F7 is blocked so only V toggles first-person.
    if (key == 0x56) {
        if (now - g_lastF7Ms < 260) return;
        g_lastF7Ms = now;
        g_allowF7UntilMs.store(now + 140, std::memory_order_relaxed);
        HANDLE h = CreateThread(nullptr, 0, SendF7Thread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
        return;
    }
    if (key == 0x31 || key == 0x32 || key == 0x33 || key == 0x34) {
        if (now - g_lastKey1234Ms < 180) return;
        g_lastKey1234Ms = now;

        if (key == 0x31) {
            g_pendingAction.store(1, std::memory_order_release);
        } else if (key == 0x32) {
            g_pendingAction.store(2, std::memory_order_release);
        } else if (key == 0x33) {
            g_pendingAction.store(3, std::memory_order_release);
        } else if (key == 0x34) {
            g_spoofKey2UntilMs.store(now + 100, std::memory_order_relaxed);
        }
    }
}

static Entity CallPlayerPedId() {
    g_nativeInit(kNatPlayerPedId);
    uint64_t* r = g_nativeCall();
    return r ? Entity{r[0], r[1]} : Entity{};
}

static bool CallIsPedInAnyVehicle(const Entity& ped) {
    g_nativeInit(kNatIsPedInAnyVehicle);
    g_nativePush64(ped.a);
    g_nativePush64(ped.b);
    g_nativePush64(0);
    g_nativePush64(0);
    g_nativePush64(0);
    uint64_t* r = g_nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static Entity CallGetVehiclePedIsUsing(const Entity& ped) {
    g_nativeInit(kNatGetVehiclePedIsUsing);
    g_nativePush64(ped.a);
    g_nativePush64(ped.b);
    g_nativePush64(0);
    uint64_t* r = g_nativeCall();
    return r ? Entity{r[0], r[1]} : Entity{};
}

static void CallSetVehicleIndicatorLights(const Entity& veh, uint32_t side, bool toggle) {
    g_nativeInit(kNatSetVehicleIndicator);
    g_nativePush64(veh.a);
    g_nativePush64(veh.b);
    g_nativePush64(static_cast<uint64_t>(side));
    g_nativePush64(toggle ? 1ull : 0ull);
    g_nativeCall();
}

static void ScriptMain() {
    bool nativesReady = g_nativeInit && g_nativePush64 && g_nativeCall && g_nativeExists &&
                        g_nativeExists(kNatPlayerPedId) &&
                        g_nativeExists(kNatIsPedInAnyVehicle) &&
                        g_nativeExists(kNatGetVehiclePedIsUsing) &&
                        g_nativeExists(kNatSetVehicleIndicator);
    if (g_logLine) {
        g_logLine(nativesReady
            ? "KozmosKeys: Script fiber ready (silent 1=Sol, 2=Sag, 3=Dortlu, 4=HUD)"
            : "KozmosKeys: Warning - indicator natives unavailable");
    }

    while (!g_stopping.load(std::memory_order_relaxed)) {
        int act = g_pendingAction.exchange(0, std::memory_order_acq_rel);
        if (act != 0 && nativesReady) {
            Entity ped = CallPlayerPedId();
            if (ped.valid() && CallIsPedInAnyVehicle(ped)) {
                Entity veh = CallGetVehiclePedIsUsing(ped);
                if (veh.valid()) {
                    if (veh != g_lastVeh) {
                        g_leftOn = false;
                        g_rightOn = false;
                        g_hazardsOn = false;
                        g_lastVeh = veh;
                    }
                    if (act == 1) {
                        if (g_hazardsOn) {
                            g_hazardsOn = false;
                            CallSetVehicleIndicatorLights(veh, 2, false);
                            g_scriptWait(30);
                        }
                        g_leftOn = !g_leftOn;
                        if (g_leftOn && g_rightOn) {
                            g_rightOn = false;
                            CallSetVehicleIndicatorLights(veh, 0, false);
                            g_scriptWait(45);
                        }
                        CallSetVehicleIndicatorLights(veh, 1, g_leftOn);
                    } else if (act == 2) {
                        if (g_hazardsOn) {
                            g_hazardsOn = false;
                            CallSetVehicleIndicatorLights(veh, 2, false);
                            g_scriptWait(30);
                        }
                        g_rightOn = !g_rightOn;
                        if (g_rightOn && g_leftOn) {
                            g_leftOn = false;
                            CallSetVehicleIndicatorLights(veh, 1, false);
                            g_scriptWait(45);
                        }
                        CallSetVehicleIndicatorLights(veh, 0, g_rightOn);
                    } else if (act == 3) {
                        g_hazardsOn = !g_hazardsOn;
                        g_leftOn = false;
                        g_rightOn = false;
                        if (g_hazardsOn) {
                            CallSetVehicleIndicatorLights(veh, 2, true);
                        } else {
                            CallSetVehicleIndicatorLights(veh, 2, false);
                            CallSetVehicleIndicatorLights(veh, 0, false);
                            CallSetVehicleIndicatorLights(veh, 1, false);
                        }
                    }
                }
            }
        }
        PollModPanelInput();
        if (g_modPanelOpen.load(std::memory_order_relaxed) && g_blockGameInput) {
            g_blockGameInput(3u); // VH_BLOCK_KEYBOARD | VH_BLOCK_PAD_NAV
        }
        DrawModPanel();
        g_scriptWait(0);
    }
}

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

static void ApplyIconsAndTitleToWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    if (g_iconBig) {
        DWORD_PTR res = 0;
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_iconBig),
                            SMTO_ABORTIFHUNG, 250, &res);
        SetClassLongPtrW(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(g_iconBig));
    }
    if (g_iconSmall) {
        DWORD_PTR res = 0;
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_iconSmall),
                            SMTO_ABORTIFHUNG, 250, &res);
        SetClassLongPtrW(hwnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(g_iconSmall));
    }
    wchar_t cur[512] = {}, next[512] = {};
    if (GetWindowTextW(hwnd, cur, 512) > 0 && RewriteTitleIfNeeded(cur, next, 512)) {
        SetWindowTextW(hwnd, next);
    }
}

static DWORD WINAPI ApplyTaskbarIconThread(LPVOID) {
    Sleep(400);
    wchar_t path[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return 0;

    // Strip \bin\larp.exe -> root folder
    for (int step = 0; step < 2; ++step) {
        wchar_t* slash = wcsrchr(path, L'\\');
        if (!slash) return 0;
        *slash = L'\0';
    }
    wcscat_s(path, MAX_PATH, L"\\kozmos-gta6.ico");

    int cxBig = GetSystemMetrics(SM_CXICON);
    int cyBig = GetSystemMetrics(SM_CYICON);
    if (cxBig < 48) { cxBig = 48; cyBig = 48; }
    int cxSm = GetSystemMetrics(SM_CXSMICON);
    int cySm = GetSystemMetrics(SM_CYSMICON);
    if (cxSm <= 0) { cxSm = 16; cySm = 16; }

    g_iconBig = static_cast<HICON>(LoadImageW(nullptr, path, IMAGE_ICON, cxBig, cyBig, LR_LOADFROMFILE));
    g_iconSmall = static_cast<HICON>(LoadImageW(nullptr, path, IMAGE_ICON, cxSm, cySm, LR_LOADFROMFILE));

    DWORD myPid = GetCurrentProcessId();
    HWND found = nullptr;
    for (int i = 0; i < 40; ++i) {
        EnumCtx ctx{myPid, nullptr};
        EnumWindows(FindMainWndProc, reinterpret_cast<LPARAM>(&ctx));
        if (ctx.hwnd) {
            found = ctx.hwnd;
            ApplyIconsAndTitleToWindow(found);
            InstallF5WndProcBlock(found);
            break;
        }
        Sleep(500);
    }

    if (found) {
        Sleep(2000);
        ApplyIconsAndTitleToWindow(found);
        InstallF5WndProcBlock(found);
    }
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_thisModule = hModule;
        DisableThreadLibraryCalls(hModule);

        HMODULE mainExe = GetModuleHandleW(nullptr);
        bool keyHookOk = PatchModuleIat(mainExe, "USER32.dll", "GetAsyncKeyState",
                                        reinterpret_cast<void*>(HookedGetAsyncKeyState),
                                        reinterpret_cast<void**>(&g_origGetAsyncKeyState),
                                        &g_iatAsyncKeySlot);

        bool titleHookOk = PatchModuleIat(mainExe, "USER32.dll", "SetWindowTextW",
                                          reinterpret_cast<void*>(HookedSetWindowTextW),
                                          reinterpret_cast<void**>(&g_origSetWindowTextW),
                                          &g_iatSetWinTextSlot);

        HMODULE vh = GetModuleHandleA("ViceHook.dll");
        if (vh) {
            g_scriptRegister   = reinterpret_cast<FnScriptRegister>(GetProcAddress(vh, "scriptRegister"));
            g_scriptUnregister = reinterpret_cast<FnScriptUnregister>(GetProcAddress(vh, "scriptUnregister"));
            g_scriptWait       = reinterpret_cast<FnScriptWait>(GetProcAddress(vh, "scriptWait"));
            g_nativeInit       = reinterpret_cast<FnNativeInit>(GetProcAddress(vh, "nativeInit"));
            g_nativePush64     = reinterpret_cast<FnNativePush64>(GetProcAddress(vh, "nativePush64"));
            g_nativeCall       = reinterpret_cast<FnNativeCall>(GetProcAddress(vh, "nativeCall"));
            g_nativeExists     = reinterpret_cast<FnNativeExists>(GetProcAddress(vh, "nativeExists"));
            auto reg           = reinterpret_cast<FnKeyboardRegister>(GetProcAddress(vh, "keyboardHandlerRegister"));
            g_unregister       = reinterpret_cast<FnKeyboardUnregister>(GetProcAddress(vh, "keyboardHandlerUnregister"));
            g_logLine          = reinterpret_cast<FnLogLine>(GetProcAddress(vh, "logLine"));
            g_blockGameInput   = reinterpret_cast<FnBlockGameInput>(GetProcAddress(vh, "blockGameInput"));
            g_drawRect         = reinterpret_cast<FnDrawRect>(GetProcAddress(vh, "drawRect"));
            g_drawText         = reinterpret_cast<FnDrawText>(GetProcAddress(vh, "drawText"));
            g_createTexture    = reinterpret_cast<FnCreateTexture>(GetProcAddress(vh, "createTexture"));
            g_drawImage        = reinterpret_cast<FnDrawImage>(GetProcAddress(vh, "drawImage"));
            kozmos_bus::state();

            if (reg) {
                reg(OnKeyEvent);
            }
            if (g_scriptRegister && g_scriptWait) {
                g_scriptRegister(hModule, ScriptMain);
            }
            if (g_logLine) {
                char logBuf[192] = {};
                wsprintfA(logBuf, "KozmosKeys: IAT hooks key=%d title=%d | F3 panel | V->F7 (yaya+arac FP) | 1/2/3/4 ready",
                          keyHookOk ? 1 : 0, titleHookOk ? 1 : 0);
                g_logLine(logBuf);
            }
        }

        if (HANDLE hKeyWatch = CreateThread(nullptr, 0, CoreKeyWatchThread, nullptr, 0, nullptr)) CloseHandle(hKeyWatch);
        HANDLE hIconThread = CreateThread(nullptr, 0, ApplyTaskbarIconThread, nullptr, 0, nullptr);
        if (hIconThread) {
            CloseHandle(hIconThread);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true, std::memory_order_relaxed);
        for (auto& h : g_msgHooks) if (h.hook) { UnhookWindowsHookEx(h.hook); h.hook = nullptr; }
        if (g_unregister) {
            g_unregister(OnKeyEvent);
            g_unregister = nullptr;
        }
        if (g_scriptUnregister && g_thisModule) {
            g_scriptUnregister(g_thisModule);
            g_scriptUnregister = nullptr;
        }
        if (g_subclassedHwnd && IsWindow(g_subclassedHwnd) && g_origWndProc) {
            LONG_PTR curProc = GetWindowLongPtrW(g_subclassedHwnd, GWLP_WNDPROC);
            if (curProc == reinterpret_cast<LONG_PTR>(HookedGameWndProc)) {
                SetWindowLongPtrW(g_subclassedHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
            }
            g_subclassedHwnd = nullptr;
            g_origWndProc = nullptr;
        }
        RestoreIatSlot(g_iatAsyncKeySlot, reinterpret_cast<void*>(g_origGetAsyncKeyState));
        RestoreIatSlot(g_iatSetWinTextSlot, reinterpret_cast<void*>(g_origSetWindowTextW));
    }
    return TRUE;
}
