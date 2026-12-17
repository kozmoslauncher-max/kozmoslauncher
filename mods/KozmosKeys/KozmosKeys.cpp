#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <cwchar>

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

static std::atomic<bool> g_stopping{false};
static std::atomic<int> g_pendingAction{0}; // 1=Left, 2=Right, 3=Hazards
static std::atomic<ULONGLONG> g_spoofKey2UntilMs{0};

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

static LRESULT CALLBACK HookedGameWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if ((msg == WM_KEYDOWN || msg == WM_KEYUP || msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) &&
        (wParam == VK_F5 || wParam == VK_F8)) {
        return 0;
    }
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
    if (vKey == 0x31 || vKey == 0x33 || vKey == 0x34 || vKey == VK_F5 || vKey == VK_F8) {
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

static void OnKeyEvent(DWORD key, WORD /*repeats*/, BYTE /*scanCode*/, BOOL /*isExtended*/,
                       BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow || wasDownBefore || isWithAlt) {
        return;
    }
    if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) || (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
        return;
    }

    ULONGLONG now = GetTickCount64();
    if (key == 0x56) {
        if (now - g_lastF7Ms < 250) return;
        g_lastF7Ms = now;
        HANDLE hThread = CreateThread(nullptr, 0, SendF7Thread, nullptr, 0, nullptr);
        if (hThread) CloseHandle(hThread);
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

            if (reg) {
                reg(OnKeyEvent);
            }
            if (g_scriptRegister && g_scriptWait) {
                g_scriptRegister(hModule, ScriptMain);
            }
            if (g_logLine) {
                char logBuf[192] = {};
                wsprintfA(logBuf, "KozmosKeys: IAT hooks key=%d title=%d | V->F7 | 1/2/3/4 ready",
                          keyHookOk ? 1 : 0, titleHookOk ? 1 : 0);
                g_logLine(logBuf);
            }
        }

        HANDLE hIconThread = CreateThread(nullptr, 0, ApplyTaskbarIconThread, nullptr, 0, nullptr);
        if (hIconThread) {
            CloseHandle(hIconThread);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true, std::memory_order_relaxed);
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
