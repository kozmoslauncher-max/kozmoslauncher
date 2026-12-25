#pragma once
#include <windows.h>
#include <cstdint>
#include <string>

namespace kozmos_bus {

enum ModSlot : int {
    MOD_POLICE  = 0,
    MOD_MENU    = 1,
    MOD_SPOTIFY = 2,
    MOD_COOP    = 3,
    MOD_KEYS    = 4,
    MOD_COUNT   = 5
};

struct SharedState {
    uint32_t magic;
    uint32_t version;
    volatile LONG enabled[MOD_COUNT];
    volatile LONG panelOpen;
    volatile LONG seq;
    volatile LONG initialized;
};

inline constexpr uint32_t kMagic = 0x4B5A4D42u;
inline constexpr uint32_t kVersion = 1u;

inline const wchar_t* slotIniKey(int slot) {
    switch (slot) {
        case MOD_POLICE:  return L"police";
        case MOD_MENU:    return L"menu";
        case MOD_SPOTIFY: return L"spotify";
        case MOD_COOP:    return L"coop";
        case MOD_KEYS:    return L"keys";
        default:          return L"unknown";
    }
}

inline std::wstring resolveIniPath() {
    HMODULE mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&resolveIniPath), &mod);
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(mod, buf, MAX_PATH);
    std::wstring dir(buf);
    auto sl = dir.find_last_of(L"\\/");
    if (sl != std::wstring::npos) dir.resize(sl);
    // If inside ...\mods, go up one level to launcher root
    auto sl2 = dir.find_last_of(L"\\/");
    if (sl2 != std::wstring::npos) {
        std::wstring tail = dir.substr(sl2 + 1);
        if (_wcsicmp(tail.c_str(), L"mods") == 0) {
            dir.resize(sl2);
        }
    }
    std::wstring kzDir = dir + L"\\kozmos";
    CreateDirectoryW(kzDir.c_str(), nullptr);
    std::wstring stDir = kzDir + L"\\state";
    CreateDirectoryW(stDir.c_str(), nullptr);
    return stDir + L"\\mod-toggles.ini";
}

inline int slotDefault(int slot) {
    return (slot == MOD_POLICE) ? 0 : 1;
}

inline void loadFromIni(SharedState* s) {
    if (!s) return;
    std::wstring ini = resolveIniPath();
    for (int i = 0; i < MOD_COUNT; ++i) {
        UINT v = GetPrivateProfileIntW(L"Mods", slotIniKey(i), slotDefault(i), ini.c_str());
        InterlockedExchange(&s->enabled[i], v ? 1 : 0);
    }
}

inline void saveToIni(const SharedState* s) {
    if (!s) return;
    std::wstring ini = resolveIniPath();
    for (int i = 0; i < MOD_COUNT; ++i) {
        LONG v = InterlockedCompareExchange(const_cast<volatile LONG*>(&s->enabled[i]), 0, 0);
        WritePrivateProfileStringW(L"Mods", slotIniKey(i), v ? L"1" : L"0", ini.c_str());
    }
}

inline SharedState* state() {
    static SharedState* cached = []() -> SharedState* {
        HANDLE hMap = CreateFileMappingW(
            INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
            static_cast<DWORD>(sizeof(SharedState)), L"Local\\KozmosModToggles_v1");
        if (!hMap) return nullptr;
        void* view = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState));
        if (!view) {
            CloseHandle(hMap);
            return nullptr;
        }
        auto* s = reinterpret_cast<SharedState*>(view);
        if (InterlockedCompareExchange(&s->initialized, 1, 0) == 0) {
            s->version = kVersion;
            for (int i = 0; i < MOD_COUNT; ++i) s->enabled[i] = slotDefault(i);
            s->panelOpen = 0;
            s->seq = 1;
            loadFromIni(s);
            s->magic = kMagic;
            InterlockedExchange(&s->initialized, 2);
        } else {
            for (int i = 0; i < 300 && InterlockedCompareExchange(&s->initialized, 0, 0) == 1; ++i) {
                SwitchToThread();
                Sleep(1);
            }
        }
        return s;
    }();
    return cached;
}

// KOZMOS ONLINE: FasterMP (sixm.dll) bu surecte yukluyse tek kisilik modlar calismaz (menu, polis, coop).
// V kamerasi KozmosKeys'te oldugu icin acik kalir.
inline bool isOnline() {
    static volatile LONG found = 0;
    if (InterlockedCompareExchange(&found, 0, 0)) return true;
    if (!GetModuleHandleW(L"sixm.dll")) return false;
    InterlockedExchange(&found, 1);
    return true;
}

inline bool isEnabled(ModSlot slot) {
    if (slot < 0 || slot >= MOD_COUNT) return true;
    if ((slot == MOD_POLICE || slot == MOD_MENU || slot == MOD_COOP) && isOnline()) return false;
    SharedState* s = state();
    if (!s || InterlockedCompareExchange(&s->initialized, 0, 0) != 2 || s->magic != kMagic) {
        return slotDefault(slot) != 0;
    }
    return InterlockedCompareExchange(&s->enabled[slot], 0, 0) != 0;
}

inline void setEnabled(ModSlot slot, bool on) {
    if (slot < 0 || slot >= MOD_COUNT) return;
    SharedState* s = state();
    if (!s || InterlockedCompareExchange(&s->initialized, 0, 0) != 2 || s->magic != kMagic) return;
    InterlockedExchange(&s->enabled[slot], on ? 1 : 0);
    InterlockedIncrement(&s->seq);
    saveToIni(s);
}

// Separate ABI-safe overlay open bitmask so global-hook mods (e.g. Florinida FR WH_KEYBOARD_LL)
// stay silent while F3/F4/Home/F2 overlays are open.
enum OverlayBit : LONG {
    OVL_KEYS    = 1 << 0, // F3
    OVL_MENU    = 1 << 1, // F4
    OVL_SPOTIFY = 1 << 2, // Home
    OVL_COOP    = 1 << 3, // F2
};

struct OverlaySharedState {
    uint32_t magic;
    volatile LONG mask;
    volatile LONG initialized;
};

inline constexpr uint32_t kOverlayMagic = 0x4B5A4F56u;

inline OverlaySharedState* overlayState() {
    static OverlaySharedState* cached = []() -> OverlaySharedState* {
        HANDLE hMap = CreateFileMappingW(
            INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
            static_cast<DWORD>(sizeof(OverlaySharedState)), L"Local\\KozmosOverlayMask_v1");
        if (!hMap) return nullptr;
        void* view = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(OverlaySharedState));
        if (!view) {
            CloseHandle(hMap);
            return nullptr;
        }
        auto* s = reinterpret_cast<OverlaySharedState*>(view);
        if (InterlockedCompareExchange(&s->initialized, 1, 0) == 0) {
            s->mask = 0;
            s->magic = kOverlayMagic;
            InterlockedExchange(&s->initialized, 2);
        } else {
            for (int i = 0; i < 300 && InterlockedCompareExchange(&s->initialized, 0, 0) == 1; ++i) {
                SwitchToThread();
                Sleep(1);
            }
        }
        return s;
    }();
    return cached;
}

inline void setOverlayOpen(OverlayBit bit, bool open) {
    OverlaySharedState* s = overlayState();
    if (!s || InterlockedCompareExchange(&s->initialized, 0, 0) != 2 || s->magic != kOverlayMagic) return;
    if (open) {
        InterlockedOr(&s->mask, static_cast<LONG>(bit));
    } else {
        InterlockedAnd(&s->mask, ~static_cast<LONG>(bit));
    }
}

inline LONG overlayMask() {
    OverlaySharedState* s = overlayState();
    if (!s || InterlockedCompareExchange(&s->initialized, 0, 0) != 2 || s->magic != kOverlayMagic) return 0;
    return InterlockedCompareExchange(&s->mask, 0, 0);
}

inline bool isPanelOpen() {
    SharedState* s = state();
    if (!s || InterlockedCompareExchange(&s->initialized, 0, 0) != 2 || s->magic != kMagic) return false;
    return InterlockedCompareExchange(&s->panelOpen, 0, 0) != 0;
}

inline bool isAnyOverlayOpen() {
    return isPanelOpen() || (overlayMask() != 0);
}

inline void setPanelOpen(bool open) {
    SharedState* s = state();
    if (s && InterlockedCompareExchange(&s->initialized, 0, 0) == 2 && s->magic == kMagic) {
        InterlockedExchange(&s->panelOpen, open ? 1 : 0);
    }
    setOverlayOpen(OVL_KEYS, open);
}

// Separate ABI-safe mapping for vehicle mod toggle (default 0 = OFF).
// Keeps Local\KozmosModToggles_v1 (MOD_COUNT = 5) untouched for existing plugins.
struct VehicleSharedState {
    uint32_t magic;
    volatile LONG vehiclesEnabled;
    volatile LONG initialized;
};

inline constexpr uint32_t kVehicleMagic = 0x4B5A5648u;

inline VehicleSharedState* vehicleState() {
    static VehicleSharedState* cached = []() -> VehicleSharedState* {
        HANDLE hMap = CreateFileMappingW(
            INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
            static_cast<DWORD>(sizeof(VehicleSharedState)), L"Local\\KozmosVehicleToggle_v1");
        if (!hMap) return nullptr;
        void* view = MapViewOfFile(hMap, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(VehicleSharedState));
        if (!view) {
            CloseHandle(hMap);
            return nullptr;
        }
        auto* s = reinterpret_cast<VehicleSharedState*>(view);
        if (InterlockedCompareExchange(&s->initialized, 1, 0) == 0) {
            s->magic = kVehicleMagic;
            UINT v = GetPrivateProfileIntW(L"Mods", L"vehicles", 0, resolveIniPath().c_str());
            InterlockedExchange(&s->vehiclesEnabled, v == 1 ? 1 : 0);
        }
        return s;
    }();
    return cached;
}

inline bool isVehiclesEnabled() {
    VehicleSharedState* s = vehicleState();
    if (!s || s->magic != kVehicleMagic) return false;
    return InterlockedCompareExchange(&s->vehiclesEnabled, 0, 0) != 0;
}

inline void setVehiclesEnabled(bool on) {
    VehicleSharedState* s = vehicleState();
    if (!s || s->magic != kVehicleMagic) return;
    InterlockedExchange(&s->vehiclesEnabled, on ? 1 : 0);
    WritePrivateProfileStringW(L"Mods", L"vehicles", on ? L"1" : L"0", resolveIniPath().c_str());
}

inline bool isPoliceDllPresent() {
    std::wstring ini = resolveIniPath();
    // ini = <root>\kozmos\state\mod-toggles.ini -> <root>\mods\Florinida FR.dll
    std::wstring p = ini;
    for (int i = 0; i < 3; ++i) {
        size_t sl = p.find_last_of(L"\\/");
        if (sl == std::wstring::npos) return false;
        p.resize(sl);
    }
    DWORD a = GetFileAttributesW((p + L"\\mods\\Florinida FR.dll").c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool isEffectivePoliceActive() {
    return isPoliceDllPresent() && isEnabled(MOD_POLICE);
}

} // namespace kozmos_bus
