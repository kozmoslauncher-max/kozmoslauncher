#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>
#include "../KozmosKeys/KozmosModBus.h"

#pragma pack(push, 1)
struct Entity {
    uint64_t a = 0;
    uint64_t b = 0;
    bool valid() const { return a != 0 || b != 0; }
    bool operator==(const Entity& o) const { return a == o.a && b == o.b; }
    bool operator!=(const Entity& o) const { return !(*this == o); }
};

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float _w = 0.0f;
};
#pragma pack(pop)

static_assert(sizeof(Entity) == 16, "Entity must be 16 bytes");
static_assert(sizeof(Vector3) == 16, "Vector3 must be 16 bytes");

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
typedef void (*FnBlockGameInput)(uint32_t what);
typedef void (*FnDrawRect)(float x, float y, float w, float h, uint32_t rgba);
typedef void (*FnDrawText)(const char* utf8, float x, float y, float size, uint32_t rgba, int align);
typedef int (*FnCreateTexture)(const char* utf8Path);
typedef void (*FnDrawImage)(int texture, float x, float y, float w, float h, float opacity);
typedef void (*FnShowNotification)(const char* utf8);
typedef BOOL (*FnSpawnVehicle)(uint64_t modelKey, Vector3 pos, float heading, Entity* out);
typedef BOOL (*FnSpawnPed)(uint64_t modelKey, Vector3 pos, float heading, Entity* out);
typedef void (*FnLogLine)(const char* utf8);

namespace nat {
    static constexpr uint64_t PLAYER_PED_ID                      = 0x6471F11FF69D8A77ull;
    static constexpr uint64_t GET_ENTITY_COORDS                  = 0x6C660BB25792A0F9ull;
    static constexpr uint64_t SET_ENTITY_COORDS                  = 0xF9F5FD94F97BC258ull;
    static constexpr uint64_t SET_ENTITY_COORDS_NO_OFFSET        = 0x53E25C7ADC65CCAEull;
    static constexpr uint64_t GET_ENTITY_HEADING                 = 0x91D0AAF83DCF226Aull;
    static constexpr uint64_t SET_ENTITY_HEADING                 = 0xBA3B9AE430D463F9ull;
    static constexpr uint64_t GET_ENTITY_ROTATION                = 0x3CD34B701F635079ull;
    static constexpr uint64_t SET_ENTITY_ROTATION                = 0x0121BBE16337CEB2ull;
    static constexpr uint64_t SET_ENTITY_VELOCITY                = 0x91692E90E3664484ull;
    static constexpr uint64_t GET_ENTITY_SPEED                   = 0x5ACC207E04945AEFull;
    static constexpr uint64_t GET_ENTITY_SPEED_VECTOR            = 0x95BE623A0D24F67Eull;
    static constexpr uint64_t GET_ENTITY_FORWARD_VECTOR          = 0xA44F6468DBED263Full;
    static constexpr uint64_t GET_ENTITY_MODEL                   = 0x6DEF2C9A2589560Cull;
    static constexpr uint64_t GET_ENTITY_HEALTH                  = 0x158C3F087DC97878ull;
    static constexpr uint64_t SET_ENTITY_HEALTH                  = 0x742054EA53D89812ull;
    static constexpr uint64_t GET_ENTITY_MAX_HEALTH              = 0x92E8F3C3EA28A89Full;
    static constexpr uint64_t IS_ENTITY_DEAD                     = 0x18AFB44582A4E077ull;
    static constexpr uint64_t DOES_ENTITY_EXIST                  = 0xD1F0E9882BD42914ull;
    static constexpr uint64_t DELETE_ENTITY                      = 0x42E65B68B32C7387ull;
    static constexpr uint64_t SET_ENTITY_AS_MISSION_ENTITY       = 0xF7D1A79123E63D77ull;
    static constexpr uint64_t SET_ENTITY_INVINCIBLE              = 0x3BD903475A3C78C9ull;
    static constexpr uint64_t FREEZE_ENTITY_POSITION             = 0x294E68AB82610485ull;
    static constexpr uint64_t IS_ENTITY_VISIBLE                  = 0x805BFB3500369134ull;
    static constexpr uint64_t SET_ENTITY_VISIBLE                 = 0x37B27ED0E86B4B03ull;
    static constexpr uint64_t SET_ENTITY_NO_COLLISION_ENTITY     = 0x7DDC3C721FC840F9ull;
    static constexpr uint64_t IS_ENTITY_A_PED                    = 0xD225B15A307E896Eull;
    static constexpr uint64_t IS_ENTITY_A_VEHICLE                = 0xA03313B33C26950Bull;
    static constexpr uint64_t IS_ENTITY_IN_AIR                   = 0xB68DFF497791C813ull;
    static constexpr uint64_t IS_PED_IN_ANY_VEHICLE              = 0xE2DA35F466854298ull;
    static constexpr uint64_t GET_VEHICLE_PED_IS_USING           = 0xE5D157829F6B52FEull;
    static constexpr uint64_t GET_PED_IN_VEHICLE_SEAT            = 0x8F49AC9944BF22DDull;
    static constexpr uint64_t TASK_WARP_PED_INTO_VEHICLE         = 0xEE3A097B6582F6EBull;
    static constexpr uint64_t SET_PED_INTO_VEHICLE               = 0x61E3F9C208A4F29Dull;
    static constexpr uint64_t IS_VEHICLE_SEAT_FREE               = 0x355B131B1FAD3E4Eull;
    static constexpr uint64_t GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS = 0xEA19D1F9563AA0E3ull;
    static constexpr uint64_t CLEAR_PED_TASKS_IMMEDIATELY        = 0x834CDF67555CB075ull;
    static constexpr uint64_t CLEAR_PED_TASKS                    = 0xE9500D321E10C3EDull;
    static constexpr uint64_t SET_BLOCKING_OF_NON_TEMP_EVENTS    = 0x9268240B607556B2ull;
    static constexpr uint64_t SET_PED_CAN_RAGDOLL                = 0xA95AB1D54ED7C88Full;
    static constexpr uint64_t SET_PED_KEEP_TASK                  = 0xF043FD1068E2C789ull;
    static constexpr uint64_t IS_PED_A_PLAYER                    = 0x73934974EDACB3CBull;
    static constexpr uint64_t IS_PED_WALKING                     = 0xD464F8E521B3E7B4ull;
    static constexpr uint64_t IS_PED_RUNNING                     = 0xE890D75D3AD79003ull;
    static constexpr uint64_t IS_PED_SPRINTING                   = 0xD3F03E97A81BA832ull;
    static constexpr uint64_t IS_PED_JUMPING                     = 0xFF5F4068312543A6ull;
    static constexpr uint64_t IS_PED_DUCKING                     = 0x4A3A181499F79EF6ull;
    static constexpr uint64_t IS_PED_RAGDOLL                     = 0xA7E3A4AAB81B1688ull;
    static constexpr uint64_t IS_PED_SHOOTING                    = 0x32F80E5ECB9E97D7ull;
    static constexpr uint64_t IS_PLAYER_FREE_AIMING              = 0xB41E31626C906982ull;
    static constexpr uint64_t SET_PED_DESIRED_HEADING            = 0xD557018F55A58131ull;
    static constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE         = 0x5AF5C62EF7A407F0ull;
    static constexpr uint64_t TASK_GO_TO_COORD_ANY_MEANS         = 0x8705C177A43BB734ull;
    static constexpr uint64_t TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD = 0xC7A4753FEECEA54Cull;
    static constexpr uint64_t TASK_ACHIEVE_HEADING               = 0x6780E0C26C46C5C8ull;
    static constexpr uint64_t TASK_JUMP                          = 0xFB1F984EF51BF79Eull;
    static constexpr uint64_t TASK_DUCK                          = 0x679453DC5EB4A040ull;
    static constexpr uint64_t TASK_STAND_STILL                   = 0x126CE6A66E641EC1ull;
    static constexpr uint64_t SHOOT_SINGLE_BULLET_BETWEEN_COORDS = 0x389F90D37989AB34ull;
    static constexpr uint64_t GET_CURRENT_PED_WEAPON             = 0x465FE2ABC5781BB4ull;
    static constexpr uint64_t SET_CURRENT_PED_WEAPON             = 0xAB6883F352096D4Dull;
    static constexpr uint64_t HAS_PED_GOT_WEAPON                 = 0x770BD74372134FD0ull;
    static constexpr uint64_t GIVE_WEAPON_COLLECTION_TO_PED      = 0x338DA2FB7665FB50ull;
    static constexpr uint64_t GET_DEFAULT_UNARMED_WEAPON_HASH    = 0x12D191DEF700EF66ull;
    static constexpr uint64_t SET_VEHICLE_ENGINE_ON              = 0x3465D18749B305EBull;
    static constexpr uint64_t SET_VEHICLE_FORWARD_SPEED          = 0x60ED09180606D50Bull;
    static constexpr uint64_t SET_VEHICLE_STEER_BIAS             = 0x1611B03C7B2551EEull;
    static constexpr uint64_t SET_VEHICLE_HANDBRAKE              = 0x3B1668EF6E41AE51ull;
    static constexpr uint64_t SET_VEHICLE_DOORS_LOCKED           = 0xF8A2AA2669087595ull;
    static constexpr uint64_t GET_VEHICLE_ENGINE_HEALTH          = 0xBC4DDF7E6F240053ull;
    static constexpr uint64_t SET_VEHICLE_ENGINE_HEALTH          = 0x74B9AB107423A466ull;
    static constexpr uint64_t GET_VEHICLE_BODY_HEALTH            = 0x81CC3E91BDEEC47Aull;
    static constexpr uint64_t SET_VEHICLE_BODY_HEALTH            = 0x0D73985FAA33551Bull;
    static constexpr uint64_t IS_VEHICLE_TYRE_BURST              = 0x0522993D57192214ull;
    static constexpr uint64_t SET_VEHICLE_TYRE_BURST             = 0x7EBEF0D1E7E88C8Dull;
    static constexpr uint64_t EXPLODE_VEHICLE                    = 0x13A896288A231261ull;
    static constexpr uint64_t VEH_MOD_GET_SLOT                   = 0x5F92584040AFFA8Bull;
    static constexpr uint64_t VEH_MOD_FIT_ITEM                   = 0xF8D9720AB9633C40ull;
    static constexpr uint64_t VEH_MOD_REMOVE_ITEM                = 0xBAF45734DD937C4Eull;
    static constexpr uint64_t GET_CLOCK_HOURS                    = 0x3D4E6E6637D30DF7ull;
    static constexpr uint64_t GET_CLOCK_MINUTES                  = 0x47DC2440B1E9DDCEull;
    static constexpr uint64_t GET_CLOCK_SECONDS                  = 0x9D4A0F7F49EFE541ull;
    static constexpr uint64_t SET_CLOCK_TIME                     = 0x04D21127C5AD3A60ull;
    static constexpr uint64_t GET_PREV_WEATHER_TYPE_HASH_NAME    = 0x4358CD16B414BD51ull;
    static constexpr uint64_t SET_WEATHER_TYPE                   = 0x01F6A4A5A6E8B0E5ull;
    static constexpr uint64_t CLEAR_WEATHER_TYPE_PERSIST         = 0xECE1B51627A201A3ull;
    static constexpr uint64_t GET_CURR_WEATHER_STATE             = 0xCBD0EB0DF539864Dull;
    static constexpr uint64_t SET_CURR_WEATHER_STATE             = 0x5E2192A205C1C357ull;
    static constexpr uint64_t GET_GAMEPLAY_CAM_ROT               = 0xA7D6A859FDAD2D4Aull;
    static constexpr uint64_t GET_SCREEN_COORD_FROM_WORLD_COORD  = 0x3374F13934AF2850ull;
    static constexpr uint64_t IS_SCREEN_FADED_OUT                = 0x20D007B80AB8D37Full;
    static constexpr uint64_t IS_PLAYER_SWITCH_IN_PROGRESS       = 0xAD6886E212DF34E0ull;
    static constexpr uint64_t BLIP_ADD_FOR_COORDS                = 0x09692FFDAAB262ACull;
    static constexpr uint64_t SET_BLIP_COORDS                    = 0x1DC2B631B0098B0Aull;
    static constexpr uint64_t SET_BLIP_SPRITE                    = 0xF812ADA38B08B2CDull;
    static constexpr uint64_t SET_BLIP_SCALE                     = 0x84D05DA82C78BBE9ull;
    static constexpr uint64_t DOES_BLIP_EXIST                    = 0xBF7F4C4E327D05E8ull;
    static constexpr uint64_t REMOVE_BLIP                        = 0xB8555AB50D3C3625ull;
    static constexpr uint64_t GET_PED_NEARBY_PEDS                = 0x8173B594DC070A03ull;
    static constexpr uint64_t GET_PED_NEARBY_VEHICLES            = 0x05DEF27D30079634ull;
    static constexpr uint64_t SET_VEHICLE_DENSITY_MULTIPLIER     = 0x03D84ECC9F9C8B14ull;
    static constexpr uint64_t SET_PARKED_VEHICLE_DENSITY_MULTIPLIER = 0xC729E2B501205689ull;
    static constexpr uint64_t SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER = 0x6F1E15F3E06E2BBBull;
    static constexpr uint64_t SET_AMBIENT_VEH_DENSITY_EXTRA_A    = 0x48E24B3273B0167Dull;
    static constexpr uint64_t SET_AMBIENT_VEH_DENSITY_EXTRA_B    = 0x5500241FDEFFE663ull;
    static constexpr uint64_t SET_AMBIENT_VEHICLES_ENABLED_A     = 0x817D5675EEA93911ull;
    static constexpr uint64_t SET_AMBIENT_VEHICLES_ENABLED_B     = 0xB1C924780BB2BB92ull;
    static constexpr uint64_t SET_PED_DENSITY_MULTIPLIER         = 0x20E10293D13ADD21ull;
    static constexpr uint64_t SET_SCENARIO_PED_DENSITY_MULTIPLIER = 0x5E3FC76785AA9EBCull;
    static constexpr uint64_t SET_AMBIENT_PED_DENSITY_MULTIPLIER = 0x1DF591DA54F2AAC0ull;
    static constexpr uint64_t SET_CREATE_RANDOM_COPS             = 0xFDB2AC92EFD1974Dull;
    static constexpr uint64_t REQUEST_COLLISION_AT_COORD         = 0x9D5FCC36F5C8DF0Eull;
    static constexpr uint64_t SET_MAX_WANTED_LEVEL               = 0x11DC91E6D75B42D3ull;
    static constexpr uint64_t CLEAR_PLAYER_WANTED_LEVEL          = 0x6D738559B1B46693ull;
    static constexpr uint64_t SET_DISABLE_PLAYER_WANTED_LEVEL    = 0xC6E004E4798B2EC7ull;
    static constexpr uint64_t INV_GET_ID_FROM_PED                = 0x5C09919CEC2DCB5Dull;
    static constexpr uint64_t INV_GET_GUID_FROM_ITEMID           = 0xE7A37576779202C1ull;
    static constexpr uint64_t INV_GET_ITEM                       = 0x3B546F7668FF1710ull;
    static constexpr uint64_t INV_GET_ITEM_CHILD                 = 0xD4C7C4BB3265B7A0ull;
    static constexpr uint64_t INV_EQUIP_ITEM_WITH_GUID           = 0x7AD89F2F8CBCEE1Dull;
}

static constexpr uint32_t kPaintSlotPrimary   = 0xFDB508CBu;
static constexpr uint32_t kPaintSlotSecondary = 0x96853611u;
static constexpr uint32_t kCharacterItem      = 0x4F31C2D3u;
static constexpr uint32_t kWardrobeItem       = 0x350BCC77u;
static constexpr uint32_t kWardrobeSlot       = 0x3DABBFA7u;
static constexpr uint32_t kLoadoutType        = 0x066532DDu;

static constexpr uint32_t kWeaponCollections[28] = {
    0xAFEF2A99u, 0x8DB35C42u, 0xADBC0C67u, 0x9D5558E1u,
    0x34C4B39Fu, 0x8085641Cu, 0xF2B974F6u, 0x3B8F078Au,
    0x9311DED4u, 0x836BDE17u, 0x6741638Eu, 0xA44FE437u,
    0x514C6E15u, 0xAD8484F0u, 0xF522A594u, 0x1C4D8EFBu,
    0x70485B49u, 0x73AE481Au, 0x42602354u, 0xA0C88F2Du,
    0xB7180766u, 0xD7708FADu, 0xEDB7C986u, 0x0CA721B8u,
    0xA56B09F2u, 0xF739D07Eu, 0x8C646009u, 0x931119C0u
};

static constexpr uint32_t JoaatLower(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + ('a' - 'A'));
        h += static_cast<uint8_t>(c);
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}
static constexpr uint32_t kBlipStyleCompanion = JoaatLower("blip_style_companion");
static constexpr uint32_t kBlipIconPed        = JoaatLower("blip_npc_large");
static constexpr uint32_t kBlipIconCar        = JoaatLower("blip_car");
static constexpr uint32_t kBlipIconLoot       = JoaatLower("blip_ambient_package");

static HMODULE g_thisModule = nullptr;
static FnScriptRegister g_scriptRegister = nullptr;
static FnScriptUnregister g_scriptUnregister = nullptr;
static FnScriptWait g_scriptWait = nullptr;
static FnNativeInit g_nativeInit = nullptr;
static FnNativePush64 g_nativePush64 = nullptr;
static FnNativeCall g_nativeCall = nullptr;
static FnNativeExists g_nativeExists = nullptr;
static FnKeyboardRegister g_keyboardRegister = nullptr;
static FnKeyboardUnregister g_keyboardUnregister = nullptr;
static FnBlockGameInput g_blockGameInput = nullptr;
static FnDrawRect g_drawRect = nullptr;
static FnDrawText g_drawText = nullptr;
static FnCreateTexture g_createTexture = nullptr;
static FnDrawImage g_drawImage = nullptr;

struct CoopUiTex {
    bool tried = false;
    int panel = -1, banner = -1, rowSel = -1, rowIdle = -1, toast = -1;
    int swOn = -1, swOff = -1, keycap = -1;
};
static CoopUiTex g_coopUiTex;

static int LoadCoopUiPng(const wchar_t* fileName) {
    if (!g_createTexture || !g_thisModule) return -1;
    wchar_t modPath[MAX_PATH] = {};
    if (!GetModuleFileNameW(g_thisModule, modPath, MAX_PATH)) return -1;
    wchar_t* slash = wcsrchr(modPath, L'\\');
    if (!slash) return -1;
    *(slash + 1) = L'\0';
    wchar_t full[MAX_PATH] = {};
    swprintf_s(full, L"%sKozmosCoop\\ui\\%s", modPath, fileName);
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) return -1;
    char utf8[MAX_PATH * 3] = {};
    if (!WideCharToMultiByte(CP_UTF8, 0, full, -1, utf8, sizeof(utf8), nullptr, nullptr)) return -1;
    return g_createTexture(utf8);
}

static void EnsureCoopUiTextures() {
    if (g_coopUiTex.tried || !g_createTexture) return;
    g_coopUiTex.tried = true;
    g_coopUiTex.panel   = LoadCoopUiPng(L"kz_panel.png");
    g_coopUiTex.banner  = LoadCoopUiPng(L"kz_banner.png");
    g_coopUiTex.rowSel  = LoadCoopUiPng(L"kz_row_sel.png");
    g_coopUiTex.rowIdle = LoadCoopUiPng(L"kz_row_idle.png");
    g_coopUiTex.toast   = LoadCoopUiPng(L"kz_toast.png");
    g_coopUiTex.swOn    = LoadCoopUiPng(L"kz_switch_on.png");
    g_coopUiTex.swOff   = LoadCoopUiPng(L"kz_switch_off.png");
    g_coopUiTex.keycap  = LoadCoopUiPng(L"kz_keycap.png");
}
static FnShowNotification g_showNotification = nullptr;
static FnSpawnVehicle g_spawnVehicle = nullptr;
static FnSpawnPed g_spawnPed = nullptr;
static FnLogLine g_logLine = nullptr;

template <typename T>
static inline void vhPush(const T& v) {
    static_assert(sizeof(T) <= 16, "cell size > 16");
    if constexpr (std::is_same_v<T, bool>) {
        g_nativePush64(v ? 1ull : 0ull);
    } else if constexpr (sizeof(T) <= 8) {
        uint64_t c = 0;
        std::memcpy(&c, &v, sizeof(T));
        g_nativePush64(c);
    } else {
        uint64_t c[2] = {0, 0};
        std::memcpy(c, &v, sizeof(T));
        g_nativePush64(c[0]);
        g_nativePush64(c[1]);
    }
}

template <typename R, typename... A>
static inline R vhInvoke(uint64_t id, A... args) {
    g_nativeInit(id);
    (vhPush(args), ...);
    uint64_t* ret = g_nativeCall();
    if constexpr (!std::is_void_v<R>) {
        R out{};
        if (ret) {
            if constexpr (std::is_same_v<R, bool>) {
                out = (ret[0] & 0xFF) != 0;
            } else {
                std::memcpy(&out, ret, sizeof(R));
            }
        }
        return out;
    }
}

static void Logf(const char* fmt, ...) {
    if (!g_logLine) return;
    char buf[512] = {};
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf) - 1, fmt, ap);
    va_end(ap);
    g_logLine(buf);
}

static void Notify(const char* msg) {
    if (g_showNotification && msg) g_showNotification(msg);
}

// ---- Packet Protocol v6 ----
static constexpr uint32_t kPktMagic = 0x504F434Bu; // 'KCOP'
static constexpr uint16_t kPktVersion = 6;
static constexpr int kMaxWorldVehs = 10;
static constexpr int kMaxWorldPeds = 10;
static constexpr int kMaxOutfitItems = 32;

enum PacketType : uint8_t {
    PKT_HELLO    = 1,
    PKT_WELCOME  = 2,
    PKT_STATE    = 3,
    PKT_HIT      = 4,
    PKT_PING     = 5,
    PKT_PONG     = 6,
    PKT_BYE      = 7,
    PKT_WORLD    = 8,
    PKT_VEH      = 10,
    PKT_VEH_GONE = 11,
    PKT_SW       = 12,
    PKT_OUTFIT   = 13,
    PKT_DROP     = 14,
    PKT_PICKUP   = 15
};

enum ActionFlags : uint8_t {
    ACT_WALK    = 1 << 0,
    ACT_RUN     = 1 << 1,
    ACT_SPRINT  = 1 << 2,
    ACT_JUMP    = 1 << 3,
    ACT_IN_AIR  = 1 << 4,
    ACT_AIM     = 1 << 5,
    ACT_RAGDOLL = 1 << 6,
    ACT_BRAKE   = 1 << 7
};

enum ExtraFlags : uint8_t {
    XACT_CROUCH = 1 << 0
};

#pragma pack(push, 1)
struct PacketHeader {
    uint32_t magic;
    uint16_t version;
    uint8_t  type;
    uint8_t  flags;
};

struct PktHello {
    PacketHeader hdr;
    char nickname[24];
};

struct PktWelcome {
    PacketHeader hdr;
    char nickname[24];
    uint8_t syncTime;
    uint8_t pvpDamage;
    uint8_t trafficMode;
};

struct PktState {
    PacketHeader hdr;
    uint32_t seq;
    float pos[3];
    float vel[3];
    float rot[3];
    float heading;
    float aimDir[3];
    uint64_t pedModel;
    uint64_t vehModel;
    int16_t health;
    int16_t maxHealth;
    int8_t  inVehicle;
    int8_t  seatIdx;
    uint8_t shooting;
    uint8_t dead;
    uint8_t clockHour;
    uint8_t clockMinute;
    uint8_t ridingWithPeer;
    uint8_t extraFlags;
    uint32_t weatherHash;
    uint32_t weatherNext;
    float weatherBlend;
    uint32_t paintPrimary;
    uint32_t paintSecondary;
    float moveSpeed;
    float vehForwardSpeed;
    float vehSteer;
    uint32_t weaponHash;
    uint8_t clockSecond;
    uint8_t actionFlags;
    uint16_t padV3;
    uint32_t vehNetId;
    uint8_t inServerWorld;
    uint8_t padV4[3];
    char nickname[24];
};

struct NetWorldVeh {
    uint64_t netId;
    uint64_t model;
    float pos[3];
    float rot[3];
    float vel[3];
    float heading;
    float fwdSpeed;
    uint32_t paintPrimary;
};

struct NetWorldPed {
    uint64_t netId;
    uint64_t model;
    float pos[3];
    float vel[3];
    float heading;
    float speed;
    uint8_t flags;
    uint8_t pad[3];
};

struct PktWorld {
    PacketHeader hdr;
    uint32_t seq;
    uint8_t vehCount;
    uint8_t pedCount;
    uint16_t pad;
    NetWorldVeh vehs[kMaxWorldVehs];
    NetWorldPed peds[kMaxWorldPeds];
};

struct PktVeh {
    PacketHeader hdr;
    uint32_t id;
    uint16_t epoch;
    uint8_t flags; // 1 = driverPresent, 2 = brake, 4 = exploded
    uint8_t pad;
    uint64_t model;
    float pos[3];
    float rot[3];
    float vel[3];
    float fwdSpeed;
    float steer;
    uint32_t paint1;
    uint32_t paint2;
    float heading;
    float engineHealth;
    float bodyHealth;
    uint8_t tyreBurstMask;
    uint8_t padV6[3];
};

struct PktVehGone {
    PacketHeader hdr;
    uint32_t id;
};

struct PktSW {
    PacketHeader hdr;
    uint32_t seq;
    uint8_t active;
    uint8_t trafficMode; // 0 = Canli Trafik + NPC (Default), 1 = Temiz Trafiksiz
    uint16_t pad;
    float spawn[3];
    float spawnHeading;
};

struct PktOutfit {
    PacketHeader hdr;
    uint8_t count;
    uint8_t pad[3];
    uint32_t items[kMaxOutfitItems];
};

struct PktDrop {
    PacketHeader hdr;
    uint32_t dropId;
    uint8_t kind; // 1 = weapon, 2 = medkit
    uint8_t pad[3];
    uint32_t weaponHash;
    float pos[3];
    char ownerName[24];
};

struct PktPickup {
    PacketHeader hdr;
    uint32_t dropId;
};

struct PktHit {
    PacketHeader hdr;
    uint32_t eventSeq;
    int16_t damage;
    uint16_t reserved;
};

struct PktPing {
    PacketHeader hdr;
    uint64_t sentMs;
};
#pragma pack(pop)

static_assert(sizeof(PktVeh) == 92, "PktVeh must be 92 bytes");
static_assert(sizeof(PktVehGone) == 12, "PktVehGone must be 12 bytes");
static_assert(sizeof(PktSW) == 32, "PktSW must be 32 bytes");
static_assert(sizeof(PktOutfit) == 140, "PktOutfit must be 140 bytes");
static_assert(sizeof(PktDrop) == 56, "PktDrop must be 56 bytes");
static_assert(sizeof(PktPickup) == 12, "PktPickup must be 12 bytes");
static_assert(sizeof(NetWorldVeh) == 64, "NetWorldVeh must be 64 bytes");
static_assert(sizeof(NetWorldPed) == 52, "NetWorldPed must be 52 bytes");
static_assert(sizeof(PktWorld) <= 1200, "PktWorld must fit single UDP MTU");

enum NetMode : int {
    MODE_IDLE   = 0,
    MODE_HOST   = 1,
    MODE_CLIENT = 2
};

struct LocalConfig {
    char nickname[24] = "Oyuncu";
    char hostIp[32]   = "26.0.0.1";
    int  port         = 7777;
    bool syncTime     = true;
    bool pvpDamage    = true;
    bool syncWorld    = true;
    bool sharedNpcs   = true;
    bool autoOnlineWorld = true;
    int  trafficMode  = 0; // 0 = Canli Trafik + NPC (Default), 1 = Temiz Trafiksiz
    int  storySaved   = 0;
    float storyX      = 0.0f;
    float storyY      = 0.0f;
    float storyZ      = 0.0f;
    float storyH      = 0.0f;
    int  storyHour    = 12;
    int  storyMin     = 0;
};

struct StateSample {
    bool valid = false;
    ULONGLONG recvMs = 0;
    PktState pkt{};
};

static std::atomic<bool> g_stopping{false};
static std::atomic<int>  g_netMode{MODE_IDLE};
static std::atomic<bool> g_peerConnected{false};
static std::atomic<bool> g_wantTeleport{false};
static std::atomic<bool> g_wantRideFriend{false};
static std::atomic<bool> g_wantDisconnect{false};
static std::atomic<bool> g_swWantToggle{false};
static std::atomic<bool> g_swAutoEnterOnHost{false};
static std::atomic<bool> g_wantReturnStory{false};
static std::atomic<bool> g_wantDropNow{false};
static std::atomic<bool> g_swActiveUi{false};
static std::atomic<int>  g_trafficModeUi{0};
static std::atomic<int>  g_pendingNetCmd{0};
static std::atomic<int>  g_pingMs{0};

static std::mutex g_cfgMutex;
static LocalConfig g_cfg;
static std::string g_iniPath;
static std::string g_localIpsText = "-";

static std::mutex g_netMutex;
static PktState g_localOutState{};
static bool g_hasLocalOutState = false;
static PktWorld g_localWorldOut{};
static bool g_hasLocalWorld = false;
static StateSample g_remotePrev{};
static StateSample g_remoteCurr{};
static PktWorld g_remoteWorld{};
static ULONGLONG g_remoteWorldRecvMs = 0;
static bool g_hasRemoteWorld = false;
static char g_remoteName[24] = "Arkadas";
static int g_remoteLastSeq = -1;
static int g_remoteLastWorldSeq = -1;
static ULONGLONG g_lastPeerPacketMs = 0;

struct OutHitEvent {
    uint32_t seq = 0;
    int16_t damage = 0;
    int repeatsLeft = 0;
};
static std::vector<OutHitEvent> g_outHitQueue;
static uint32_t g_nextOutHitSeq = 1;

struct OutVehPacket {
    bool isGone = false;
    PktVeh veh{};
    PktVehGone gone{};
};
static std::vector<OutVehPacket> g_outVehQueue;
static std::unordered_map<uint32_t, PktVeh> g_inVehLatest;
static std::vector<uint32_t> g_inVehGone;

static PktSW g_swOut{};
static bool g_swDirty = false;
static PktSW g_swIn{};
static bool g_swInValid = false;

static PktOutfit g_outOutfit{};
static bool g_hasOutOutfit = false;
static PktOutfit g_inOutfit{};
static bool g_hasInOutfit = false;

struct OutDropMsg { PktDrop pkt{}; int repeats = 0; };
struct OutPickupMsg { PktPickup pkt{}; int repeats = 0; };
static std::vector<OutDropMsg> g_outDropQueue;
static std::vector<OutPickupMsg> g_outPickupQueue;
static std::vector<PktDrop> g_inDrops;
static std::vector<uint32_t> g_inPickups;

static std::atomic<int> g_incomingHitDamage{0};
static uint32_t g_lastAppliedHitSeq = 0;

// ---- Menu State ----
enum EditField : int {
    EDIT_NONE = 0,
    EDIT_IP   = 2,
    EDIT_PORT = 3,
    EDIT_NAME = 4
};

static std::atomic<bool> g_menuOpen{false};
static std::atomic<int>  g_menuIdx{0};
static std::atomic<int>  g_editField{EDIT_NONE};
static std::mutex g_uiMutex;
static std::string g_editBuf;
static std::string g_statusBanner;
static ULONGLONG g_statusBannerUntil = 0;

static void SetBanner(const std::string& msg, DWORD ms = 3500) {
    std::lock_guard<std::mutex> lk(g_uiMutex);
    g_statusBanner = msg;
    g_statusBannerUntil = GetTickCount64() + ms;
}

static std::string DetectLocalIps() {
    ULONG sz = 16384;
    std::vector<uint8_t> buf(sz);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    ULONG rc = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                    nullptr, addrs, &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.resize(sz);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        rc = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                  nullptr, addrs, &sz);
    }
    if (rc != NO_ERROR) return "127.0.0.1";

    std::vector<std::pair<int, std::string>> found;
    for (auto* a = addrs; a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            if (!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family != AF_INET) continue;
            auto* sin = reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
            char ip[32] = {};
            inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip));
            std::string s(ip);
            if (s.rfind("127.", 0) == 0 || s.rfind("169.254.", 0) == 0) continue;
            int prio = 3;
            if (s.rfind("26.", 0) == 0) prio = 0;
            else if (s.rfind("25.", 0) == 0) prio = 1;
            else if (s.rfind("192.168.", 0) == 0 || s.rfind("10.", 0) == 0) prio = 2;
            found.push_back({prio, s});
        }
    }
    if (found.empty()) return "127.0.0.1";
    std::sort(found.begin(), found.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    std::string out = found[0].second;
    if (found.size() > 1) out += " / " + found[1].second;
    return out;
}

static void InitIniPath() {
    char path[MAX_PATH] = {};
    if (GetModuleFileNameA(g_thisModule, path, MAX_PATH)) {
        char* dot = strrchr(path, '.');
        if (dot) {
            strcpy_s(dot, MAX_PATH - (dot - path), ".ini");
            g_iniPath = path;
        }
    }
}

static void SaveConfig() {
    if (g_iniPath.empty()) return;
    LocalConfig copy;
    {
        std::lock_guard<std::mutex> lk(g_cfgMutex);
        copy = g_cfg;
    }
    FILE* f = nullptr;
    if (fopen_s(&f, g_iniPath.c_str(), "wb") == 0 && f) {
        fprintf(f,
                "nickname=%s\r\nhost_ip=%s\r\nport=%d\r\nsync_time=%d\r\npvp_damage=%d\r\n"
                "sync_world=%d\r\nshared_npcs=%d\r\nauto_online_world=%d\r\ntraffic_mode=%d\r\nstory_saved=%d\r\n"
                "story_x=%.4f\r\nstory_y=%.4f\r\nstory_z=%.4f\r\nstory_h=%.4f\r\n"
                "story_hour=%d\r\nstory_min=%d\r\n",
                copy.nickname, copy.hostIp, copy.port,
                copy.syncTime ? 1 : 0, copy.pvpDamage ? 1 : 0,
                copy.syncWorld ? 1 : 0, copy.sharedNpcs ? 1 : 0,
                copy.autoOnlineWorld ? 1 : 0, copy.trafficMode, copy.storySaved,
                copy.storyX, copy.storyY, copy.storyZ, copy.storyH,
                copy.storyHour, copy.storyMin);
        fclose(f);
    }
}

static void LoadConfig() {
    if (g_iniPath.empty()) return;
    FILE* f = nullptr;
    if (fopen_s(&f, g_iniPath.c_str(), "rb") != 0 || !f) {
        SaveConfig();
        return;
    }
    char line[256] = {};
    std::lock_guard<std::mutex> lk(g_cfgMutex);
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ')) {
            line[--len] = '\0';
        }
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char* k = line;
        const char* v = eq + 1;
        if (strcmp(k, "nickname") == 0 && v[0]) {
            strncpy_s(g_cfg.nickname, v, sizeof(g_cfg.nickname) - 1);
        } else if (strcmp(k, "host_ip") == 0 && v[0]) {
            strncpy_s(g_cfg.hostIp, v, sizeof(g_cfg.hostIp) - 1);
        } else if (strcmp(k, "port") == 0) {
            int p = atoi(v);
            if (p >= 1024 && p <= 65535) g_cfg.port = p;
        } else if (strcmp(k, "sync_time") == 0) {
            g_cfg.syncTime = (atoi(v) != 0);
        } else if (strcmp(k, "pvp_damage") == 0) {
            g_cfg.pvpDamage = (atoi(v) != 0);
        } else if (strcmp(k, "sync_world") == 0) {
            g_cfg.syncWorld = (atoi(v) != 0);
        } else if (strcmp(k, "shared_npcs") == 0) {
            g_cfg.sharedNpcs = (atoi(v) != 0);
        } else if (strcmp(k, "auto_online_world") == 0) {
            g_cfg.autoOnlineWorld = (atoi(v) != 0);
        } else if (strcmp(k, "traffic_mode") == 0) {
            g_cfg.trafficMode = (atoi(v) != 0) ? 1 : 0;
        } else if (strcmp(k, "story_saved") == 0) {
            g_cfg.storySaved = atoi(v);
        } else if (strcmp(k, "story_x") == 0) {
            g_cfg.storyX = static_cast<float>(atof(v));
        } else if (strcmp(k, "story_y") == 0) {
            g_cfg.storyY = static_cast<float>(atof(v));
        } else if (strcmp(k, "story_z") == 0) {
            g_cfg.storyZ = static_cast<float>(atof(v));
        } else if (strcmp(k, "story_h") == 0) {
            g_cfg.storyH = static_cast<float>(atof(v));
        } else if (strcmp(k, "story_hour") == 0) {
            g_cfg.storyHour = atoi(v);
        } else if (strcmp(k, "story_min") == 0) {
            g_cfg.storyMin = atoi(v);
        }
    }
    g_trafficModeUi.store(g_cfg.trafficMode);
    fclose(f);
}

static void PushOutVeh(const OutVehPacket& p) {
    std::lock_guard<std::mutex> lk(g_netMutex);
    if (g_outVehQueue.size() >= 64) {
        g_outVehQueue.erase(g_outVehQueue.begin());
    }
    g_outVehQueue.push_back(p);
}

// ---- Network Worker Thread ----
static DWORD WINAPI NetworkThreadProc(LPVOID) {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        Logf("KozmosCoop v6: WSAStartup failed");
        return 0;
    }

    SOCKET sock = INVALID_SOCKET;
    sockaddr_in peerAddr{};
    bool hasPeerAddr = false;
    ULONGLONG lastSendStateMs = 0;
    ULONGLONG lastSendWorldMs = 0;
    ULONGLONG lastSendSwMs = 0;
    ULONGLONG lastSendOutfitMs = 0;
    ULONGLONG lastHelloMs = 0;
    ULONGLONG lastPingMs = 0;
    ULONGLONG lastVerWarnMs = 0;
    uint32_t outSeq = 1;
    uint32_t outWorldSeq = 1;

    auto closeSock = [&]() {
        if (sock != INVALID_SOCKET) {
            closesocket(sock);
            sock = INVALID_SOCKET;
        }
        hasPeerAddr = false;
        g_peerConnected.store(false);
        g_pingMs.store(0);
        std::lock_guard<std::mutex> lk(g_netMutex);
        g_remotePrev = StateSample{};
        g_remoteCurr = StateSample{};
        g_hasLocalWorld = false;
        g_hasRemoteWorld = false;
        g_remoteWorld = PktWorld{};
        g_remoteLastSeq = -1;
        g_outHitQueue.clear();
        g_outVehQueue.clear();
        g_inVehLatest.clear();
        g_inVehGone.clear();
        g_swOut = PktSW{};
        g_swDirty = false;
        g_swIn = PktSW{};
        g_swInValid = false;
        g_hasInOutfit = false;
        g_outDropQueue.clear();
        g_outPickupQueue.clear();
        g_inDrops.clear();
        g_inPickups.clear();
    };

    while (!g_stopping.load(std::memory_order_relaxed)) {
        int cmd = g_pendingNetCmd.exchange(0);
        if (cmd == 3) {
            if (sock != INVALID_SOCKET && hasPeerAddr) {
                PacketHeader bye{kPktMagic, kPktVersion, PKT_BYE, 0};
                sendto(sock, reinterpret_cast<const char*>(&bye), sizeof(bye), 0,
                       reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
            }
            closeSock();
            g_netMode.store(MODE_IDLE);
            g_wantDisconnect.store(true);
            SetBanner("Baglanti kesildi.");
            Notify("Co-op baglanti kesildi");
        } else if (cmd == 1 || cmd == 2) {
            closeSock();
            LocalConfig cfg;
            {
                std::lock_guard<std::mutex> lk(g_cfgMutex);
                cfg = g_cfg;
            }
            sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (sock != INVALID_SOCKET) {
                u_long nb = 1;
                ioctlsocket(sock, FIONBIO, &nb);
                DWORD dwBytes = 0;
                BOOL bNewBehavior = FALSE;
                WSAIoctl(sock, _WSAIOW(IOC_VENDOR, 12), &bNewBehavior, sizeof(bNewBehavior), nullptr, 0, &dwBytes, nullptr, nullptr);
                int sockBuf = 262144;
                setsockopt(sock, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&sockBuf), sizeof(sockBuf));
                setsockopt(sock, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&sockBuf), sizeof(sockBuf));

                sockaddr_in bindAddr{};
                bindAddr.sin_family = AF_INET;
                bindAddr.sin_addr.s_addr = INADDR_ANY;
                bindAddr.sin_port = htons(cmd == 1 ? static_cast<u_short>(cfg.port) : 0);

                if (bind(sock, reinterpret_cast<const sockaddr*>(&bindAddr), sizeof(bindAddr)) == SOCKET_ERROR) {
                    int err = WSAGetLastError();
                    closeSock();
                    g_netMode.store(MODE_IDLE);
                    char b[96];
                    snprintf(b, sizeof(b), "Port acilamadi (hata %d)", err);
                    SetBanner(b);
                    Notify(b);
                } else if (cmd == 1) {
                    g_netMode.store(MODE_HOST);
                    g_lastPeerPacketMs = GetTickCount64();
                    std::string ipsSnap;
                    {
                        std::lock_guard<std::mutex> lk(g_cfgMutex);
                        ipsSnap = g_localIpsText;
                    }
                    char b[128];
                    snprintf(b, sizeof(b), "Sunucu acik! IP: %s  Port: %d", ipsSnap.c_str(), cfg.port);
                    SetBanner(b, 6000);
                    Notify("Online Sunucu kuruldu! Arkadasin baglanabilir.");
                    Logf("KozmosCoop v6: Hosting UDP port %d (%s)", cfg.port, ipsSnap.c_str());
                    if (cfg.autoOnlineWorld) {
                        g_swAutoEnterOnHost.store(true);
                    }
                } else {
                    sockaddr_in dst{};
                    dst.sin_family = AF_INET;
                    dst.sin_port = htons(static_cast<u_short>(cfg.port));
                    if (inet_pton(AF_INET, cfg.hostIp, &dst.sin_addr) != 1) {
                        closeSock();
                        g_netMode.store(MODE_IDLE);
                        SetBanner("Gecersiz IP adresi!");
                        Notify("Gecersiz IP adresi!");
                    } else {
                        peerAddr = dst;
                        hasPeerAddr = true;
                        g_netMode.store(MODE_CLIENT);
                        g_lastPeerPacketMs = GetTickCount64();
                        lastHelloMs = 0;
                        char b[96];
                        snprintf(b, sizeof(b), "Baglaniliyor: %s:%d ...", cfg.hostIp, cfg.port);
                        SetBanner(b, 4000);
                        Notify("Sunucuya baglaniliyor...");
                        Logf("KozmosCoop v6: Connecting to %s:%d", cfg.hostIp, cfg.port);
                    }
                }
            }
        }

        int mode = g_netMode.load();
        if (sock != INVALID_SOCKET && mode != MODE_IDLE) {
            char rxBuf[2048];
            for (int iter = 0; iter < 40; ++iter) {
                sockaddr_in from{};
                int fromLen = sizeof(from);
                int n = recvfrom(sock, rxBuf, sizeof(rxBuf), 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
                if (n < static_cast<int>(sizeof(PacketHeader))) break;

                auto* hdr = reinterpret_cast<const PacketHeader*>(rxBuf);
                if (hdr->magic != kPktMagic) continue;
                ULONGLONG now = GetTickCount64();
                if (hdr->version != kPktVersion) {
                    if (now - lastVerWarnMs >= 5000) {
                        lastVerWarnMs = now;
                        SetBanner("Surum farkli! Iki taraf da KozmosCoop v6 kurmali!", 4500);
                    }
                    continue;
                }
                g_lastPeerPacketMs = now;

                if (mode == MODE_HOST && (!hasPeerAddr || hdr->type == PKT_HELLO)) {
                    peerAddr = from;
                    hasPeerAddr = true;
                }

                if (hdr->type == PKT_HELLO && n >= static_cast<int>(sizeof(PktHello)) && mode == MODE_HOST) {
                    const auto* p = reinterpret_cast<const PktHello*>(rxBuf);
                    bool newlyJoined = !g_peerConnected.exchange(true);
                    {
                        std::lock_guard<std::mutex> lk(g_netMutex);
                        strncpy_s(g_remoteName, p->nickname, sizeof(g_remoteName) - 1);
                        g_swDirty = true;
                        if (newlyJoined) {
                            g_remoteLastSeq = -1;
                            g_remoteLastWorldSeq = -1;
                        }
                    }
                    PktWelcome w{};
                    w.hdr = {kPktMagic, kPktVersion, PKT_WELCOME, 0};
                    {
                        std::lock_guard<std::mutex> lk(g_cfgMutex);
                        strncpy_s(w.nickname, g_cfg.nickname, sizeof(w.nickname) - 1);
                        w.syncTime = g_cfg.syncTime ? 1 : 0;
                        w.pvpDamage = g_cfg.pvpDamage ? 1 : 0;
                        w.trafficMode = static_cast<uint8_t>(g_cfg.trafficMode);
                    }
                    sendto(sock, reinterpret_cast<const char*>(&w), sizeof(w), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                    if (newlyJoined) {
                        lastSendOutfitMs = 0;
                        char b[96];
                        snprintf(b, sizeof(b), "%s baglandi!", g_remoteName);
                        SetBanner(b);
                        Notify(b);
                        Logf("KozmosCoop v6: Client '%s' joined", g_remoteName);
                    }
                } else if (hdr->type == PKT_WELCOME && n >= static_cast<int>(sizeof(PktWelcome)) && mode == MODE_CLIENT) {
                    const auto* p = reinterpret_cast<const PktWelcome*>(rxBuf);
                    bool newlyConn = !g_peerConnected.exchange(true);
                    {
                        std::lock_guard<std::mutex> lk(g_netMutex);
                        strncpy_s(g_remoteName, p->nickname, sizeof(g_remoteName) - 1);
                        if (newlyConn) {
                            g_remoteLastSeq = -1;
                            g_remoteLastWorldSeq = -1;
                        }
                    }
                    if (newlyConn) {
                        lastSendOutfitMs = 0;
                        char b[96];
                        snprintf(b, sizeof(b), "%s sunucusuna baglandi!", g_remoteName);
                        SetBanner(b);
                        Notify(b);
                        Logf("KozmosCoop v6: Connected to host '%s'", g_remoteName);
                    }
                } else if (hdr->type == PKT_STATE && n >= static_cast<int>(sizeof(PktState))) {
                    const auto* p = reinterpret_cast<const PktState*>(rxBuf);
                    if (!g_peerConnected.exchange(true)) {
                        Notify("Arkadas eslesti!");
                    }
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (static_cast<int>(p->seq) > g_remoteLastSeq || (g_remoteLastSeq - static_cast<int>(p->seq)) > 1000) {
                        g_remoteLastSeq = static_cast<int>(p->seq);
                        g_remotePrev = g_remoteCurr;
                        g_remoteCurr.valid = true;
                        g_remoteCurr.recvMs = now;
                        g_remoteCurr.pkt = *p;
                        if (p->nickname[0]) {
                            strncpy_s(g_remoteName, p->nickname, sizeof(g_remoteName) - 1);
                        }
                    }
                } else if (hdr->type == PKT_WORLD && n >= static_cast<int>(sizeof(PktWorld)) && mode == MODE_CLIENT) {
                    const auto* w = reinterpret_cast<const PktWorld*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (static_cast<int>(w->seq) > g_remoteLastWorldSeq || (g_remoteLastWorldSeq - static_cast<int>(w->seq)) > 1000) {
                        g_remoteLastWorldSeq = static_cast<int>(w->seq);
                        g_remoteWorld = *w;
                        if (g_remoteWorld.vehCount > kMaxWorldVehs) g_remoteWorld.vehCount = kMaxWorldVehs;
                        if (g_remoteWorld.pedCount > kMaxWorldPeds) g_remoteWorld.pedCount = kMaxWorldPeds;
                        g_remoteWorldRecvMs = now;
                        g_hasRemoteWorld = true;
                    }
                } else if (hdr->type == PKT_VEH && n >= static_cast<int>(sizeof(PktVeh))) {
                    const auto* pv = reinterpret_cast<const PktVeh*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    auto it = g_inVehLatest.find(pv->id);
                    if (it == g_inVehLatest.end() || pv->epoch >= it->second.epoch) {
                        g_inVehLatest[pv->id] = *pv;
                    }
                } else if (hdr->type == PKT_VEH_GONE && n >= static_cast<int>(sizeof(PktVehGone))) {
                    const auto* pg = reinterpret_cast<const PktVehGone*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_inVehGone.size() < 64) {
                        g_inVehGone.push_back(pg->id);
                    }
                } else if (hdr->type == PKT_SW && n >= static_cast<int>(sizeof(PktSW)) && mode == MODE_CLIENT) {
                    const auto* sw = reinterpret_cast<const PktSW*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_swIn = *sw;
                    g_swInValid = true;
                } else if (hdr->type == PKT_OUTFIT && n >= static_cast<int>(sizeof(PktOutfit))) {
                    const auto* po = reinterpret_cast<const PktOutfit*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_inOutfit = *po;
                    if (g_inOutfit.count > kMaxOutfitItems) g_inOutfit.count = kMaxOutfitItems;
                    g_hasInOutfit = true;
                } else if (hdr->type == PKT_DROP && n >= static_cast<int>(sizeof(PktDrop))) {
                    const auto* pd = reinterpret_cast<const PktDrop*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_inDrops.size() < 32) g_inDrops.push_back(*pd);
                } else if (hdr->type == PKT_PICKUP && n >= static_cast<int>(sizeof(PktPickup))) {
                    const auto* pp = reinterpret_cast<const PktPickup*>(rxBuf);
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_inPickups.size() < 32) g_inPickups.push_back(pp->dropId);
                } else if (hdr->type == PKT_HIT && n >= static_cast<int>(sizeof(PktHit))) {
                    const auto* p = reinterpret_cast<const PktHit*>(rxBuf);
                    if (p->eventSeq > g_lastAppliedHitSeq && p->damage > 0) {
                        g_lastAppliedHitSeq = p->eventSeq;
                        g_incomingHitDamage.fetch_add(p->damage);
                    }
                } else if (hdr->type == PKT_PING && n >= static_cast<int>(sizeof(PktPing))) {
                    PktPing pong = *reinterpret_cast<const PktPing*>(rxBuf);
                    pong.hdr.type = PKT_PONG;
                    sendto(sock, reinterpret_cast<const char*>(&pong), sizeof(pong), 0,
                           reinterpret_cast<const sockaddr*>(&from), sizeof(from));
                } else if (hdr->type == PKT_PONG && n >= static_cast<int>(sizeof(PktPing))) {
                    const auto* pong = reinterpret_cast<const PktPing*>(rxBuf);
                    int rtt = static_cast<int>(now - pong->sentMs);
                    if (rtt >= 0 && rtt < 5000) g_pingMs.store(rtt);
                } else if (hdr->type == PKT_BYE) {
                    g_peerConnected.store(false);
                    g_wantDisconnect.store(true);
                    if (mode == MODE_HOST) hasPeerAddr = false;
                    {
                        std::lock_guard<std::mutex> lk(g_netMutex);
                        g_remoteLastSeq = -1;
                        g_remoteLastWorldSeq = -1;
                    }
                    SetBanner("Arkadas oyundan cikti.");
                    Notify("Arkadas baglantiyi kesti");
                }
            }

            ULONGLONG now = GetTickCount64();

            if (g_peerConnected.load() && (now - g_lastPeerPacketMs) > 20000) {
                g_peerConnected.store(false);
                g_wantDisconnect.store(true);
                if (mode == MODE_HOST) hasPeerAddr = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_remoteLastSeq = -1;
                    g_remoteLastWorldSeq = -1;
                }
                SetBanner(mode == MODE_HOST ? "Arkadas dusunce sunucu beklemede kaldi." : "Baglanti zaman asimina ugradi (yeniden baglaniliyor...)");
                Notify("Co-op baglanti koptu");
            }

            if (mode == MODE_CLIENT && hasPeerAddr && !g_peerConnected.load() && (now - lastHelloMs) >= 500) {
                lastHelloMs = now;
                PktHello hi{};
                hi.hdr = {kPktMagic, kPktVersion, PKT_HELLO, 0};
                {
                    std::lock_guard<std::mutex> lk(g_cfgMutex);
                    strncpy_s(hi.nickname, g_cfg.nickname, sizeof(hi.nickname) - 1);
                }
                sendto(sock, reinterpret_cast<const char*>(&hi), sizeof(hi), 0,
                       reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
            }

            // Flush outgoing vehicles + drops + pickups every 8 ms
            if (hasPeerAddr && g_peerConnected.load()) {
                std::vector<OutVehPacket> vq;
                std::vector<OutDropMsg> dq;
                std::vector<OutPickupMsg> pq;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (!g_outVehQueue.empty()) vq.swap(g_outVehQueue);
                    for (auto& d : g_outDropQueue) {
                        if (d.repeats > 0) { dq.push_back(d); --d.repeats; }
                    }
                    g_outDropQueue.erase(
                        std::remove_if(g_outDropQueue.begin(), g_outDropQueue.end(),
                                       [](const OutDropMsg& x) { return x.repeats <= 0; }),
                        g_outDropQueue.end());
                    for (auto& p : g_outPickupQueue) {
                        if (p.repeats > 0) { pq.push_back(p); --p.repeats; }
                    }
                    g_outPickupQueue.erase(
                        std::remove_if(g_outPickupQueue.begin(), g_outPickupQueue.end(),
                                       [](const OutPickupMsg& x) { return x.repeats <= 0; }),
                        g_outPickupQueue.end());
                }
                for (auto& item : vq) {
                    if (item.isGone) {
                        item.gone.hdr = {kPktMagic, kPktVersion, PKT_VEH_GONE, 0};
                        sendto(sock, reinterpret_cast<const char*>(&item.gone), sizeof(item.gone), 0,
                               reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                    } else {
                        item.veh.hdr = {kPktMagic, kPktVersion, PKT_VEH, 0};
                        sendto(sock, reinterpret_cast<const char*>(&item.veh), sizeof(item.veh), 0,
                               reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                    }
                }
                for (auto& dm : dq) {
                    dm.pkt.hdr = {kPktMagic, kPktVersion, PKT_DROP, 0};
                    sendto(sock, reinterpret_cast<const char*>(&dm.pkt), sizeof(dm.pkt), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }
                for (auto& pm : pq) {
                    pm.pkt.hdr = {kPktMagic, kPktVersion, PKT_PICKUP, 0};
                    sendto(sock, reinterpret_cast<const char*>(&pm.pkt), sizeof(pm.pkt), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }
            }

            // Send Host Server World packet every 1000 ms (or immediately if dirty)
            if (mode == MODE_HOST && hasPeerAddr && g_peerConnected.load()) {
                PktSW swCopy{};
                bool sendSw = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_swDirty || (now - lastSendSwMs) >= 1000) {
                        g_swDirty = false;
                        lastSendSwMs = now;
                        swCopy = g_swOut;
                        sendSw = true;
                    }
                }
                if (sendSw) {
                    swCopy.hdr = {kPktMagic, kPktVersion, PKT_SW, 0};
                    sendto(sock, reinterpret_cast<const char*>(&swCopy), sizeof(swCopy), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }
            }

            // Send periodic Outfit sync every 4000 ms (or immediately on join)
            if (hasPeerAddr && g_peerConnected.load() && (lastSendOutfitMs == 0 || (now - lastSendOutfitMs) >= 4000)) {
                PktOutfit ofCopy{};
                bool sendOf = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_hasOutOutfit) {
                        ofCopy = g_outOutfit;
                        sendOf = true;
                    }
                }
                if (sendOf) {
                    lastSendOutfitMs = now;
                    ofCopy.hdr = {kPktMagic, kPktVersion, PKT_OUTFIT, 0};
                    sendto(sock, reinterpret_cast<const char*>(&ofCopy), sizeof(ofCopy), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }
            }

            // Send player state at 30 Hz (33 ms)
            if (hasPeerAddr && g_peerConnected.load() && (now - lastSendStateMs) >= 33) {
                lastSendStateMs = now;
                PktState st{};
                bool ready = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_hasLocalOutState) {
                        st = g_localOutState;
                        ready = true;
                    }
                }
                if (ready) {
                    st.hdr = {kPktMagic, kPktVersion, PKT_STATE, 0};
                    st.seq = outSeq++;
                    sendto(sock, reinterpret_cast<const char*>(&st), sizeof(st), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }

                std::lock_guard<std::mutex> lk(g_netMutex);
                for (auto& h : g_outHitQueue) {
                    if (h.repeatsLeft > 0) {
                        PktHit pkt{};
                        pkt.hdr = {kPktMagic, kPktVersion, PKT_HIT, 0};
                        pkt.eventSeq = h.seq;
                        pkt.damage = h.damage;
                        sendto(sock, reinterpret_cast<const char*>(&pkt), sizeof(pkt), 0,
                               reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                        --h.repeatsLeft;
                    }
                }
                g_outHitQueue.erase(
                    std::remove_if(g_outHitQueue.begin(), g_outHitQueue.end(),
                                   [](const OutHitEvent& e) { return e.repeatsLeft <= 0; }),
                    g_outHitQueue.end());
            }

            // Send living traffic + NPCs (Host -> Client at 20 Hz)
            if (mode == MODE_HOST && hasPeerAddr && g_peerConnected.load() && (now - lastSendWorldMs) >= 50) {
                lastSendWorldMs = now;
                PktWorld wd{};
                bool wReady = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    if (g_hasLocalWorld) {
                        wd = g_localWorldOut;
                        wReady = true;
                    }
                }
                if (wReady) {
                    wd.hdr = {kPktMagic, kPktVersion, PKT_WORLD, 0};
                    wd.seq = outWorldSeq++;
                    sendto(sock, reinterpret_cast<const char*>(&wd), sizeof(wd), 0,
                           reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
                }
            }

            // Send Ping every 1s
            if (hasPeerAddr && g_peerConnected.load() && (now - lastPingMs) >= 1000) {
                lastPingMs = now;
                PktPing pg{{kPktMagic, kPktVersion, PKT_PING, 0}, now};
                sendto(sock, reinterpret_cast<const char*>(&pg), sizeof(pg), 0,
                       reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
            }
        }
        Sleep(8);
    }

    if (sock != INVALID_SOCKET && hasPeerAddr) {
        PacketHeader bye{kPktMagic, kPktVersion, PKT_BYE, 0};
        sendto(sock, reinterpret_cast<const char*>(&bye), sizeof(bye), 0,
               reinterpret_cast<const sockaddr*>(&peerAddr), sizeof(peerAddr));
    }
    closeSock();
    WSACleanup();
    return 0;
}

// ---- Keyboard Input & Inline Editor ----
static char MapVkToAscii(DWORD vk, bool shiftHeld, bool ipMode, bool digitsOnly) {
    if (vk >= '0' && vk <= '9') return static_cast<char>(vk);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return static_cast<char>('0' + (vk - VK_NUMPAD0));
    if (digitsOnly) return 0;
    if (vk == VK_OEM_PERIOD || vk == VK_DECIMAL) return '.';
    if (ipMode) return 0;
    if (vk >= 'A' && vk <= 'Z') {
        return shiftHeld ? static_cast<char>(vk) : static_cast<char>(vk + 32);
    }
    if (vk == VK_OEM_MINUS) return shiftHeld ? '_' : '-';
    if (vk == VK_SPACE) return ' ';
    return 0;
}

static void PasteClipboardIntoEditBuf(bool ipMode, bool digitsOnly, size_t maxLen) {
    if (!OpenClipboard(nullptr)) return;
    HANDLE h = GetClipboardData(CF_TEXT);
    if (h) {
        const char* txt = static_cast<const char*>(GlobalLock(h));
        if (txt) {
            std::lock_guard<std::mutex> lk(g_uiMutex);
            g_editBuf.clear();
            for (const char* p = txt; *p && g_editBuf.size() < maxLen; ++p) {
                char c = *p;
                if (c == '\r' || c == '\n' || c == ' ') continue;
                if (digitsOnly && (c < '0' || c > '9')) continue;
                if (ipMode && !((c >= '0' && c <= '9') || c == '.')) continue;
                if (c >= 32 && c < 127) g_editBuf.push_back(c);
            }
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
}

static void CommitInlineEdit() {
    int fld = g_editField.exchange(EDIT_NONE);
    std::string val;
    {
        std::lock_guard<std::mutex> lk(g_uiMutex);
        val = g_editBuf;
    }
    if (val.empty()) return;

    std::lock_guard<std::mutex> lk(g_cfgMutex);
    if (fld == EDIT_IP) {
        strncpy_s(g_cfg.hostIp, val.c_str(), sizeof(g_cfg.hostIp) - 1);
    } else if (fld == EDIT_PORT) {
        int p = atoi(val.c_str());
        if (p >= 1024 && p <= 65535) g_cfg.port = p;
        else SetBanner("Port 1024 - 65535 arasi olmali!");
    } else if (fld == EDIT_NAME) {
        strncpy_s(g_cfg.nickname, val.c_str(), sizeof(g_cfg.nickname) - 1);
    }
    SaveConfig();
}

static void RefreshLocalIps() {
    std::string ips = DetectLocalIps();
    std::lock_guard<std::mutex> lk(g_cfgMutex);
    g_localIpsText = ips;
}

static void ExecuteMenuRow(int row) {
    switch (row) {
    case 0:
        RefreshLocalIps();
        g_pendingNetCmd.store(1);
        break;
    case 1:
        g_pendingNetCmd.store(2);
        break;
    case 2:
    case 3:
    case 4: {
        std::lock_guard<std::mutex> lk1(g_cfgMutex);
        std::lock_guard<std::mutex> lk2(g_uiMutex);
        if (row == 2) g_editBuf = g_cfg.hostIp;
        else if (row == 3) g_editBuf = std::to_string(g_cfg.port);
        else g_editBuf = g_cfg.nickname;
        g_editField.store(row);
        break;
    }
    case 5: { // Dunya Modu: Canli Trafik / Temiz (Host toggle)
        int mode = g_netMode.load();
        if (mode == MODE_CLIENT) {
            SetBanner("Dunya modunu Host secer");
        } else {
            int nextTm = 0;
            {
                std::lock_guard<std::mutex> lk(g_cfgMutex);
                g_cfg.trafficMode = (g_cfg.trafficMode == 0) ? 1 : 0;
                nextTm = g_cfg.trafficMode;
                g_trafficModeUi.store(nextTm);
            }
            SaveConfig();
            if (mode == MODE_HOST) {
                g_swWantToggle.store(true);
            }
        }
        break;
    }
    case 6: { // Hikayeye Don (Kaydedilen Yer)
        bool hasSaved = false;
        {
            std::lock_guard<std::mutex> lk(g_cfgMutex);
            hasSaved = (g_cfg.storySaved != 0);
        }
        if (!hasSaved && !g_swActiveUi.load()) {
            SetBanner("Kaydedilmis hikaye konumu yok!");
        } else {
            g_wantReturnStory.store(true);
            g_menuOpen.store(false);
        }
        break;
    }
    case 7:
        if (!g_peerConnected.load()) {
            SetBanner("Once arkadasinla baglanti kur!");
        } else {
            g_wantTeleport.store(true);
            g_menuOpen.store(false);
        }
        break;
    case 8:
        if (!g_peerConnected.load()) {
            SetBanner("Once arkadasinla baglanti kur!");
        } else {
            g_wantRideFriend.store(true);
            g_menuOpen.store(false);
        }
        break;
    case 9: // Silah / Can Paketi Birak [J]
        if (!g_peerConnected.load()) {
            SetBanner("Once arkadasinla baglanti kur!");
        } else {
            g_wantDropNow.store(true);
            g_menuOpen.store(false);
        }
        break;
    case 10: { // PvP Hasar
        {
            std::lock_guard<std::mutex> lk(g_cfgMutex);
            g_cfg.pvpDamage = !g_cfg.pvpDamage;
        }
        SaveConfig();
        break;
    }
    case 11:
        g_pendingNetCmd.store(3);
        break;
    }
}

static void OnKeyEvent(DWORD key, WORD /*repeats*/, BYTE /*scanCode*/, BOOL /*isExtended*/,
                       BOOL isWithAlt, BOOL wasDownBefore, BOOL isUpNow) {
    if (isUpNow || isWithAlt) return;
    if (!kozmos_bus::isEnabled(kozmos_bus::MOD_COOP) || kozmos_bus::isPanelOpen()) return;

    if (key == VK_F2 && !wasDownBefore) {
        bool open = !g_menuOpen.load();
        if (open) RefreshLocalIps();
        g_menuOpen.store(open);
        if (!open) g_editField.store(EDIT_NONE);
        return;
    }

    if (!g_menuOpen.load()) return;

    int ef = g_editField.load();
    if (ef != EDIT_NONE) {
        if (key == VK_RETURN && !wasDownBefore) { CommitInlineEdit(); return; }
        if (key == VK_ESCAPE && !wasDownBefore) { g_editField.store(EDIT_NONE); return; }
        if (key == VK_BACK) {
            std::lock_guard<std::mutex> lk(g_uiMutex);
            if (!g_editBuf.empty()) g_editBuf.pop_back();
            return;
        }
        bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        if (ctrl && key == 'V' && !wasDownBefore) {
            PasteClipboardIntoEditBuf(ef == EDIT_IP, ef == EDIT_PORT, ef == EDIT_IP ? 24 : (ef == EDIT_PORT ? 5 : 20));
            return;
        }
        char ch = MapVkToAscii(key, shift, ef == EDIT_IP, ef == EDIT_PORT);
        if (ch != 0) {
            std::lock_guard<std::mutex> lk(g_uiMutex);
            size_t cap = (ef == EDIT_PORT) ? 5 : (ef == EDIT_IP ? 24 : 20);
            if (g_editBuf.size() < cap) g_editBuf.push_back(ch);
        }
        return;
    }

    static constexpr int kRowCount = 12;
    if (key == VK_ESCAPE || key == VK_BACK) {
        if (!wasDownBefore) g_menuOpen.store(false);
    } else if (key == VK_UP) {
        int idx = g_menuIdx.load();
        g_menuIdx.store((idx + kRowCount - 1) % kRowCount);
    } else if (key == VK_DOWN) {
        int idx = g_menuIdx.load();
        g_menuIdx.store((idx + 1) % kRowCount);
    } else if ((key == VK_LEFT || key == VK_RIGHT) && !wasDownBefore) {
        int idx = g_menuIdx.load();
        if (idx == 5 || idx == 10) ExecuteMenuRow(idx);
    } else if (key == VK_RETURN && !wasDownBefore) {
        ExecuteMenuRow(g_menuIdx.load());
    }
}

// ---- Math & Entity Helpers (GTA VI 1.0.2.1 headings are RADIANS) ----
static constexpr float kPi    = 3.14159265359f;
static constexpr float kTwoPi = 6.28318530718f;
static int g_rotUnitMode = 0; // 0=unknown(default rad), 1=rad, 2=deg

static float ClampF(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static float AngleDiffRad(float from, float to) {
    float d = std::fmod(to - from, kTwoPi);
    if (d > kPi) d -= kTwoPi;
    if (d < -kPi) d += kTwoPi;
    return d;
}

static float LerpAngleRad(float a, float b, float t) {
    return a + AngleDiffRad(a, b) * t;
}

static float AngleDiffDeg(float from, float to) {
    return std::fmod(to - from + 540.0f, 360.0f) - 180.0f;
}

static float AngleDiffRot(float from, float to) {
    return (g_rotUnitMode == 2) ? AngleDiffDeg(from, to) : AngleDiffRad(from, to);
}

static float DistVec(Vector3 a, Vector3 b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

static float VecLen(Vector3 v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

static float VecLenXY(float dx, float dy) {
    return std::sqrt(dx * dx + dy * dy);
}

static float DotVec(Vector3 a, Vector3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static Vector3 SideBySidePos(Vector3 pos, float headingRad, float lateralDist) {
    return Vector3{pos.x + std::cos(headingRad) * lateralDist, pos.y + std::sin(headingRad) * lateralDist, pos.z + 0.5f, 0.0f};
}

static uint64_t EntityNetId(const Entity& e) {
    return e.a ^ (e.b * 0x9E3779B97F4A7C15ull);
}

static void DeleteEntitySafe(Entity& e) {
    if (!e.valid()) return;
    if (vhInvoke<bool>(nat::DOES_ENTITY_EXIST, e)) {
        vhInvoke<void>(nat::SET_ENTITY_AS_MISSION_ENTITY, e, TRUE, TRUE);
        Entity ref = e;
        vhInvoke<void>(nat::DELETE_ENTITY, reinterpret_cast<uint64_t>(&ref));
    }
    e = Entity{};
}

static void RemoveBlipSafe(int& blip) {
    if (blip == 0) return;
    alignas(16) uint64_t cell[2] = { static_cast<uint64_t>(static_cast<uint32_t>(blip)), 0 };
    vhInvoke<void>(nat::REMOVE_BLIP, reinterpret_cast<uint64_t>(cell));
    blip = 0;
}

static int FindFreePassengerSeat(const Entity& veh, bool canSeatCheck, bool canMaxPass) {
    int maxPass = 3;
    if (canMaxPass) {
        int m = vhInvoke<int>(nat::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS, veh);
        if (m >= 1 && m <= 7) maxPass = m;
    }
    if (canSeatCheck) {
        for (int s = 0; s < maxPass; ++s) {
            if (vhInvoke<BOOL>(nat::IS_VEHICLE_SEAT_FREE, veh, s) != FALSE) {
                return s;
            }
        }
    }
    return 0;
}

static void SeatPedSafe(const Entity& ped, const Entity& veh, int seat, bool canSetPedIntoVeh) {
    if (canSetPedIntoVeh) {
        vhInvoke<void>(nat::SET_PED_INTO_VEHICLE, ped, veh, seat);
    } else {
        vhInvoke<void>(nat::TASK_WARP_PED_INTO_VEHICLE, ped, veh, seat);
    }
}

static uint32_t ReadPaintSlot(const Entity& veh, uint32_t slot, bool canPaint) {
    if (!canPaint || !veh.valid()) return 0;
    uint32_t item = vhInvoke<uint32_t>(nat::VEH_MOD_GET_SLOT, veh, slot);
    if (item == slot) return 0;
    return item;
}

static void ApplyPaintSlot(const Entity& veh, uint32_t slot, uint32_t targetItem, bool canPaint) {
    if (!canPaint || !veh.valid() || targetItem == 0) return;
    uint32_t cur = ReadPaintSlot(veh, slot, true);
    if (cur == targetItem) return;
    if (cur != 0) vhInvoke<void>(nat::VEH_MOD_REMOVE_ITEM, veh, cur);
    vhInvoke<void>(nat::VEH_MOD_FIT_ITEM, veh, targetItem, FALSE);
}

static bool IsReadablePtr(uint64_t p, size_t n) {
    if (p < 0x10000ull || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi{};
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000ull) {
        if (!VirtualQuery(reinterpret_cast<const void*>(q), &mi, sizeof(mi))) return false;
        if (mi.State != MEM_COMMIT) return false;
        if (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
        if (!(mi.Protect & 0xEEu)) return false;
    }
    return true;
}

template <typename FillFn, typename AcceptFn>
static void ScanManagedEntities(FillFn fillFn, AcceptFn acceptFn) {
    alignas(16) uint64_t buf[8] = {};
    fillFn(reinterpret_cast<uint64_t>(buf));
    uint64_t arr = buf[0];
    if (!IsReadablePtr(arr, 0x30)) return;
    const uint64_t* q = reinterpret_cast<const uint64_t*>(arr);
    uint64_t count = q[2];
    if (count == 0 || count > 512) return;
    if (!IsReadablePtr(arr + 0x28, static_cast<size_t>(count) * 16)) return;
    for (uint64_t i = 0; i < count; ++i) {
        Entity e{q[5 + i * 2], q[6 + i * 2]};
        if (e.valid()) acceptFn(e);
    }
}

// ---- Native Capability Flags ----
struct Caps {
    bool coreOk = false;
    bool canShootSync = false;
    bool canClockSync = false;
    bool canClockSec = false;
    bool canWeather = false;
    bool canWeatherState = false;
    bool canClearWeather = false;
    bool canBlip = false;
    bool canVis = false;
    bool canInvinc = false;
    bool canNoColl = false;
    bool canSetIntoV = false;
    bool canSeatCheck = false;
    bool canMaxPass = false;
    bool canPaint = false;
    bool canWorldScan = false;
    bool canDensity = false;
    bool canAmbVehExtra = false;
    bool canAmbientPedDen = false;
    bool canNoRandomCops = false;
    bool canSpeed = false;
    bool canSpeedVec = false;
    bool canFwdVec = false;
    bool canPedMove = false;
    bool canPedJump = false;
    bool canPedDuck = false;
    bool canAimWalk = false;
    bool canClearTasks = false;
    bool canAchieveHead = false;
    bool canDesiredHead = false;
    bool canKeepTask = false;
    bool canPedWalkFlag = false;
    bool canPedRunFlag = false;
    bool canPedSprFlag = false;
    bool canPedJumpFlag = false;
    bool canPedDuckFlag = false;
    bool canPedRagFlag = false;
    bool canInAirFlag = false;
    bool canFreeAimFlag = false;
    bool canWeapon = false;
    bool canGiveCol = false;
    bool canUnarmedHash = false;
    bool canVehSteer = false;
    bool canVehFwdSpeed = false;
    bool canVehHandbrake = false;
    bool canVehLock = false;
    bool canVehHealth = false;
    bool canVehTyres = false;
    bool canExplodeVeh = false;
    bool canFreeze = false;
    bool canReqColl = false;
    bool canMaxWanted = false;
    bool canClearWanted = false;
    bool canDisableWanted = false;
    bool canFadeCheck = false;
    bool canSwitchCheck = false;
    bool canWardrobe = false;
};
static Caps g_caps;

static void InitCaps() {
    auto ex = [](uint64_t id) { return g_nativeExists && g_nativeExists(id); };
    bool core = g_nativeInit && g_nativePush64 && g_nativeCall && g_nativeExists &&
                ex(nat::PLAYER_PED_ID) &&
                ex(nat::GET_ENTITY_COORDS) &&
                ex(nat::SET_ENTITY_COORDS_NO_OFFSET) &&
                ex(nat::GET_ENTITY_HEADING) &&
                ex(nat::GET_ENTITY_MODEL) &&
                ex(nat::DOES_ENTITY_EXIST) &&
                ex(nat::DELETE_ENTITY);
    g_caps.coreOk           = core;
    g_caps.canShootSync     = core && ex(nat::IS_PED_SHOOTING) && ex(nat::SHOOT_SINGLE_BULLET_BETWEEN_COORDS) && ex(nat::GET_GAMEPLAY_CAM_ROT);
    g_caps.canClockSync     = core && ex(nat::GET_CLOCK_HOURS) && ex(nat::GET_CLOCK_MINUTES) && ex(nat::SET_CLOCK_TIME);
    g_caps.canClockSec      = g_caps.canClockSync && ex(nat::GET_CLOCK_SECONDS);
    g_caps.canWeather       = core && ex(nat::GET_PREV_WEATHER_TYPE_HASH_NAME) && ex(nat::SET_WEATHER_TYPE);
    g_caps.canWeatherState  = core && ex(nat::GET_CURR_WEATHER_STATE) && ex(nat::SET_CURR_WEATHER_STATE);
    g_caps.canClearWeather  = ex(nat::CLEAR_WEATHER_TYPE_PERSIST);
    g_caps.canBlip          = core && ex(nat::BLIP_ADD_FOR_COORDS) && ex(nat::SET_BLIP_COORDS) && ex(nat::DOES_BLIP_EXIST) && ex(nat::REMOVE_BLIP);
    g_caps.canVis           = core && ex(nat::IS_ENTITY_VISIBLE) && ex(nat::SET_ENTITY_VISIBLE);
    g_caps.canInvinc        = core && ex(nat::SET_ENTITY_INVINCIBLE);
    g_caps.canNoColl        = core && ex(nat::SET_ENTITY_NO_COLLISION_ENTITY);
    g_caps.canSetIntoV      = core && ex(nat::SET_PED_INTO_VEHICLE);
    g_caps.canSeatCheck     = core && ex(nat::IS_VEHICLE_SEAT_FREE);
    g_caps.canMaxPass       = core && ex(nat::GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS);
    g_caps.canPaint         = core && ex(nat::VEH_MOD_GET_SLOT) && ex(nat::VEH_MOD_FIT_ITEM) && ex(nat::VEH_MOD_REMOVE_ITEM);
    g_caps.canWorldScan     = core && ex(nat::GET_PED_NEARBY_PEDS) && ex(nat::GET_PED_NEARBY_VEHICLES) &&
                              ex(nat::IS_ENTITY_A_PED) && ex(nat::IS_ENTITY_A_VEHICLE) && ex(nat::IS_PED_A_PLAYER);
    g_caps.canDensity       = core && ex(nat::SET_VEHICLE_DENSITY_MULTIPLIER) && ex(nat::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER) &&
                              ex(nat::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER) && ex(nat::SET_PED_DENSITY_MULTIPLIER) &&
                              ex(nat::SET_SCENARIO_PED_DENSITY_MULTIPLIER);
    g_caps.canAmbVehExtra   = core && ex(nat::SET_AMBIENT_VEH_DENSITY_EXTRA_A) && ex(nat::SET_AMBIENT_VEH_DENSITY_EXTRA_B) &&
                              ex(nat::SET_AMBIENT_VEHICLES_ENABLED_A) && ex(nat::SET_AMBIENT_VEHICLES_ENABLED_B);
    g_caps.canAmbientPedDen = core && ex(nat::SET_AMBIENT_PED_DENSITY_MULTIPLIER);
    g_caps.canNoRandomCops  = core && ex(nat::SET_CREATE_RANDOM_COPS);
    g_caps.canSpeed         = core && ex(nat::GET_ENTITY_SPEED);
    g_caps.canSpeedVec      = core && ex(nat::GET_ENTITY_SPEED_VECTOR);
    g_caps.canFwdVec        = core && ex(nat::GET_ENTITY_FORWARD_VECTOR);
    g_caps.canPedMove       = core && ex(nat::TASK_GO_TO_COORD_ANY_MEANS) && ex(nat::TASK_STAND_STILL);
    g_caps.canPedJump       = core && ex(nat::TASK_JUMP);
    g_caps.canPedDuck       = core && ex(nat::TASK_DUCK);
    g_caps.canAimWalk       = core && ex(nat::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD);
    g_caps.canClearTasks    = core && ex(nat::CLEAR_PED_TASKS);
    g_caps.canAchieveHead   = core && ex(nat::TASK_ACHIEVE_HEADING);
    g_caps.canDesiredHead   = core && ex(nat::SET_PED_DESIRED_HEADING);
    g_caps.canKeepTask      = core && ex(nat::SET_PED_KEEP_TASK);
    g_caps.canPedWalkFlag   = core && ex(nat::IS_PED_WALKING);
    g_caps.canPedRunFlag    = core && ex(nat::IS_PED_RUNNING);
    g_caps.canPedSprFlag    = core && ex(nat::IS_PED_SPRINTING);
    g_caps.canPedJumpFlag   = core && ex(nat::IS_PED_JUMPING);
    g_caps.canPedDuckFlag   = core && ex(nat::IS_PED_DUCKING);
    g_caps.canPedRagFlag    = core && ex(nat::IS_PED_RAGDOLL);
    g_caps.canInAirFlag     = core && ex(nat::IS_ENTITY_IN_AIR);
    g_caps.canFreeAimFlag   = core && ex(nat::IS_PLAYER_FREE_AIMING);
    g_caps.canWeapon        = core && ex(nat::GET_CURRENT_PED_WEAPON) && ex(nat::SET_CURRENT_PED_WEAPON) && ex(nat::HAS_PED_GOT_WEAPON);
    g_caps.canGiveCol       = core && ex(nat::GIVE_WEAPON_COLLECTION_TO_PED);
    g_caps.canUnarmedHash   = core && ex(nat::GET_DEFAULT_UNARMED_WEAPON_HASH);
    g_caps.canVehSteer      = core && ex(nat::SET_VEHICLE_STEER_BIAS);
    g_caps.canVehFwdSpeed   = core && ex(nat::SET_VEHICLE_FORWARD_SPEED);
    g_caps.canVehHandbrake  = core && ex(nat::SET_VEHICLE_HANDBRAKE);
    g_caps.canVehLock       = core && ex(nat::SET_VEHICLE_DOORS_LOCKED);
    g_caps.canVehHealth     = core && ex(nat::GET_VEHICLE_ENGINE_HEALTH) && ex(nat::SET_VEHICLE_ENGINE_HEALTH) &&
                              ex(nat::GET_VEHICLE_BODY_HEALTH) && ex(nat::SET_VEHICLE_BODY_HEALTH);
    g_caps.canVehTyres      = core && ex(nat::IS_VEHICLE_TYRE_BURST) && ex(nat::SET_VEHICLE_TYRE_BURST);
    g_caps.canExplodeVeh    = core && ex(nat::EXPLODE_VEHICLE);
    g_caps.canFreeze        = core && ex(nat::FREEZE_ENTITY_POSITION);
    g_caps.canReqColl       = core && ex(nat::REQUEST_COLLISION_AT_COORD);
    g_caps.canMaxWanted     = core && ex(nat::SET_MAX_WANTED_LEVEL);
    g_caps.canClearWanted   = core && ex(nat::CLEAR_PLAYER_WANTED_LEVEL);
    g_caps.canDisableWanted = core && ex(nat::SET_DISABLE_PLAYER_WANTED_LEVEL);
    g_caps.canFadeCheck     = core && ex(nat::IS_SCREEN_FADED_OUT);
    g_caps.canSwitchCheck   = core && ex(nat::IS_PLAYER_SWITCH_IN_PROGRESS);
    g_caps.canWardrobe      = core && ex(nat::INV_GET_ID_FROM_PED) && ex(nat::INV_GET_GUID_FROM_ITEMID) &&
                              ex(nat::INV_GET_ITEM) && ex(nat::INV_GET_ITEM_CHILD) && ex(nat::INV_EQUIP_ITEM_WITH_GUID);
}

// ---- Wardrobe Outfit Helper (RAGE 9 Inventory Tree) ----
struct alignas(16) GuidBuf {
    uint64_t q[4] = {};
};

struct alignas(16) InvRec {
    uint8_t data[128] = {};
    void guid(uint64_t out[2]) const {
        std::memcpy(&out[0], data + 0, 8);
        std::memcpy(&out[1], data + 8, 8);
    }
    uint32_t itemId() const { uint32_t v = 0; std::memcpy(&v, data + 0x10, 4); return v; }
    uint32_t slot() const { uint32_t v = 0; std::memcpy(&v, data + 0x24, 4); return v; }
    bool worn() const { return data[0x28] != 0; }
    uint32_t childCount() const { uint32_t v = 0; std::memcpy(&v, data + 0x38, 4); return v; }
};

struct WardrobeEntry {
    uint32_t itemId = 0;
    uint32_t slot = 0;
    uint64_t guid[2] = {};
    bool worn = false;
};

static int ScanWardrobeTree(const Entity& ped, std::vector<WardrobeEntry>& out) {
    out.clear();
    if (!g_caps.canWardrobe || !ped.valid()) return 0;
    int inv = vhInvoke<int>(nat::INV_GET_ID_FROM_PED, ped);
    if (inv == 0 || inv == -1) return inv; // accept high-bit handles e.g. 0xC0000003

    GuidBuf zeroGuid{};
    GuidBuf charGuid{};
    if (vhInvoke<BOOL>(nat::INV_GET_GUID_FROM_ITEMID, inv,
                       reinterpret_cast<uint64_t>(&zeroGuid), kCharacterItem, static_cast<uint32_t>(0),
                       reinterpret_cast<uint64_t>(&charGuid)) == FALSE) {
        return inv;
    }

    GuidBuf wardGuid{};
    if (vhInvoke<BOOL>(nat::INV_GET_GUID_FROM_ITEMID, inv,
                       reinterpret_cast<uint64_t>(&charGuid), kWardrobeItem, kWardrobeSlot,
                       reinterpret_cast<uint64_t>(&wardGuid)) == FALSE) {
        return inv;
    }

    struct Frame { uint64_t g[2]; int depth; };
    std::vector<Frame> stack;
    stack.push_back({{wardGuid.q[0], wardGuid.q[1]}, 0});
    int visited = 0;

    while (!stack.empty() && visited < 2048) {
        Frame cur = stack.back();
        stack.pop_back();
        ++visited;

        GuidBuf gBuf{};
        gBuf.q[0] = cur.g[0];
        gBuf.q[1] = cur.g[1];
        InvRec rec{};
        if (vhInvoke<BOOL>(nat::INV_GET_ITEM, inv, reinterpret_cast<uint64_t>(&gBuf),
                           reinterpret_cast<uint64_t>(&rec), FALSE) == FALSE) {
            continue;
        }
        uint32_t cc = std::min<uint32_t>(rec.childCount(), 256u);
        if (cur.depth > 0 && cc == 0 && rec.itemId() != 0) {
            WardrobeEntry we{};
            we.itemId = rec.itemId();
            we.slot = rec.slot();
            rec.guid(we.guid);
            we.worn = rec.worn();
            out.push_back(we);
            continue;
        }
        for (uint32_t idx = 0; idx < cc; ++idx) {
            InvRec ch{};
            if (vhInvoke<BOOL>(nat::INV_GET_ITEM_CHILD, inv, reinterpret_cast<uint64_t>(&gBuf),
                               static_cast<int>(idx), reinterpret_cast<uint64_t>(&ch)) == FALSE) {
                continue;
            }
            uint64_t cg[2] = {};
            ch.guid(cg);
            if (cg[0] == 0 && cg[1] == 0) continue;
            if (ch.childCount() > 0 && cur.depth < 5) {
                stack.push_back({{cg[0], cg[1]}, cur.depth + 1});
            } else if (ch.itemId() != 0) {
                WardrobeEntry we{};
                we.itemId = ch.itemId();
                we.slot = ch.slot();
                we.guid[0] = cg[0];
                we.guid[1] = cg[1];
                we.worn = ch.worn();
                out.push_back(we);
            }
        }
    }
    return inv;
}

static bool ApplyWardrobeOutfit(const Entity& targetPed, const PktOutfit& pkt) {
    if (!g_caps.canWardrobe || !targetPed.valid() || pkt.count == 0) return false;
    std::vector<WardrobeEntry> entries;
    int inv = ScanWardrobeTree(targetPed, entries);
    if (inv == 0 || inv == -1 || entries.empty()) return false;

    auto contains = [&](uint32_t id) {
        for (uint8_t i = 0; i < pkt.count && i < kMaxOutfitItems; ++i) {
            if (pkt.items[i] == id) return true;
        }
        return false;
    };

    int matched = 0;
    for (const auto& e : entries) {
        if (contains(e.itemId)) ++matched;
    }
    if (matched == 0) return false;

    bool changed = false;
    for (const auto& e : entries) {
        bool want = contains(e.itemId);
        if (want != e.worn) {
            GuidBuf g{};
            g.q[0] = e.guid[0];
            g.q[1] = e.guid[1];
            vhInvoke<int>(nat::INV_EQUIP_ITEM_WITH_GUID, inv, reinterpret_cast<uint64_t>(&g),
                          want ? TRUE : FALSE, static_cast<uint32_t>(0));
            changed = true;
        }
    }
    return changed;
}

// ---- Shared Vehicle Ownership Table (NetVeh) ----
struct NetVeh {
    uint32_t id = 0;
    bool mine = false;
    uint16_t epoch = 1;
    Entity ent{};
    uint64_t model = 0;

    PktVeh last{};
    ULONGLONG lastRecvMs = 0;
    ULONGLONG graceUntilMs = 0;
    ULONGLONG parkedSinceMs = 0;
    ULONGLONG spawnTryMs = 0;
    bool frozen = false;
    bool explodedApplied = false;
    uint32_t paint1Applied = 0;
    uint32_t paint2Applied = 0;
    uint8_t burstMaskApplied = 0;

    ULONGLONG lastSendMs = 0;
    ULONGLONG lastMovedMs = 0;
    Vector3 prevPos{};
    ULONGLONG prevPosMs = 0;
    uint32_t cachedPaint1 = 0;
    uint32_t cachedPaint2 = 0;
    ULONGLONG lastPaintReadMs = 0;
};

struct SyncedTrafficVeh {
    uint64_t netId = 0;
    uint64_t model = 0;
    uint32_t paintPrimary = 0;
    Entity ent{};
    ULONGLONG lastSeenMs = 0;
    Vector3 targetPos{};
    Vector3 targetVel{};
    Vector3 targetRot{};
    float targetHeading = 0.0f;
    float targetSpeed = 0.0f;
    ULONGLONG lastPktMs = 0;
    ULONGLONG graceUntilMs = 0;
    ULONGLONG parkedSinceMs = 0;
    bool frozen = false;
};

struct SyncedPed {
    uint64_t netId = 0;
    uint64_t model = 0;
    Entity ent{};
    ULONGLONG lastSeenMs = 0;
    Vector3 targetPos{};
    Vector3 targetVel{};
    float targetHeading = 0.0f;
    float targetSpeed = 0.0f;
    ULONGLONG lastTaskMs = 0;
    Vector3 lastGoal{};
    bool moving = false;
};

struct SharedDrop {
    uint32_t dropId = 0;
    uint8_t kind = 1; // 1=weapon, 2=medkit
    uint32_t weaponHash = 0;
    Vector3 pos{};
    char ownerName[24] = {};
    int blip = 0;
};

// ---- File-scope Sync State ----
static std::vector<NetVeh> g_netVehs;
static uint32_t g_nextVehCounter = 1;
static ULONGLONG g_lastVehSpawnMs = 0;

static Entity g_remotePed{};
static uint64_t g_remotePedModel = 0;
static int g_lastRemotePuppetHp = -1;
static int g_remotePuppetMaxHp = 200;
static ULONGLONG g_remotePedSpawnedMs = 0;

static uint32_t g_lastRemoteWeapon = 0;
static uint32_t g_unarmedHash = 0;
static std::unordered_map<uint32_t, uint32_t> g_weaponColCache;
static uint32_t g_wepScanTarget = 0;
static size_t g_wepScanIdx = 0;
static ULONGLONG g_wepScanNextMs = 0;

static uint32_t g_localPickWepTarget = 0;
static size_t g_localPickWepIdx = 0;
static ULONGLONG g_localPickWepNextMs = 0;

static bool g_prevRemoteJumping = false;
static ULONGLONG g_lastRemoteJumpMs = 0;
static bool g_prevRemoteCrouch = false;
static ULONGLONG g_lastDuckTaskMs = 0;
static bool g_pedMovingTaskActive = false;
static ULONGLONG g_lastPedTaskMs = 0;
static Vector3 g_lastPedGoal{};
static float g_lastPedSpeed = 0.0f;
static ULONGLONG g_lastPathFixMs = 0;
static ULONGLONG g_lastPedHeadingMs = 0;
static ULONGLONG g_lastRemoteShotMs = 0;
static ULONGLONG g_lastRemoteSeatTryMs = 0;
static uint32_t g_prevRemoteVehNetId = 0;

static Vector3 g_smoothTagPos{};
static bool g_hasSmoothTagPos = false;
static ULONGLONG g_prevTickMs = 0;

static int g_remoteBlip = 0;
static int g_remoteBlipMode = -1;
static ULONGLONG g_lastSpawnAttemptMs = 0;
static ULONGLONG g_pendingRideUntilMs = 0;

static bool g_swActive = false;
static int  g_activeTrafficMode = 0; // 0 = Canli Trafik + NPC, 1 = Temiz Trafiksiz
static Vector3 g_swSpawn{};
static float g_swHeading = 0.0f;
static uint32_t g_swSeq = 0;
static bool g_prevDead = false;
static ULONGLONG g_respawnAtMs = 0;
static ULONGLONG g_lastSwVehPruneMs = 0;
static ULONGLONG g_lastClientCleanupMs = 0;
static ULONGLONG g_lastCopClearMs = 0;

static bool g_clockSyncedOnce = false;
static ULONGLONG g_lastClockSyncMs = 0;
static uint32_t g_cachedWeatherHash = 0;
static uint32_t g_cachedWeatherNext = 0;
static float    g_cachedWeatherBlend = 0.0f;
static ULONGLONG g_lastLocalWeatherSampleMs = 0;
static uint32_t g_lastAppliedWeather = 0;
static uint32_t g_lastAppliedWeatherNext = 0;
static float    g_lastAppliedWeatherBlend = -1.0f;
static bool g_weatherModified = false;

static ULONGLONG g_lastOutfitSampleMs = 0;
static ULONGLONG g_lastOutfitAppliedMs = 0;
static bool g_outfitPendingApply = false;

static std::vector<SyncedTrafficVeh> g_syncedVehs;
static std::vector<SyncedPed> g_syncedPeds;
static ULONGLONG g_lastWorldScanMs = 0;
static ULONGLONG g_lastAmbientSpawnMs = 0;
static uint32_t g_lastAppliedWorldSeq = 0;

static std::vector<SharedDrop> g_sharedDrops;
static uint32_t g_nextDropCounter = 1;
static bool g_fWasDown = false;
static bool g_jWasDown = false;
static bool g_eWasDown = false;

// ---- Helper Lookups ----
static void TeleportSafe(const Entity& ent, Vector3 pos, float heading) {
    if (!ent.valid() || !g_caps.coreOk || !vhInvoke<bool>(nat::DOES_ENTITY_EXIST, ent)) return;
    if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, ent, TRUE);
    vhInvoke<void>(nat::SET_ENTITY_COORDS, ent, pos, FALSE, FALSE, FALSE, FALSE, -1.0f);
    ULONGLONG t0 = GetTickCount64();
    while (!g_stopping.load(std::memory_order_relaxed) && (GetTickCount64() - t0) < 1200) {
        if (g_caps.canReqColl) vhInvoke<void>(nat::REQUEST_COLLISION_AT_COORD, pos);
        g_scriptWait(0);
    }
    vhInvoke<void>(nat::SET_ENTITY_HEADING, ent, heading);
    if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, ent, FALSE);
    vhInvoke<void>(nat::SET_ENTITY_VELOCITY, ent, Vector3{0.0f, 0.0f, 0.0f, 0.0f});
}

static bool IsEntityInNetVehs(const Entity& e) {
    for (const auto& nv : g_netVehs) if (nv.ent.valid() && nv.ent == e) return true;
    return false;
}

static bool IsEntityInSyncedVehs(const Entity& e) {
    for (const auto& sv : g_syncedVehs) if (sv.ent.valid() && sv.ent == e) return true;
    return false;
}

static bool IsPedInSyncedPeds(const Entity& e) {
    for (const auto& sp : g_syncedPeds) if (sp.ent.valid() && sp.ent == e) return true;
    return false;
}

static NetVeh* FindNetVehById(uint32_t id) {
    if (id == 0) return nullptr;
    for (auto& nv : g_netVehs) if (nv.id == id) return &nv;
    return nullptr;
}

static NetVeh* FindNetVehByEntity(const Entity& e) {
    if (!e.valid()) return nullptr;
    for (auto& nv : g_netVehs) if (nv.ent.valid() && nv.ent == e) return &nv;
    return nullptr;
}

static void DeletePuppetNetVehs() {
    for (auto it = g_netVehs.begin(); it != g_netVehs.end();) {
        if (!it->mine) {
            DeleteEntitySafe(it->ent);
            it = g_netVehs.erase(it);
        } else {
            ++it;
        }
    }
}

static void ClearSyncedWorld() {
    for (auto& sv : g_syncedVehs) DeleteEntitySafe(sv.ent);
    g_syncedVehs.clear();
    for (auto& sp : g_syncedPeds) DeleteEntitySafe(sp.ent);
    g_syncedPeds.clear();
}

static void ClearAllDrops() {
    for (auto& d : g_sharedDrops) RemoveBlipSafe(d.blip);
    g_sharedDrops.clear();
}

static Vector3 GetTrueVelocity(const Entity& ent, const Vector3& fallbackEst) {
    if (g_caps.canSpeedVec && ent.valid()) {
        return vhInvoke<Vector3>(nat::GET_ENTITY_SPEED_VECTOR, ent, FALSE);
    }
    return fallbackEst;
}

static void ApplyClientPopulationSuppression(bool suppress) {
    float mult = suppress ? 0.0f : 1.0f;
    if (g_caps.canDensity) {
        vhInvoke<void>(nat::SET_VEHICLE_DENSITY_MULTIPLIER, mult);
        vhInvoke<void>(nat::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER, mult);
        vhInvoke<void>(nat::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER, mult);
        vhInvoke<void>(nat::SET_PED_DENSITY_MULTIPLIER, mult);
        vhInvoke<void>(nat::SET_SCENARIO_PED_DENSITY_MULTIPLIER, mult);
    }
    if (g_caps.canAmbVehExtra) {
        vhInvoke<void>(nat::SET_AMBIENT_VEH_DENSITY_EXTRA_A, mult);
        vhInvoke<void>(nat::SET_AMBIENT_VEH_DENSITY_EXTRA_B, mult);
        vhInvoke<void>(nat::SET_AMBIENT_VEHICLES_ENABLED_A, suppress ? FALSE : TRUE);
        vhInvoke<void>(nat::SET_AMBIENT_VEHICLES_ENABLED_B, suppress ? FALSE : TRUE);
    }
    if (g_caps.canAmbientPedDen) {
        vhInvoke<void>(nat::SET_AMBIENT_PED_DENSITY_MULTIPLIER, mult);
    }
}

static void PurgeVehiclesHelper(const Entity& myPed, const Entity& myVeh, Vector3 myPos, Vector3 peerPos,
                                float maxDist, bool keepSyncedVehs, bool keepNearEmpty) {
    if (!g_caps.canWorldScan) return;
    std::vector<Entity> toDelVehs;
    std::vector<Entity> toDelDrvs;
    ScanManagedEntities(
        [&](uint64_t buf) { vhInvoke<void>(nat::GET_PED_NEARBY_VEHICLES, myPed, buf); },
        [&](const Entity& e) {
            if (e == myVeh || IsEntityInNetVehs(e)) return;
            if (keepSyncedVehs && IsEntityInSyncedVehs(e)) return;
            if (!vhInvoke<bool>(nat::DOES_ENTITY_EXIST, e)) return;
            if (vhInvoke<BOOL>(nat::IS_ENTITY_A_VEHICLE, e) == FALSE) return;
            Entity drv = vhInvoke<Entity>(nat::GET_PED_IN_VEHICLE_SEAT, e, -1);
            if (drv.valid()) {
                if (drv == myPed || (g_remotePed.valid() && drv == g_remotePed) ||
                    vhInvoke<BOOL>(nat::IS_PED_A_PLAYER, drv) != FALSE) {
                    return;
                }
            }
            Vector3 ep = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, e, FALSE);
            float dMe = DistVec(ep, myPos);
            if (dMe > maxDist) return;
            if (!drv.valid() && keepNearEmpty) {
                float dPeer = DistVec(ep, peerPos);
                if (dMe <= 25.0f || dPeer <= 25.0f) return;
            }
            if (drv.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, drv)) {
                toDelDrvs.push_back(drv);
            }
            toDelVehs.push_back(e);
        });
    for (auto& pd : toDelDrvs) DeleteEntitySafe(pd);
    for (auto& ve : toDelVehs) DeleteEntitySafe(ve);
}

static void PurgePedsHelper(const Entity& myPed, Vector3 myPos, float maxDist, bool keepSyncedPeds) {
    if (!g_caps.canWorldScan) return;
    std::vector<Entity> toDelPeds;
    ScanManagedEntities(
        [&](uint64_t buf) { vhInvoke<void>(nat::GET_PED_NEARBY_PEDS, myPed, buf, -1); },
        [&](const Entity& e) {
            if (e == myPed || (g_remotePed.valid() && e == g_remotePed)) return;
            if (keepSyncedPeds && IsPedInSyncedPeds(e)) return;
            if (!vhInvoke<bool>(nat::DOES_ENTITY_EXIST, e)) return;
            if (vhInvoke<BOOL>(nat::IS_ENTITY_A_PED, e) == FALSE) return;
            if (vhInvoke<BOOL>(nat::IS_PED_A_PLAYER, e) != FALSE) return;
            Vector3 ep = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, e, FALSE);
            if (DistVec(ep, myPos) <= maxDist) toDelPeds.push_back(e);
        });
    for (auto& pe : toDelPeds) DeleteEntitySafe(pe);
}

// ---- HUD & Menu ----
static void DrawMenuAndHud(bool peerConn, float remoteDist, int remoteHp, int remoteMaxHp,
                           bool hasTagPos, Vector3 tagWorldPos, bool drawTag,
                           bool showRidePrompt, const char* dropPrompt) {
    if (!kozmos_bus::isEnabled(kozmos_bus::MOD_COOP)) {
        if (g_menuOpen.load()) { g_menuOpen.store(false); g_editField.store(EDIT_NONE); }
        return;
    }
    if (!g_drawRect || !g_drawText) return;
    EnsureCoopUiTextures();
    const bool hasImg = (g_drawImage != nullptr);

    // 1. Smoothed floating 3D nametag
    if (peerConn && hasTagPos && drawTag) {
        alignas(16) float sxBuf[4] = {}, syBuf[4] = {};
        BOOL onScreen = vhInvoke<BOOL>(nat::GET_SCREEN_COORD_FROM_WORLD_COORD, tagWorldPos,
                                       reinterpret_cast<uint64_t>(sxBuf), reinterpret_cast<uint64_t>(syBuf));
        if (onScreen && sxBuf[0] >= 0.02f && sxBuf[0] <= 0.98f && syBuf[0] >= 0.02f && syBuf[0] <= 0.98f) {
            char nameBuf[48];
            {
                std::lock_guard<std::mutex> lk(g_netMutex);
                snprintf(nameBuf, sizeof(nameBuf), "%s (%.0fm)", g_remoteName, remoteDist);
            }
            float sx = sxBuf[0];
            float sy = syBuf[0];
            float bgW = 0.068f;
            float bgH = 0.029f;
            g_drawRect(sx - bgW * 0.5f, sy - 0.032f, bgW, bgH, 0x0C0E13D8u);
            g_drawText(nameBuf, sx, sy - 0.030f, 0.017f, 0xF2F4F8FFu, 1);

            float hpFrac = (remoteMaxHp > 0)
                ? std::max(0.0f, std::min(1.0f, static_cast<float>(remoteHp) / static_cast<float>(remoteMaxHp)))
                : 1.0f;
            float barW = 0.048f;
            float barH = 0.0045f;
            g_drawRect(sx - barW * 0.5f, sy - 0.008f, barW, barH, 0x1C2029D8u);
            g_drawRect(sx - barW * 0.5f, sy - 0.008f, barW * hpFrac, barH, 0x4AC986FFu);
        }
    }

    // 2. Shared Ground Drops 3D Markers
    for (const auto& d : g_sharedDrops) {
        if (d.blip == 0) continue;
        alignas(16) float sxBuf[4] = {}, syBuf[4] = {};
        Vector3 p{d.pos.x, d.pos.y, d.pos.z + 0.35f, 0.0f};
        BOOL onScreen = vhInvoke<BOOL>(nat::GET_SCREEN_COORD_FROM_WORLD_COORD, p,
                                       reinterpret_cast<uint64_t>(sxBuf), reinterpret_cast<uint64_t>(syBuf));
        if (onScreen && sxBuf[0] >= 0.05f && sxBuf[0] <= 0.95f && syBuf[0] >= 0.05f && syBuf[0] <= 0.95f) {
            const char* lbl = (d.kind == 2) ? "[CAN PAKETI]" : "[SILAH]";
            g_drawRect(sxBuf[0] - 0.038f, syBuf[0] - 0.014f, 0.076f, 0.022f, 0x0D0F14D8u);
            g_drawText(lbl, sxBuf[0], syBuf[0] - 0.011f, 0.014f, 0xDFAA62FFu, 1);
        }
    }

    // 3. Bottom-center natural action prompts ([F] Carona / [E] Esya Al)
    if (dropPrompt && dropPrompt[0]) {
        if (hasImg && g_coopUiTex.toast >= 0) g_drawImage(g_coopUiTex.toast, 0.39f, 0.85f, 0.22f, 0.034f, 0.96f);
        else { g_drawRect(0.39f, 0.85f, 0.22f, 0.032f, 0x0D0F14E8u); g_drawRect(0.39f, 0.85f, 0.0028f, 0.032f, 0xDFAA62FFu); }
        g_drawText(dropPrompt, 0.50f, 0.857f, 0.0156f, 0xF2F4F8FFu, 1);
    } else if (showRidePrompt) {
        if (hasImg && g_coopUiTex.toast >= 0) g_drawImage(g_coopUiTex.toast, 0.38f, 0.85f, 0.24f, 0.034f, 0.96f);
        else { g_drawRect(0.38f, 0.85f, 0.24f, 0.032f, 0x0D0F14E8u); g_drawRect(0.38f, 0.85f, 0.0028f, 0.032f, 0xDFAA62FFu); }
        g_drawText("[F] Arkadasin Arabasina Bin", 0.50f, 0.857f, 0.0156f, 0xF2F4F8FFu, 1);
    }

    // 4. Always-on subtle top-right Co-op badge
    int mode = g_netMode.load();
    if (mode != MODE_IDLE) {
        char hud[128];
        if (peerConn) {
            const char* modeLabel = !g_swActiveUi.load() ? "HIKAYE" :
                (g_trafficModeUi.load() == 0 ? "CANLI DUNYA" : "TEMIZ DUNYA");
            std::lock_guard<std::mutex> lk(g_netMutex);
            snprintf(hud, sizeof(hud), "KOZMOS BETA | %s | %s | %dms", modeLabel, g_remoteName, g_pingMs.load());
        } else {
            snprintf(hud, sizeof(hud), mode == MODE_HOST ? "KOZMOS CO-OP BETA | Sunucu Acik (Bekleniyor)" : "KOZMOS CO-OP BETA | Baglaniliyor...");
        }
        if (hasImg && g_coopUiTex.toast >= 0) {
            g_drawImage(g_coopUiTex.toast, 0.685f, 0.015f, 0.300f, 0.030f, 0.96f);
            if (peerConn) g_drawRect(0.685f, 0.015f, 0.0026f, 0.030f, 0x4AC986FFu);
        } else {
            g_drawRect(0.685f, 0.015f, 0.300f, 0.028f, 0x0D0F14E6u);
            g_drawRect(0.685f, 0.015f, 0.0028f, 0.028f, peerConn ? 0x4AC986FFu : 0xDFAA62FFu);
        }
        g_drawText(hud, 0.695f, 0.021f, 0.0145f, 0xF2F4F8FFu, 0);
    }

    // 5. F2 Menu
    if (!g_menuOpen.load()) return;

    LocalConfig cfg;
    std::string ipsSnap;
    {
        std::lock_guard<std::mutex> lk(g_cfgMutex);
        cfg = g_cfg;
        ipsSnap = g_localIpsText;
    }
    int sel = g_menuIdx.load();
    int ef = g_editField.load();
    std::string editCopy, banner;
    ULONGLONG bannerUntil = 0;
    {
        std::lock_guard<std::mutex> lk(g_uiMutex);
        editCopy = g_editBuf;
        banner = g_statusBanner;
        bannerUntil = g_statusBannerUntil;
    }

    int tm = g_trafficModeUi.load();
    static constexpr int kRowCount = 12;
    const float mx = 0.642f, my = 0.105f, mw = 0.338f, rowH = 0.0325f;
    const float headH = 0.094f;
    const float footH = 0.068f;
    const float totalH = headH + kRowCount * rowH + footH;
    const float bwX = 0.0009f, bwY = 0.0014f;

    if (hasImg && g_coopUiTex.panel >= 0) {
        g_drawImage(g_coopUiTex.panel, mx, my, mw, totalH, 0.97f);
    } else {
        g_drawRect(mx, my, mw, totalH, 0x0C0E13F2u);
        g_drawRect(mx, my, mw, 0.0024f, 0xDFAA62CCu);
    }
    if (hasImg && g_coopUiTex.banner >= 0) {
        g_drawImage(g_coopUiTex.banner, mx + 0.003f, my + 0.003f, mw - 0.006f, headH - 0.005f, 0.95f);
    }
    g_drawRect(mx + 0.005f, my + headH - 0.002f, mw - 0.010f, bwY, 0xFFFFFF16u);
    g_drawText(reinterpret_cast<const char*>(u8"KOZMOS CO-OP \u2022 BETA"), mx + 0.015f, my + 0.013f, 0.0195f, 0xF2F4F8FFu, 0);

    // Tactile F2 keycap badge
    const float f2w = 0.022f, f2h = 0.036f;
    const float f2x = mx + mw - 0.014f - f2w, f2y = my + 0.010f;
    if (hasImg && g_coopUiTex.keycap >= 0) g_drawImage(g_coopUiTex.keycap, f2x, f2y, f2w, f2h, 0.98f);
    else g_drawRect(f2x, f2y, f2w, f2h, 0x1B1F28FFu);
    g_drawText("F2", f2x + f2w * 0.5f, f2y + f2h * 0.5f - 0.0085f, 0.0132f, 0xDFAA62FFu, 1);

    if (hasImg && g_coopUiTex.toast >= 0) {
        g_drawImage(g_coopUiTex.toast, mx + 0.012f, my + 0.041f, mw - 0.024f, 0.022f, 0.92f);
    } else {
        g_drawRect(mx + 0.012f, my + 0.041f, mw - 0.024f, 0.022f, 0x1F1B14E0u);
        g_drawRect(mx + 0.012f, my + 0.041f, 0.0024f, 0.022f, 0xDFAA62FFu);
    }
    g_drawText(reinterpret_cast<const char*>(u8"YAPIM A\u015EAMASINDA (BETA) \u2022 Geli\u015Ftirme s\u00FCr\u00FCyor"), mx + 0.021f, my + 0.044f, 0.0126f, 0xE8C58EFFu, 0);

    char sub[128];
    if (mode == MODE_HOST) {
        snprintf(sub, sizeof(sub), "Senin IP: %s:%d", ipsSnap.c_str(), cfg.port);
    } else if (mode == MODE_CLIENT) {
        snprintf(sub, sizeof(sub), "Hedef: %s:%d (%s)", cfg.hostIp, cfg.port, peerConn ? "Bagli" : "Araniyor");
    } else {
        snprintf(sub, sizeof(sub), "Radmin/Hamachi IP: %s", ipsSnap.c_str());
    }
    g_drawText(sub, mx + 0.015f, my + 0.068f, 0.0136f, 0x9BA3B2FFu, 0);

    char rows[kRowCount][96];
    snprintf(rows[0], sizeof(rows[0]), "Sunucu Kur (Host)");
    snprintf(rows[1], sizeof(rows[1]), "Sunucuya Baglan");
    snprintf(rows[2], sizeof(rows[2]), "Host IP: %s%s", ef == EDIT_IP ? editCopy.c_str() : cfg.hostIp, ef == EDIT_IP ? "_" : "");
    if (ef == EDIT_PORT) snprintf(rows[3], sizeof(rows[3]), "Port: %s_", editCopy.c_str());
    else snprintf(rows[3], sizeof(rows[3]), "Port: %d", cfg.port);
    snprintf(rows[4], sizeof(rows[4]), "Oyuncu Adi: %s%s", ef == EDIT_NAME ? editCopy.c_str() : cfg.nickname, ef == EDIT_NAME ? "_" : "");
    snprintf(rows[5], sizeof(rows[5]), "Dunya Modu: %s", tm == 0 ? "Canli Trafik + NPC" : "Temiz (Trafiksiz)");
    snprintf(rows[6], sizeof(rows[6]), "Hikayeye Don (Kaydedilen Yer)");
    snprintf(rows[7], sizeof(rows[7]), "Arkadasa Isinlan");
    snprintf(rows[8], sizeof(rows[8]), "Arkadasin Arabasina Bin [F]");
    snprintf(rows[9], sizeof(rows[9]), "Silah / Can Paketi Birak [J]");
    snprintf(rows[10], sizeof(rows[10]), "PvP Hasar");
    snprintf(rows[11], sizeof(rows[11]), "Baglantiyi Kes");

    for (int i = 0; i < kRowCount; ++i) {
        float ry = my + headH + i * rowH + 0.002f;
        float rx = mx + 0.010f, rw = mw - 0.020f, rh = rowH - 0.003f;
        bool isSel = (i == sel);
        if (isSel && hasImg && g_coopUiTex.rowSel >= 0) {
            g_drawImage(g_coopUiTex.rowSel, rx, ry, rw, rh, 0.98f);
            if (ef == i) g_drawRect(rx, ry, 0.0028f, rh, 0x4AC986FFu);
        } else if (!isSel && hasImg && g_coopUiTex.rowIdle >= 0) {
            g_drawImage(g_coopUiTex.rowIdle, rx, ry, rw, rh, 0.90f);
        } else if (isSel) {
            g_drawRect(rx, ry, rw, rh, (ef == i) ? 0x1A2E25F0u : 0x1A1E28F2u);
            g_drawRect(rx, ry, 0.0028f, rh, (ef == i) ? 0x4AC986FFu : 0xDFAA62FFu);
        } else {
            g_drawRect(rx, ry, rw, rh, 0x11131AD8u);
        }
        g_drawText(rows[i], rx + 0.012f, ry + 0.0065f, 0.0150f, isSel ? 0xF2F4F8FFu : 0xC8CED9FFu, 0);

        if (i == 10) {
            const float swH = 0.021f, swW = swH * 2.0f * (9.0f / 16.0f);
            const float swX = rx + rw - 0.010f - swW, swY = ry + (rh - swH) * 0.5f;
            const int swTex = cfg.pvpDamage ? g_coopUiTex.swOn : g_coopUiTex.swOff;
            if (hasImg && swTex >= 0) g_drawImage(swTex, swX, swY, swW, swH, 0.98f);
            g_drawText(cfg.pvpDamage ? "ACIK" : "KAPALI", swX - 0.006f, ry + 0.0065f, 0.0122f,
                       cfg.pvpDamage ? 0x6BE0A0FFu : 0x8E96A6FFu, 2);
        }
    }

    float fy = my + headH + kRowCount * rowH + 0.004f;
    g_drawRect(mx + 0.005f, fy, mw - 0.010f, bwY, 0xFFFFFF12u);
    if (!banner.empty() && GetTickCount64() < bannerUntil) {
        g_drawText(banner.c_str(), mx + 0.014f, fy + 0.008f, 0.0146f, 0xE8C58EFFu, 0);
    } else if (ef != EDIT_NONE) {
        g_drawText("Yaz / Ctrl+V Yapistir | Enter: Kaydet | Esc: Iptal", mx + 0.014f, fy + 0.008f, 0.0130f, 0x4AC986FFu, 0);
    } else {
        g_drawText("Yon Tuslari: Sec | Enter: Uygula | F2/Esc: Kapat", mx + 0.014f, fy + 0.008f, 0.0130f, 0x9BA3B2FFu, 0);
    }
    g_drawText("[F] Yolcu Bin | [J] Silah/Can Birak | [E] Yerden Al", mx + 0.014f, fy + 0.032f, 0.0120f, 0x6C7484FFu, 0);

    if (!hasImg || g_coopUiTex.panel < 0) {
        g_drawRect(mx, my + totalH - bwY, mw, bwY, 0x252934FFu);
        g_drawRect(mx, my, bwX, totalH, 0x252934FFu);
        g_drawRect(mx + mw - bwX, my, bwX, totalH, 0x252934FFu);
    }
}

// ---- Server World Management ----
static void SaveStorySnapshot(const Entity& trackEnt) {
    bool alreadySaved = false;
    {
        std::lock_guard<std::mutex> lk(g_cfgMutex);
        alreadySaved = (g_cfg.storySaved != 0);
    }
    if (alreadySaved) return;

    Vector3 pos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, trackEnt, FALSE);
    float head = vhInvoke<float>(nat::GET_ENTITY_HEADING, trackEnt);
    int hr = 12, mn = 0;
    if (g_caps.canClockSync) {
        hr = vhInvoke<int>(nat::GET_CLOCK_HOURS);
        mn = vhInvoke<int>(nat::GET_CLOCK_MINUTES);
    }
    {
        std::lock_guard<std::mutex> lk(g_cfgMutex);
        g_cfg.storySaved = 1;
        g_cfg.storyX = pos.x;
        g_cfg.storyY = pos.y;
        g_cfg.storyZ = pos.z;
        g_cfg.storyH = head;
        g_cfg.storyHour = hr;
        g_cfg.storyMin = mn;
    }
    SaveConfig();
    Logf("KozmosCoop v6: Saved story snapshot (%.1f, %.1f, %.1f h=%.2f, %02d:%02d)", pos.x, pos.y, pos.z, head, hr, mn);
}

static void EnterServerWorldLocal(const Entity& myPed, const Entity& myVeh, Vector3 peerPos, int trafficMode) {
    g_swActive = true;
    g_activeTrafficMode = trafficMode;
    g_swActiveUi.store(true);
    g_trafficModeUi.store(trafficMode);
    g_clockSyncedOnce = false;
    g_lastAppliedWeather = 0;
    g_lastAppliedWeatherNext = 0;
    g_lastAppliedWeatherBlend = -1.0f;
    g_lastWorldScanMs = 0;
    g_lastAppliedWorldSeq = 0;
    g_lastSwVehPruneMs = 0;
    g_lastClientCleanupMs = 0;
    g_lastCopClearMs = 0;
    g_prevDead = vhInvoke<bool>(nat::IS_ENTITY_DEAD, myPed);
    g_respawnAtMs = 0;

    if (trafficMode == 1) {
        if (g_caps.canNoRandomCops) vhInvoke<void>(nat::SET_CREATE_RANDOM_COPS, FALSE);
        if (g_caps.canMaxWanted) vhInvoke<void>(nat::SET_MAX_WANTED_LEVEL, 0);
        if (g_caps.canClearWanted) vhInvoke<void>(nat::CLEAR_PLAYER_WANTED_LEVEL, myPed);
        if (g_caps.canDisableWanted) vhInvoke<void>(nat::SET_DISABLE_PLAYER_WANTED_LEVEL, myPed, TRUE);
    } else {
        if (g_caps.canDisableWanted) vhInvoke<void>(nat::SET_DISABLE_PLAYER_WANTED_LEVEL, myPed, FALSE);
        if (g_caps.canMaxWanted) vhInvoke<void>(nat::SET_MAX_WANTED_LEVEL, 5);
        if (g_caps.canNoRandomCops) vhInvoke<void>(nat::SET_CREATE_RANDOM_COPS, TRUE);
    }

    Vector3 myPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, myPed, FALSE);
    if (trafficMode == 1) {
        ClearSyncedWorld();
        PurgeVehiclesHelper(myPed, myVeh, myPos, peerPos, 150.0f, false, true);
        PurgePedsHelper(myPed, myPos, 150.0f, false);
    } else if (g_netMode.load() == MODE_CLIENT) {
        // Client clears local duplicate solo AI before mirroring Host's living world
        PurgeVehiclesHelper(myPed, myVeh, myPos, peerPos, 140.0f, true, false);
        PurgePedsHelper(myPed, myPos, 140.0f, true);
    } else {
        ApplyClientPopulationSuppression(false);
    }
    Logf("KozmosCoop v6: Entered Online World (mode=%s)", trafficMode == 0 ? "Canli Trafik" : "Temiz");
    Notify(trafficMode == 0 ? "Online Dunya (Canli Trafik + NPC) hazir!" : "Online Dunya (Temiz Mod) hazir!");
}

static void LeaveServerWorld(const Entity& myPed, const Entity& myVeh, bool teleportBack) {
    bool wasSw = g_swActive;
    LocalConfig cfgCopy;
    {
        std::lock_guard<std::mutex> lk(g_cfgMutex);
        cfgCopy = g_cfg;
    }

    ApplyClientPopulationSuppression(false);
    if (g_caps.canNoRandomCops) vhInvoke<void>(nat::SET_CREATE_RANDOM_COPS, TRUE);
    if (g_caps.canDisableWanted) vhInvoke<void>(nat::SET_DISABLE_PLAYER_WANTED_LEVEL, myPed, FALSE);
    if (g_caps.canMaxWanted) vhInvoke<void>(nat::SET_MAX_WANTED_LEVEL, 5);
    if (g_weatherModified && g_caps.canClearWeather) {
        vhInvoke<void>(nat::CLEAR_WEATHER_TYPE_PERSIST);
    }
    g_weatherModified = false;
    g_lastAppliedWeather = 0;
    g_lastAppliedWeatherNext = 0;
    g_lastAppliedWeatherBlend = -1.0f;
    g_clockSyncedOnce = false;

    if (teleportBack && cfgCopy.storySaved != 0) {
        if (g_caps.canClockSync) {
            vhInvoke<void>(nat::SET_CLOCK_TIME, cfgCopy.storyHour, cfgCopy.storyMin, 0, FALSE);
        }
        Entity tpEnt = myPed;
        if (myVeh.valid()) {
            NetVeh* nv = FindNetVehByEntity(myVeh);
            if (!nv || nv->mine) tpEnt = myVeh;
            else vhInvoke<void>(nat::CLEAR_PED_TASKS_IMMEDIATELY, myPed, TRUE, TRUE);
        }
        Vector3 storyPos{cfgCopy.storyX, cfgCopy.storyY, cfgCopy.storyZ, 0.0f};
        TeleportSafe(tpEnt, storyPos, cfgCopy.storyH);
    }

    DeletePuppetNetVehs();
    ClearSyncedWorld();
    ClearAllDrops();

    if (cfgCopy.storySaved != 0) {
        {
            std::lock_guard<std::mutex> lk(g_cfgMutex);
            g_cfg.storySaved = 0;
        }
        SaveConfig();
    }

    g_swActive = false;
    g_swActiveUi.store(false);
    g_respawnAtMs = 0;

    if (g_netMode.load() == MODE_HOST) {
        std::lock_guard<std::mutex> lk(g_netMutex);
        g_swOut.active = 0;
        g_swOut.seq = ++g_swSeq;
        g_swDirty = true;
        g_hasLocalWorld = false;
    }

    if (wasSw) {
        Logf("KozmosCoop v6: Left Online World (restored story spot)");
        Notify("Hikaye dunyasina geri donuldu.");
    }
}

// ---- Radian NetBlender Helper (shared by NetVeh & Mirrored Traffic) ----
static void DriveVehicleNetBlender(const Entity& ent, const Vector3& targetPos, const Vector3& targetVel,
                                   const Vector3& targetRot, float fwdSpeed, float steer, bool brake,
                                   float dtAgeSec, ULONGLONG& graceUntilMs, ULONGLONG nowMs) {
    Vector3 pred{
        targetPos.x + targetVel.x * dtAgeSec,
        targetPos.y + targetVel.y * dtAgeSec,
        targetPos.z + targetVel.z * dtAgeSec,
        0.0f
    };
    Vector3 cur = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, ent, FALSE);
    Vector3 err{pred.x - cur.x, pred.y - cur.y, pred.z - cur.z, 0.0f};
    float errLen = VecLen(err);

    vhInvoke<void>(nat::SET_VEHICLE_ENGINE_ON, ent, TRUE, TRUE, FALSE);

    if (errLen > 5.5f) {
        vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, ent, pred, FALSE, FALSE, FALSE, -1.0f);
        vhInvoke<void>(nat::SET_ENTITY_ROTATION, ent, targetRot, 2, TRUE);
        if (g_caps.canVehFwdSpeed) vhInvoke<void>(nat::SET_VEHICLE_FORWARD_SPEED, ent, fwdSpeed, FALSE);
        graceUntilMs = nowMs + 1000;
        return;
    }

    if (g_caps.canVehSteer) vhInvoke<void>(nat::SET_VEHICLE_STEER_BIAS, ent, ClampF(steer, -1.0f, 1.0f));
    if (g_caps.canVehHandbrake) vhInvoke<void>(nat::SET_VEHICLE_HANDBRAKE, ent, brake ? TRUE : FALSE);

    float kP = (errLen > 2.0f) ? 3.5f : 2.8f;
    Vector3 cmdVel{
        targetVel.x + err.x * kP,
        targetVel.y + err.y * kP,
        (std::fabs(err.z) > 0.45f)
            ? (targetVel.z + ClampF(err.z * 2.0f, -3.5f, 3.5f))
            : targetVel.z,
        0.0f
    };
    float maxH = std::max(18.0f, std::fabs(fwdSpeed) + 14.0f);
    float hLen = VecLenXY(cmdVel.x, cmdVel.y);
    if (hLen > maxH && hLen > 0.01f) {
        float s = maxH / hLen;
        cmdVel.x *= s;
        cmdVel.y *= s;
    }

    bool rotIsRad = (g_rotUnitMode != 2);
    float yawDeadzone = rotIsRad ? 0.015f : 0.85f;
    float softThresh  = rotIsRad ? 0.12f  : 7.0f;
    float flipThresh  = rotIsRad ? 0.40f  : 23.0f;

    Vector3 curR = vhInvoke<Vector3>(nat::GET_ENTITY_ROTATION, ent, 2);
    float dRx = AngleDiffRot(curR.x, targetRot.x);
    float dRy = AngleDiffRot(curR.y, targetRot.y);
    float dRz = AngleDiffRot(curR.z, targetRot.z);
    float nextX = (std::fabs(dRx) > flipThresh) ? (curR.x + dRx * 0.50f) : ((std::fabs(dRx) > softThresh) ? (curR.x + dRx * 0.22f) : curR.x);
    float nextY = (std::fabs(dRy) > flipThresh) ? (curR.y + dRy * 0.50f) : ((std::fabs(dRy) > softThresh) ? (curR.y + dRy * 0.22f) : curR.y);
    float nextZ = (std::fabs(dRz) > yawDeadzone) ? (curR.z + dRz * 0.45f) : curR.z;
    if (std::fabs(dRz) > yawDeadzone || std::fabs(dRx) > softThresh || std::fabs(dRy) > softThresh) {
        vhInvoke<void>(nat::SET_ENTITY_ROTATION, ent, Vector3{nextX, nextY, nextZ, 0.0f}, 2, TRUE);
    }
    vhInvoke<void>(nat::SET_ENTITY_VELOCITY, ent, cmdVel);
}

// ---- Shared Vehicle Ownership System ----
static void ProcessVehicles(const Entity& myPed, const Entity& myVeh, bool inVeh, int8_t mySeat,
                            uint32_t& outMyVehNetId, Vector3 estVel, float vehFwdSpeed, float vehSteer,
                            uint8_t actFlags, ULONGLONG nowMs, int netMode, bool peerConn) {
    outMyVehNetId = 0;
    uint32_t mySide = (netMode == MODE_CLIENT) ? 2u : 1u;

    std::vector<uint32_t> goneIds;
    std::unordered_map<uint32_t, PktVeh> inVehs;
    {
        std::lock_guard<std::mutex> lk(g_netMutex);
        if (!g_inVehGone.empty()) goneIds.swap(g_inVehGone);
        if (!g_inVehLatest.empty()) inVehs.swap(g_inVehLatest);
    }

    for (uint32_t gid : goneIds) {
        for (auto it = g_netVehs.begin(); it != g_netVehs.end();) {
            if (it->id == gid && !it->mine) {
                DeleteEntitySafe(it->ent);
                it = g_netVehs.erase(it);
            } else {
                ++it;
            }
        }
        inVehs.erase(gid);
    }

    for (const auto& kv : inVehs) {
        const PktVeh& pkt = kv.second;
        bool senderIsHost = (netMode == MODE_CLIENT);
        NetVeh* existing = FindNetVehById(pkt.id);
        if (existing) {
            if (existing->mine) {
                if (pkt.epoch > existing->epoch || (pkt.epoch == existing->epoch && senderIsHost)) {
                    existing->mine = false;
                    existing->epoch = pkt.epoch;
                    existing->last = pkt;
                    existing->lastRecvMs = nowMs;
                    existing->frozen = false;
                    existing->parkedSinceMs = 0;
                }
            } else if (pkt.epoch >= existing->epoch) {
                existing->epoch = pkt.epoch;
                existing->last = pkt;
                existing->lastRecvMs = nowMs;
            }
        } else {
            NetVeh nv{};
            nv.id = pkt.id;
            nv.mine = false;
            nv.epoch = pkt.epoch;
            nv.model = pkt.model;
            nv.last = pkt;
            nv.lastRecvMs = nowMs;
            g_netVehs.push_back(nv);
        }
    }

    if (inVeh && myVeh.valid() && peerConn) {
        // Promote stolen mirrored traffic car out of g_syncedVehs so ProcessVehicles owns it cleanly
        g_syncedVehs.erase(
            std::remove_if(g_syncedVehs.begin(), g_syncedVehs.end(),
                           [&](const SyncedTrafficVeh& s) { return s.ent == myVeh; }),
            g_syncedVehs.end());

        NetVeh* curNv = FindNetVehByEntity(myVeh);
        if (!curNv) {
            int mineCount = 0;
            int oldestIdx = -1;
            ULONGLONG oldestMs = ULLONG_MAX;
            for (int i = 0; i < static_cast<int>(g_netVehs.size()); ++i) {
                if (g_netVehs[i].mine) {
                    ++mineCount;
                    if (g_netVehs[i].ent != myVeh && g_netVehs[i].lastMovedMs < oldestMs) {
                        oldestMs = g_netVehs[i].lastMovedMs;
                        oldestIdx = i;
                    }
                }
            }
            if (mineCount >= 10 && oldestIdx >= 0) {
                for (int r = 0; r < 3; ++r) {
                    OutVehPacket op{};
                    op.isGone = true;
                    op.gone.id = g_netVehs[oldestIdx].id;
                    PushOutVeh(op);
                }
                g_netVehs.erase(g_netVehs.begin() + oldestIdx);
            }

            NetVeh nv{};
            nv.id = (mySide << 24) | (g_nextVehCounter++ & 0x00FFFFFFu);
            if (nv.id == 0) nv.id = (mySide << 24) | 1u;
            nv.mine = true;
            nv.epoch = 1;
            nv.ent = myVeh;
            nv.model = vhInvoke<uint64_t>(nat::GET_ENTITY_MODEL, myVeh);
            nv.prevPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, myVeh, FALSE);
            nv.prevPosMs = nowMs;
            nv.lastMovedMs = nowMs;
            g_netVehs.push_back(nv);
            curNv = &g_netVehs.back();
        } else if (!curNv->mine && mySeat == -1) {
            curNv->mine = true;
            curNv->epoch = static_cast<uint16_t>(curNv->last.epoch + 1);
            if (curNv->frozen && g_caps.canFreeze) {
                vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, curNv->ent, FALSE);
            }
            curNv->frozen = false;
            curNv->lastSendMs = 0;
            curNv->lastMovedMs = nowMs;
            curNv->prevPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, myVeh, FALSE);
            curNv->prevPosMs = nowMs;
            Logf("KozmosCoop v6: Claimed vehicle 0x%08X (epoch %u)", curNv->id, curNv->epoch);
        }
        if (curNv) outMyVehNetId = curNv->id;
    }

    if (!peerConn) return;

    Vector3 myPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, (inVeh && myVeh.valid()) ? myVeh : myPed, FALSE);
    static constexpr int kWheelIds[4] = {0, 1, 4, 5};

    for (size_t i = 0; i < g_netVehs.size();) {
        NetVeh& v = g_netVehs[i];
        if (v.mine) {
            if (!v.ent.valid() || !vhInvoke<bool>(nat::DOES_ENTITY_EXIST, v.ent)) {
                for (int r = 0; r < 3; ++r) {
                    OutVehPacket op{};
                    op.isGone = true;
                    op.gone.id = v.id;
                    PushOutVeh(op);
                }
                g_netVehs.erase(g_netVehs.begin() + i);
                continue;
            }

            Vector3 pos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, v.ent, FALSE);
            Vector3 fallbackVel = (v.ent == myVeh) ? estVel : Vector3{};
            if (v.ent != myVeh && v.prevPosMs != 0 && nowMs > v.prevPosMs) {
                float dt = static_cast<float>(nowMs - v.prevPosMs) / 1000.0f;
                if (dt >= 0.002f && dt < 0.6f) {
                    fallbackVel.x = ClampF((pos.x - v.prevPos.x) / dt, -90.0f, 90.0f);
                    fallbackVel.y = ClampF((pos.y - v.prevPos.y) / dt, -90.0f, 90.0f);
                    fallbackVel.z = ClampF((pos.z - v.prevPos.z) / dt, -40.0f, 40.0f);
                }
            }
            v.prevPos = pos;
            v.prevPosMs = nowMs;
            Vector3 vel = GetTrueVelocity(v.ent, fallbackVel);

            Entity drv = vhInvoke<Entity>(nat::GET_PED_IN_VEHICLE_SEAT, v.ent, -1);
            bool drvPresent = drv.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, drv);
            float spd = (v.ent == myVeh) ? std::fabs(vehFwdSpeed) : (g_caps.canSpeed ? vhInvoke<float>(nat::GET_ENTITY_SPEED, v.ent) : VecLen(vel));
            if (spd > 0.3f) v.lastMovedMs = nowMs;

            ULONGLONG interval = (spd > 0.3f || drvPresent || (nowMs - v.lastMovedMs) < 3000) ? 33 : 500;
            if ((nowMs - v.lastSendMs) >= interval) {
                v.lastSendMs = nowMs;
                Vector3 rot = vhInvoke<Vector3>(nat::GET_ENTITY_ROTATION, v.ent, 2);
                float hdg = vhInvoke<float>(nat::GET_ENTITY_HEADING, v.ent);
                float fwdSpd = 0.0f;
                if (v.ent == myVeh) fwdSpd = vehFwdSpeed;
                else if (g_caps.canFwdVec) {
                    Vector3 fwd = vhInvoke<Vector3>(nat::GET_ENTITY_FORWARD_VECTOR, v.ent);
                    fwdSpd = DotVec(vel, fwd);
                } else fwdSpd = spd;

                if (g_caps.canPaint && (v.lastPaintReadMs == 0 || (nowMs - v.lastPaintReadMs) >= 2000)) {
                    v.lastPaintReadMs = nowMs;
                    v.cachedPaint1 = ReadPaintSlot(v.ent, kPaintSlotPrimary, true);
                    v.cachedPaint2 = ReadPaintSlot(v.ent, kPaintSlotSecondary, true);
                }

                uint8_t flags = drvPresent ? 1 : 0;
                if (v.ent == myVeh && mySeat == -1 && (actFlags & ACT_BRAKE) != 0) flags |= 2;
                if (vhInvoke<bool>(nat::IS_ENTITY_DEAD, v.ent)) flags |= 4;

                uint8_t burstMask = 0;
                if (g_caps.canVehTyres) {
                    for (int w = 0; w < 4; ++w) {
                        if (vhInvoke<BOOL>(nat::IS_VEHICLE_TYRE_BURST, v.ent, kWheelIds[w], FALSE) != FALSE) {
                            burstMask |= static_cast<uint8_t>(1u << w);
                        }
                    }
                }

                OutVehPacket op{};
                op.isGone = false;
                op.veh.id = v.id;
                op.veh.epoch = v.epoch;
                op.veh.flags = flags;
                op.veh.model = v.model;
                op.veh.pos[0] = pos.x; op.veh.pos[1] = pos.y; op.veh.pos[2] = pos.z;
                op.veh.rot[0] = rot.x; op.veh.rot[1] = rot.y; op.veh.rot[2] = rot.z;
                op.veh.vel[0] = vel.x; op.veh.vel[1] = vel.y; op.veh.vel[2] = vel.z;
                op.veh.fwdSpeed = fwdSpd;
                op.veh.steer = (v.ent == myVeh && mySeat == -1) ? vehSteer : 0.0f;
                op.veh.paint1 = v.cachedPaint1;
                op.veh.paint2 = v.cachedPaint2;
                op.veh.heading = hdg;
                op.veh.engineHealth = g_caps.canVehHealth ? vhInvoke<float>(nat::GET_VEHICLE_ENGINE_HEALTH, v.ent) : 1000.0f;
                op.veh.bodyHealth   = g_caps.canVehHealth ? vhInvoke<float>(nat::GET_VEHICLE_BODY_HEALTH, v.ent) : 1000.0f;
                op.veh.tyreBurstMask = burstMask;
                PushOutVeh(op);
            }
            ++i;
            continue;
        }

        // Puppet side
        if ((nowMs - v.lastRecvMs) > 15000) {
            DeleteEntitySafe(v.ent);
            g_netVehs.erase(g_netVehs.begin() + i);
            continue;
        }

        if (!v.ent.valid() || !vhInvoke<bool>(nat::DOES_ENTITY_EXIST, v.ent)) {
            v.ent = Entity{};
            if (v.last.model != 0 && g_spawnVehicle && (nowMs - g_lastVehSpawnMs) >= 350 && (nowMs - v.spawnTryMs) >= 500) {
                g_lastVehSpawnMs = nowMs;
                v.spawnTryMs = nowMs;
                Vector3 spPos{v.last.pos[0], v.last.pos[1], v.last.pos[2] + 0.35f, 0.0f};
                Vector3 spRot{v.last.rot[0], v.last.rot[1], v.last.rot[2], 0.0f};
                Entity sv{};
                if (g_spawnVehicle(v.last.model, spPos, v.last.heading, &sv) && sv.valid()) {
                    v.ent = sv;
                    v.frozen = false;
                    v.explodedApplied = false;
                    v.paint1Applied = 0;
                    v.paint2Applied = 0;
                    v.burstMaskApplied = 0;
                    v.graceUntilMs = nowMs + 1500;
                    vhInvoke<void>(nat::SET_ENTITY_AS_MISSION_ENTITY, sv, TRUE, TRUE);
                    if (g_caps.canVis) vhInvoke<void>(nat::SET_ENTITY_VISIBLE, sv, TRUE);
                    if (g_caps.canVehLock) vhInvoke<void>(nat::SET_VEHICLE_DOORS_LOCKED, sv, 1);
                    vhInvoke<void>(nat::SET_ENTITY_ROTATION, sv, spRot, 2, TRUE);
                    vhInvoke<void>(nat::SET_VEHICLE_ENGINE_ON, sv, TRUE, TRUE, FALSE);
                    if (g_caps.canPaint) {
                        if (v.last.paint1 != 0) { ApplyPaintSlot(sv, kPaintSlotPrimary, v.last.paint1, true); v.paint1Applied = v.last.paint1; }
                        if (v.last.paint2 != 0) { ApplyPaintSlot(sv, kPaintSlotSecondary, v.last.paint2, true); v.paint2Applied = v.last.paint2; }
                    }
                    Logf("KozmosCoop v6: Spawned shared vehicle 0x%08X", v.id);
                }
            }
            ++i;
            continue;
        }

        if (g_caps.canVis && vhInvoke<BOOL>(nat::IS_ENTITY_VISIBLE, v.ent) == FALSE) {
            vhInvoke<void>(nat::SET_ENTITY_VISIBLE, v.ent, TRUE);
        }
        if (g_caps.canPaint) {
            if (v.last.paint1 != 0 && v.last.paint1 != v.paint1Applied) {
                ApplyPaintSlot(v.ent, kPaintSlotPrimary, v.last.paint1, true);
                v.paint1Applied = v.last.paint1;
            }
            if (v.last.paint2 != 0 && v.last.paint2 != v.paint2Applied) {
                ApplyPaintSlot(v.ent, kPaintSlotSecondary, v.last.paint2, true);
                v.paint2Applied = v.last.paint2;
            }
        }

        // Apply crash/damage/tyre/explosion state
        if ((v.last.flags & 4) != 0 && !v.explodedApplied && g_caps.canExplodeVeh) {
            v.explodedApplied = true;
            vhInvoke<void>(nat::EXPLODE_VEHICLE, v.ent, TRUE, FALSE, Entity{});
        } else if (g_caps.canVehHealth && !vhInvoke<bool>(nat::IS_ENTITY_DEAD, v.ent)) {
            float curEng = vhInvoke<float>(nat::GET_VEHICLE_ENGINE_HEALTH, v.ent);
            float curBody = vhInvoke<float>(nat::GET_VEHICLE_BODY_HEALTH, v.ent);
            if (std::fabs(curEng - v.last.engineHealth) > 35.0f) {
                vhInvoke<void>(nat::SET_VEHICLE_ENGINE_HEALTH, v.ent, v.last.engineHealth);
            }
            if (std::fabs(curBody - v.last.bodyHealth) > 35.0f) {
                vhInvoke<void>(nat::SET_VEHICLE_BODY_HEALTH, v.ent, v.last.bodyHealth);
            }
        }
        if (g_caps.canVehTyres && v.last.tyreBurstMask != v.burstMaskApplied) {
            for (int w = 0; w < 4; ++w) {
                uint8_t bit = static_cast<uint8_t>(1u << w);
                if ((v.last.tyreBurstMask & bit) != 0 && (v.burstMaskApplied & bit) == 0) {
                    vhInvoke<void>(nat::SET_VEHICLE_TYRE_BURST, v.ent, kWheelIds[w], TRUE, 1000.0f);
                }
            }
            v.burstMaskApplied = v.last.tyreBurstMask;
        }

        float age = ClampF(static_cast<float>(nowMs - v.lastRecvMs) / 1000.0f, 0.0f, 0.15f);
        Vector3 tPos{v.last.pos[0], v.last.pos[1], v.last.pos[2], 0.0f};
        Vector3 tVel{v.last.vel[0], v.last.vel[1], v.last.vel[2], 0.0f};
        Vector3 tRot{v.last.rot[0], v.last.rot[1], v.last.rot[2], 0.0f};
        Vector3 cur = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, v.ent, FALSE);

        if (nowMs < v.graceUntilMs && g_caps.canNoColl) {
            Entity collEnt = (inVeh && myVeh.valid()) ? myVeh : myPed;
            if (collEnt.valid() && collEnt != v.ent && DistVec(myPos, cur) < 12.0f) {
                vhInvoke<void>(nat::SET_ENTITY_NO_COLLISION_ENTITY, collEnt, v.ent, TRUE);
                vhInvoke<void>(nat::SET_ENTITY_NO_COLLISION_ENTITY, v.ent, collEnt, TRUE);
            }
        }

        bool drvPresent = (v.last.flags & 1) != 0;
        bool isStill = (!drvPresent && std::fabs(v.last.fwdSpeed) < 0.3f);
        if (isStill) {
            if (v.parkedSinceMs == 0) v.parkedSinceMs = nowMs;
        } else {
            v.parkedSinceMs = 0;
        }

        if (isStill && v.parkedSinceMs != 0 && (nowMs - v.parkedSinceMs) >= 1000) {
            if (!v.frozen) {
                if (DistVec(cur, tPos) > 0.25f) {
                    vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, v.ent, tPos, FALSE, FALSE, FALSE, -1.0f);
                }
                vhInvoke<void>(nat::SET_ENTITY_ROTATION, v.ent, tRot, 2, TRUE);
                vhInvoke<void>(nat::SET_ENTITY_VELOCITY, v.ent, Vector3{0.0f, 0.0f, 0.0f, 0.0f});
                if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, v.ent, TRUE);
                v.frozen = true;
            }
        } else {
            if (v.frozen) {
                if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, v.ent, FALSE);
                v.frozen = false;
            }
            DriveVehicleNetBlender(v.ent, tPos, tVel, tRot, v.last.fwdSpeed, v.last.steer,
                                   (v.last.flags & 2) != 0, age, v.graceUntilMs, nowMs);
        }
        ++i;
    }
}

// ---- Step Weapon Collection Scanner for Puppet (PeagaG Port) ----
static void StepPedWeaponCollection(const Entity& ped, uint32_t desiredWeapon,
                                    uint32_t& appliedWep, uint32_t& scanTarget, size_t& scanIdx, ULONGLONG& nextScanMs,
                                    ULONGLONG nowMs) {
    if (!g_caps.canWeapon || !ped.valid()) return;
    if (g_unarmedHash == 0 && g_caps.canUnarmedHash) {
        g_unarmedHash = vhInvoke<uint32_t>(nat::GET_DEFAULT_UNARMED_WEAPON_HASH, ped);
    }
    uint32_t target = (desiredWeapon != 0) ? desiredWeapon : g_unarmedHash;
    if (target == 0) return;
    if (target == appliedWep && scanTarget == 0) return;

    if (target == g_unarmedHash || vhInvoke<BOOL>(nat::HAS_PED_GOT_WEAPON, ped, target, 0, FALSE) != FALSE) {
        vhInvoke<void>(nat::SET_CURRENT_PED_WEAPON, ped, target, TRUE, 0, FALSE, FALSE, 0);
        if (scanTarget == target && scanIdx > 0 && scanIdx <= 28) {
            g_weaponColCache[target] = kWeaponCollections[scanIdx - 1];
        }
        scanTarget = 0;
        scanIdx = 0;
        appliedWep = target;
        return;
    }

    if (!g_caps.canGiveCol) {
        vhInvoke<void>(nat::SET_CURRENT_PED_WEAPON, ped, target, TRUE, 0, FALSE, FALSE, 0);
        appliedWep = target;
        return;
    }

    if (scanTarget != target) {
        scanTarget = target;
        auto it = g_weaponColCache.find(target);
        if (it != g_weaponColCache.end()) {
            vhInvoke<void>(nat::GIVE_WEAPON_COLLECTION_TO_PED, ped, it->second, kLoadoutType);
            nextScanMs = nowMs + 500;
            return;
        }
        scanIdx = 0;
        nextScanMs = 0;
    }
    if (nowMs < nextScanMs) return;
    if (scanIdx >= 28) {
        scanTarget = 0;
        appliedWep = target;
        return;
    }
    vhInvoke<void>(nat::GIVE_WEAPON_COLLECTION_TO_PED, ped, kWeaponCollections[scanIdx++], kLoadoutType);
    nextScanMs = nowMs + 600;
}

// ---- Remote Player Ped Update (PeagaG v1.4.10 Locomotion + Crouch + Seat Fix) ----
static Vector3 UpdateRemotePed(const Entity& myPed, const StateSample& currS, Vector3 interpPos, Vector3 currVel,
                               float interpHead, ULONGLONG nowMs, bool wantPvp, float remoteDist, bool& outPedOk) {
    outPedOk = false;
    Vector3 rawAnchor = interpPos;
    rawAnchor.z += (currS.pkt.inVehicle ? 1.45f : 1.05f);

    if (remoteDist >= 400.0f) {
        DeleteEntitySafe(g_remotePed);
        g_remotePedModel = 0;
        g_prevRemoteVehNetId = 0;
        g_pedMovingTaskActive = false;
        return rawAnchor;
    }

    bool pedValid = g_remotePed.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, g_remotePed);
    if ((!pedValid || (currS.pkt.pedModel != 0 && currS.pkt.pedModel != g_remotePedModel)) &&
        currS.pkt.pedModel != 0 && (nowMs - g_lastSpawnAttemptMs) >= 1200) {
        g_lastSpawnAttemptMs = nowMs;
        DeleteEntitySafe(g_remotePed);
        Vector3 pedSpawnPos = SideBySidePos(interpPos, interpHead, 2.0f);
        Entity spawned{};
        if (g_spawnPed && g_spawnPed(currS.pkt.pedModel, pedSpawnPos, interpHead, &spawned) && spawned.valid()) {
            g_remotePed = spawned;
            g_remotePedModel = currS.pkt.pedModel;
            if (g_caps.canVis) vhInvoke<void>(nat::SET_ENTITY_VISIBLE, g_remotePed, TRUE);
            vhInvoke<void>(nat::SET_ENTITY_AS_MISSION_ENTITY, g_remotePed, TRUE, TRUE);
            vhInvoke<void>(nat::SET_BLOCKING_OF_NON_TEMP_EVENTS, g_remotePed, TRUE);
            vhInvoke<void>(nat::SET_PED_CAN_RAGDOLL, g_remotePed, FALSE);
            if (g_caps.canKeepTask) vhInvoke<void>(nat::SET_PED_KEEP_TASK, g_remotePed, TRUE);
            vhInvoke<void>(nat::CLEAR_PED_TASKS_IMMEDIATELY, g_remotePed, TRUE, TRUE);
            g_lastRemoteWeapon = 0;
            g_wepScanTarget = 0;
            g_wepScanIdx = 0;
            g_prevRemoteJumping = false;
            g_prevRemoteCrouch = false;
            g_pedMovingTaskActive = false;
            g_lastPedTaskMs = 0;
            g_lastPathFixMs = nowMs;
            if (g_caps.canInvinc) vhInvoke<void>(nat::SET_ENTITY_INVINCIBLE, g_remotePed, wantPvp ? FALSE : TRUE);
            int maxH = vhInvoke<int>(nat::GET_ENTITY_MAX_HEALTH, g_remotePed, FALSE);
            g_remotePuppetMaxHp = (maxH > 50) ? maxH : 200;
            g_remotePedSpawnedMs = nowMs;
            g_lastRemotePuppetHp = vhInvoke<int>(nat::GET_ENTITY_HEALTH, g_remotePed);
            if (g_lastRemotePuppetHp <= 0) g_lastRemotePuppetHp = g_remotePuppetMaxHp;
            g_outfitPendingApply = true;
            Logf("KozmosCoop v6: Spawned remote ped 0x%016llX (hp=%d/%d)",
                 (unsigned long long)g_remotePedModel, g_lastRemotePuppetHp, g_remotePuppetMaxHp);
        }
    }

    bool pedOk = g_remotePed.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, g_remotePed);
    outPedOk = pedOk;
    if (!pedOk) return rawAnchor;

    if (g_caps.canVis && vhInvoke<BOOL>(nat::IS_ENTITY_VISIBLE, g_remotePed) == FALSE) {
        vhInvoke<void>(nat::SET_ENTITY_VISIBLE, g_remotePed, TRUE);
    }
    if (g_caps.canInvinc) {
        vhInvoke<void>(nat::SET_ENTITY_INVINCIBLE, g_remotePed, wantPvp ? FALSE : TRUE);
    }

    // Apply friend's wardrobe outfit when available
    if (g_outfitPendingApply || (nowMs - g_lastOutfitAppliedMs) >= 5000) {
        PktOutfit ofCopy{};
        bool hasOf = false;
        {
            std::lock_guard<std::mutex> lk(g_netMutex);
            if (g_hasInOutfit) { ofCopy = g_inOutfit; hasOf = true; }
        }
        if (hasOf) {
            g_outfitPendingApply = false;
            g_lastOutfitAppliedMs = nowMs;
            ApplyWardrobeOutfit(g_remotePed, ofCopy);
        }
    }

    uint32_t curVehId = currS.pkt.vehNetId;
    if (g_prevRemoteVehNetId != 0 && curVehId == 0) {
        vhInvoke<void>(nat::CLEAR_PED_TASKS_IMMEDIATELY, g_remotePed, TRUE, TRUE);
        g_pedMovingTaskActive = false;
        g_lastPedTaskMs = 0;
        g_lastRemoteWeapon = 0;
    }
    g_prevRemoteVehNetId = curVehId;

    // Seated inside shared NetVeh (unlock doors, clear stray AI occupant, enforce visibility)
    if (curVehId != 0) {
        NetVeh* nv = FindNetVehById(curVehId);
        if (nv && nv->ent.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, nv->ent)) {
            if (g_caps.canVehLock) vhInvoke<void>(nat::SET_VEHICLE_DOORS_LOCKED, nv->ent, 1);
            int seat = static_cast<int>(currS.pkt.seatIdx);
            Entity occ = vhInvoke<Entity>(nat::GET_PED_IN_VEHICLE_SEAT, nv->ent, seat);
            if (occ == myPed) {
                seat = FindFreePassengerSeat(nv->ent, g_caps.canSeatCheck, g_caps.canMaxPass);
                occ = vhInvoke<Entity>(nat::GET_PED_IN_VEHICLE_SEAT, nv->ent, seat);
            } else if (occ.valid() && occ != g_remotePed && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, occ) &&
                       vhInvoke<BOOL>(nat::IS_PED_A_PLAYER, occ) == FALSE) {
                DeleteEntitySafe(occ);
            }
            if (occ != g_remotePed && (nowMs - g_lastRemoteSeatTryMs) >= 450) {
                g_lastRemoteSeatTryMs = nowMs;
                SeatPedSafe(g_remotePed, nv->ent, seat, g_caps.canSetIntoV);
            }
            if (g_caps.canVis && vhInvoke<BOOL>(nat::IS_ENTITY_VISIBLE, g_remotePed) == FALSE) {
                vhInvoke<void>(nat::SET_ENTITY_VISIBLE, g_remotePed, TRUE);
            }
            rawAnchor = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, nv->ent, FALSE);
            rawAnchor.z += 1.45f;
        }
        return rawAnchor;
    }

    // On-foot locomotion (PeagaG v1.4.10: TASK_GO_TO_COORD_ANY_MEANS + TASK_STAND_STILL + zero running warp!)
    if (remoteDist < 1.6f && g_caps.canNoColl) {
        vhInvoke<void>(nat::SET_ENTITY_NO_COLLISION_ENTITY, myPed, g_remotePed, TRUE);
    }

    StepPedWeaponCollection(g_remotePed, currS.pkt.weaponHash, g_lastRemoteWeapon,
                            g_wepScanTarget, g_wepScanIdx, g_wepScanNextMs, nowMs);

    bool remoteJumpNow = (currS.pkt.actionFlags & ACT_JUMP) != 0;
    if (remoteJumpNow && !g_prevRemoteJumping && g_caps.canPedJump && (nowMs - g_lastRemoteJumpMs) >= 450) {
        g_lastRemoteJumpMs = nowMs;
        vhInvoke<void>(nat::TASK_JUMP, g_remotePed, FALSE);
        g_pedMovingTaskActive = false;
    }
    g_prevRemoteJumping = remoteJumpNow;

    Vector3 curPPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, g_remotePed, FALSE);
    float err3D = DistVec(curPPos, interpPos);
    float speedXY = VecLenXY(currVel.x, currVel.y);
    float curH = vhInvoke<float>(nat::GET_ENTITY_HEADING, g_remotePed);
    float dh = std::fabs(AngleDiffRad(curH, interpHead));

    // Rare path corrections (NEVER pull every frame while running!)
    if (err3D > 10.0f) {
        vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, g_remotePed, interpPos, FALSE, FALSE, FALSE, -1.0f);
        vhInvoke<void>(nat::SET_ENTITY_HEADING, g_remotePed, interpHead);
        g_lastPedTaskMs = 0;
        g_pedMovingTaskActive = false;
        curPPos = interpPos;
    } else if (speedXY <= 0.35f && (err3D > 0.20f || dh > 0.45f) && err3D <= 0.60f) {
        vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, g_remotePed, interpPos, FALSE, FALSE, FALSE, -1.0f);
        vhInvoke<void>(nat::SET_ENTITY_HEADING, g_remotePed, interpHead);
        curPPos = interpPos;
    } else if (speedXY > 0.35f && err3D > 6.0f && (nowMs - g_lastPathFixMs) >= 1500) {
        g_lastPathFixMs = nowMs;
        vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, g_remotePed, interpPos, FALSE, FALSE, FALSE, -1.0f);
        vhInvoke<void>(nat::SET_ENTITY_VELOCITY, g_remotePed, currVel);
        curPPos = interpPos;
    }

    if (err3D <= 10.0f) {
        bool moving = (speedXY > 0.35f || err3D > 0.60f);
        float runSpd = 1.2f;
        if ((currS.pkt.actionFlags & ACT_SPRINT) != 0 || currS.pkt.moveSpeed >= 4.2f || err3D > 5.0f) runSpd = 3.0f;
        else if ((currS.pkt.actionFlags & ACT_RUN) != 0 || currS.pkt.moveSpeed >= 1.9f || err3D > 2.2f) runSpd = 2.1f;

        bool wantCrouch = ((currS.pkt.extraFlags & XACT_CROUCH) != 0) && !moving && ((currS.pkt.actionFlags & ACT_AIM) == 0);
        if (wantCrouch && g_caps.canPedDuck) {
            if (!g_prevRemoteCrouch || (nowMs - g_lastDuckTaskMs) >= 1500) {
                g_lastDuckTaskMs = nowMs;
                vhInvoke<void>(nat::TASK_DUCK, g_remotePed, -1);
            }
            g_pedMovingTaskActive = false;
            g_prevRemoteCrouch = true;
        } else {
            if (g_prevRemoteCrouch) {
                if (g_caps.canPedMove) vhInvoke<void>(nat::TASK_STAND_STILL, g_remotePed, 100);
                g_prevRemoteCrouch = false;
            }
            if ((currS.pkt.actionFlags & ACT_AIM) != 0 && g_caps.canAimWalk) {
                Vector3 goal = moving ? Vector3{interpPos.x + currVel.x * 0.8f, interpPos.y + currVel.y * 0.8f, interpPos.z, 0.0f} : interpPos;
                Vector3 aimTarget{
                    interpPos.x + currS.pkt.aimDir[0] * 40.0f,
                    interpPos.y + currS.pkt.aimDir[1] * 40.0f,
                    interpPos.z + 0.55f + currS.pkt.aimDir[2] * 40.0f,
                    0.0f
                };
                if (!g_pedMovingTaskActive || (nowMs - g_lastPedTaskMs) >= 350 || DistVec(goal, g_lastPedGoal) > 1.0f) {
                    g_lastPedTaskMs = nowMs;
                    g_lastPedGoal = goal;
                    g_pedMovingTaskActive = true;
                    vhInvoke<void>(nat::TASK_GO_TO_COORD_WHILE_AIMING_AT_COORD, g_remotePed, goal, aimTarget,
                                   moving ? runSpd : 1.0f, 1.0f, 0, 0, 0u, Entity{});
                }
            } else if (moving && g_caps.canPedMove) {
                // Carrot 4.5m ahead along velocity when running
                Vector3 carrot = interpPos;
                if (speedXY > 0.6f) {
                    float dirX = currVel.x / speedXY;
                    float dirY = currVel.y / speedXY;
                    carrot.x += dirX * 4.5f;
                    carrot.y += dirY * 4.5f;
                }
                bool resend = !g_pedMovingTaskActive ||
                              DistVec(g_lastPedGoal, carrot) > 1.3f ||
                              std::fabs(g_lastPedSpeed - runSpd) > 0.35f ||
                              (nowMs - g_lastPedTaskMs) >= 900;
                if (resend) {
                    g_lastPedTaskMs = nowMs;
                    g_lastPedGoal = carrot;
                    g_lastPedSpeed = runSpd;
                    g_pedMovingTaskActive = true;
                    vhInvoke<void>(nat::TASK_GO_TO_COORD_ANY_MEANS, g_remotePed, carrot, runSpd, Entity{}, FALSE, 0u, -1.0f);
                }
            } else if (!moving) {
                if (g_pedMovingTaskActive) {
                    if (g_caps.canPedMove) vhInvoke<void>(nat::TASK_STAND_STILL, g_remotePed, 1500);
                    if (g_caps.canAchieveHead) vhInvoke<void>(nat::TASK_ACHIEVE_HEADING, g_remotePed, interpHead, 900);
                    g_pedMovingTaskActive = false;
                }
                if ((nowMs - g_lastPedHeadingMs) >= 180 && dh > 0.15f && g_caps.canDesiredHead) {
                    g_lastPedHeadingMs = nowMs;
                    vhInvoke<void>(nat::SET_PED_DESIRED_HEADING, g_remotePed, interpHead);
                }
            }
        }
    }

    // PvP Damage (safe real maxHp clamp + 2s spawn grace)
    if (wantPvp && currS.pkt.dead == 0) {
        int puppetHp = vhInvoke<int>(nat::GET_ENTITY_HEALTH, g_remotePed);
        if ((nowMs - g_remotePedSpawnedMs) >= 2000 && g_lastRemotePuppetHp > 0 && puppetHp < g_lastRemotePuppetHp) {
            int dealt = g_lastRemotePuppetHp - puppetHp;
            if (dealt > 0 && dealt <= 150) {
                std::lock_guard<std::mutex> lk(g_netMutex);
                OutHitEvent ev{};
                ev.seq = g_nextOutHitSeq++;
                ev.damage = static_cast<int16_t>(dealt);
                ev.repeatsLeft = 3;
                g_outHitQueue.push_back(ev);
            }
        }
        if (puppetHp < g_remotePuppetMaxHp) {
            vhInvoke<void>(nat::SET_ENTITY_HEALTH, g_remotePed, g_remotePuppetMaxHp, Entity{}, FALSE, FALSE);
            g_lastRemotePuppetHp = vhInvoke<int>(nat::GET_ENTITY_HEALTH, g_remotePed);
        } else {
            g_lastRemotePuppetHp = puppetHp;
        }
    }

    if (currS.pkt.shooting && g_caps.canShootSync && (nowMs - g_lastRemoteShotMs) >= 110) {
        g_lastRemoteShotMs = nowMs;
        Vector3 start{
            curPPos.x + currS.pkt.aimDir[0] * 0.85f,
            curPPos.y + currS.pkt.aimDir[1] * 0.85f,
            curPPos.z + 0.55f + currS.pkt.aimDir[2] * 0.85f,
            0.0f
        };
        Vector3 end{
            start.x + currS.pkt.aimDir[0] * 120.0f,
            start.y + currS.pkt.aimDir[1] * 120.0f,
            start.z + currS.pkt.aimDir[2] * 120.0f,
            0.0f
        };
        uint32_t bulletWep = (currS.pkt.weaponHash != 0) ? currS.pkt.weaponHash : 0x1B06D571u;
        vhInvoke<void>(nat::SHOOT_SINGLE_BULLET_BETWEEN_COORDS, start, end,
                       wantPvp ? 25 : 0, TRUE, bulletWep,
                       g_remotePed, TRUE, 450.0f, FALSE);
    }

    rawAnchor = curPPos;
    rawAnchor.z += 1.05f;
    return rawAnchor;
}

// ---- Living Shared Traffic + NPCs + Clock/Weather Sync ----
static void UpdateSharedWorldLiving(const Entity& myPed, const Entity& myVeh, Vector3 myPos,
                                    const StateSample& currS, Vector3 peerPos, float remoteDist,
                                    int netMode, ULONGLONG nowMs,
                                    const PktWorld& remoteWorldCopy, ULONGLONG remoteWorldMs, bool hasRemoteWorld) {
    // 1. Exact Clock & Weather Transition Sync
    if (netMode == MODE_CLIENT) {
        if (g_caps.canClockSync && (!g_clockSyncedOnce || (nowMs - g_lastClockSyncMs) >= 500)) {
            g_lastClockSyncMs = nowMs;
            int lh = vhInvoke<int>(nat::GET_CLOCK_HOURS);
            int lm = vhInvoke<int>(nat::GET_CLOCK_MINUTES);
            int ls = g_caps.canClockSec ? vhInvoke<int>(nat::GET_CLOCK_SECONDS) : 0;
            int hh = static_cast<int>(currS.pkt.clockHour) % 24;
            int hm = static_cast<int>(currS.pkt.clockMinute) % 60;
            int hs = static_cast<int>(currS.pkt.clockSecond) % 60;
            int localTotal = lh * 3600 + lm * 60 + ls;
            int hostTotal = hh * 3600 + hm * 60 + hs;
            int diffSec = std::abs(hostTotal - localTotal);
            if (diffSec > 43200) diffSec = 86400 - diffSec;
            if (!g_clockSyncedOnce || diffSec >= 45) {
                vhInvoke<void>(nat::SET_CLOCK_TIME, hh, hm, hs, FALSE);
                g_clockSyncedOnce = true;
            }
        }
        if (g_caps.canWeatherState && currS.pkt.weatherHash != 0) {
            uint32_t nxt = (currS.pkt.weatherNext != 0) ? currS.pkt.weatherNext : currS.pkt.weatherHash;
            float bl = ClampF(currS.pkt.weatherBlend, 0.0f, 1.0f);
            if (currS.pkt.weatherHash != g_lastAppliedWeather || nxt != g_lastAppliedWeatherNext ||
                std::fabs(bl - g_lastAppliedWeatherBlend) > 0.08f) {
                g_lastAppliedWeather = currS.pkt.weatherHash;
                g_lastAppliedWeatherNext = nxt;
                g_lastAppliedWeatherBlend = bl;
                vhInvoke<void>(nat::SET_CURR_WEATHER_STATE, currS.pkt.weatherHash, nxt, bl, TRUE);
                g_weatherModified = true;
            }
        } else if (g_caps.canWeather && currS.pkt.weatherHash != 0 && currS.pkt.weatherHash != g_lastAppliedWeather) {
            g_lastAppliedWeather = currS.pkt.weatherHash;
            vhInvoke<void>(nat::SET_WEATHER_TYPE, currS.pkt.weatherHash, TRUE, TRUE, FALSE, 0.0f, TRUE, FALSE);
            g_weatherModified = true;
        }
    }

    int tm = g_activeTrafficMode;
    if (netMode == MODE_CLIENT && g_swInValid) tm = static_cast<int>(g_swIn.trafficMode);
    g_activeTrafficMode = tm;
    g_trafficModeUi.store(tm);

    if (tm == 1) {
        // Temiz Trafiksiz Mod
        ApplyClientPopulationSuppression(true);
        if ((nowMs - g_lastCopClearMs) >= 750) {
            g_lastCopClearMs = nowMs;
            if (g_caps.canNoRandomCops) vhInvoke<void>(nat::SET_CREATE_RANDOM_COPS, FALSE);
            if (g_caps.canMaxWanted) vhInvoke<void>(nat::SET_MAX_WANTED_LEVEL, 0);
            if (g_caps.canClearWanted) vhInvoke<void>(nat::CLEAR_PLAYER_WANTED_LEVEL, myPed);
        }
        if ((nowMs - g_lastSwVehPruneMs) >= 1200) {
            g_lastSwVehPruneMs = nowMs;
            PurgeVehiclesHelper(myPed, myVeh, myPos, peerPos, 150.0f, false, true);
        }
        ClearSyncedWorld();
        if (netMode == MODE_HOST) {
            std::lock_guard<std::mutex> lk(g_netMutex);
            g_hasLocalWorld = false;
        }
        return;
    }

    // ---- Canli Trafik + NPC Modu (Default!) ----
    if (netMode == MODE_HOST) {
        ApplyClientPopulationSuppression(false);
        if (g_caps.canWorldScan && remoteDist < 150.0f && (nowMs - g_lastWorldScanMs) >= 50) {
            g_lastWorldScanMs = nowMs;
            PktWorld wOut{};

            struct Cand { float dist; Entity ent; Vector3 pos; };
            std::vector<Cand> vehCands;
            ScanManagedEntities(
                [&](uint64_t buf) { vhInvoke<void>(nat::GET_PED_NEARBY_VEHICLES, myPed, buf); },
                [&](const Entity& e) {
                    if (e == myVeh || IsEntityInNetVehs(e)) return;
                    if (!vhInvoke<bool>(nat::DOES_ENTITY_EXIST, e)) return;
                    if (vhInvoke<BOOL>(nat::IS_ENTITY_A_VEHICLE, e) == FALSE) return;
                    Vector3 ep = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, e, FALSE);
                    float d = DistVec(ep, myPos);
                    if (d <= 85.0f) vehCands.push_back({d, e, ep});
                });
            std::sort(vehCands.begin(), vehCands.end(), [](const Cand& a, const Cand& b) { return a.dist < b.dist; });
            int nv = std::min<int>(kMaxWorldVehs, static_cast<int>(vehCands.size()));
            wOut.vehCount = static_cast<uint8_t>(nv);
            for (int i = 0; i < nv; ++i) {
                const Entity& ve = vehCands[i].ent;
                const Vector3& vp = vehCands[i].pos;
                Vector3 vel = GetTrueVelocity(ve, Vector3{});
                float fwdSpd = g_caps.canFwdVec ? DotVec(vel, vhInvoke<Vector3>(nat::GET_ENTITY_FORWARD_VECTOR, ve))
                                                : (g_caps.canSpeed ? vhInvoke<float>(nat::GET_ENTITY_SPEED, ve) : VecLen(vel));
                Vector3 vr = vhInvoke<Vector3>(nat::GET_ENTITY_ROTATION, ve, 2);
                wOut.vehs[i].netId = EntityNetId(ve);
                wOut.vehs[i].model = vhInvoke<uint64_t>(nat::GET_ENTITY_MODEL, ve);
                wOut.vehs[i].pos[0] = vp.x; wOut.vehs[i].pos[1] = vp.y; wOut.vehs[i].pos[2] = vp.z;
                wOut.vehs[i].rot[0] = vr.x; wOut.vehs[i].rot[1] = vr.y; wOut.vehs[i].rot[2] = vr.z;
                wOut.vehs[i].vel[0] = vel.x; wOut.vehs[i].vel[1] = vel.y; wOut.vehs[i].vel[2] = vel.z;
                wOut.vehs[i].heading = vhInvoke<float>(nat::GET_ENTITY_HEADING, ve);
                wOut.vehs[i].fwdSpeed = fwdSpd;
                wOut.vehs[i].paintPrimary = ReadPaintSlot(ve, kPaintSlotPrimary, g_caps.canPaint);
            }

            std::vector<Cand> pedCands;
            ScanManagedEntities(
                [&](uint64_t buf) { vhInvoke<void>(nat::GET_PED_NEARBY_PEDS, myPed, buf, -1); },
                [&](const Entity& e) {
                    if (e == myPed || (g_remotePed.valid() && e == g_remotePed)) return;
                    if (!vhInvoke<bool>(nat::DOES_ENTITY_EXIST, e)) return;
                    if (vhInvoke<BOOL>(nat::IS_ENTITY_A_PED, e) == FALSE) return;
                    if (vhInvoke<BOOL>(nat::IS_PED_A_PLAYER, e) != FALSE) return;
                    if (vhInvoke<bool>(nat::IS_ENTITY_DEAD, e)) return;
                    if (vhInvoke<bool>(nat::IS_PED_IN_ANY_VEHICLE, e, FALSE, FALSE, FALSE)) return;
                    Vector3 ep = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, e, FALSE);
                    float d = DistVec(ep, myPos);
                    if (d <= 55.0f) pedCands.push_back({d, e, ep});
                });
            std::sort(pedCands.begin(), pedCands.end(), [](const Cand& a, const Cand& b) { return a.dist < b.dist; });
            int np = std::min<int>(kMaxWorldPeds, static_cast<int>(pedCands.size()));
            wOut.pedCount = static_cast<uint8_t>(np);
            for (int i = 0; i < np; ++i) {
                const Entity& pe = pedCands[i].ent;
                const Vector3& pp = pedCands[i].pos;
                Vector3 vel = GetTrueVelocity(pe, Vector3{});
                wOut.peds[i].netId = EntityNetId(pe);
                wOut.peds[i].model = vhInvoke<uint64_t>(nat::GET_ENTITY_MODEL, pe);
                wOut.peds[i].pos[0] = pp.x; wOut.peds[i].pos[1] = pp.y; wOut.peds[i].pos[2] = pp.z;
                wOut.peds[i].vel[0] = vel.x; wOut.peds[i].vel[1] = vel.y; wOut.peds[i].vel[2] = vel.z;
                wOut.peds[i].heading = vhInvoke<float>(nat::GET_ENTITY_HEADING, pe);
                wOut.peds[i].speed = g_caps.canSpeed ? vhInvoke<float>(nat::GET_ENTITY_SPEED, pe) : VecLen(vel);
            }

            std::lock_guard<std::mutex> lk(g_netMutex);
            g_localWorldOut = wOut;
            g_hasLocalWorld = true;
        } else if (remoteDist >= 150.0f) {
            std::lock_guard<std::mutex> lk(g_netMutex);
            g_hasLocalWorld = false;
        }
        return;
    }

    // ---- Client side in Living World ----
    if (remoteDist >= 165.0f) {
        // When far apart (>165m), let Client enjoy solo traffic until coming back together
        ApplyClientPopulationSuppression(false);
        ClearSyncedWorld();
        return;
    }

    ApplyClientPopulationSuppression(true);
    if ((nowMs - g_lastClientCleanupMs) >= 1500) {
        g_lastClientCleanupMs = nowMs;
        PurgeVehiclesHelper(myPed, myVeh, myPos, peerPos, 130.0f, true, false);
        PurgePedsHelper(myPed, myPos, 130.0f, true);
    }

    if (!hasRemoteWorld || (nowMs - remoteWorldMs) >= 3000) return;

    if (remoteWorldCopy.seq != g_lastAppliedWorldSeq) {
        g_lastAppliedWorldSeq = remoteWorldCopy.seq;

        int nv = std::min<int>(kMaxWorldVehs, static_cast<int>(remoteWorldCopy.vehCount));
        for (int i = 0; i < nv; ++i) {
            const auto& vItem = remoteWorldCopy.vehs[i];
            if (vItem.netId == 0 || vItem.model == 0) continue;
            Vector3 tPos{vItem.pos[0], vItem.pos[1], vItem.pos[2], 0.0f};
            Vector3 tRot{vItem.rot[0], vItem.rot[1], vItem.rot[2], 0.0f};
            Vector3 tVel{vItem.vel[0], vItem.vel[1], vItem.vel[2], 0.0f};

            auto it = std::find_if(g_syncedVehs.begin(), g_syncedVehs.end(),
                                   [&](const SyncedTrafficVeh& s) { return s.netId == vItem.netId; });
            if (it == g_syncedVehs.end()) {
                if (g_syncedVehs.size() < static_cast<size_t>(kMaxWorldVehs) &&
                    (nowMs - g_lastAmbientSpawnMs) >= 280 && DistVec(myPos, tPos) > 2.8f && g_spawnVehicle) {
                    g_lastAmbientSpawnMs = nowMs;
                    Entity sv{};
                    if (g_spawnVehicle(vItem.model, Vector3{tPos.x, tPos.y, tPos.z + 0.25f, 0.0f}, vItem.heading, &sv) && sv.valid()) {
                        vhInvoke<void>(nat::SET_ENTITY_AS_MISSION_ENTITY, sv, TRUE, TRUE);
                        if (g_caps.canVis) vhInvoke<void>(nat::SET_ENTITY_VISIBLE, sv, TRUE);
                        if (g_caps.canVehLock) vhInvoke<void>(nat::SET_VEHICLE_DOORS_LOCKED, sv, 1);
                        vhInvoke<void>(nat::SET_ENTITY_ROTATION, sv, tRot, 2, TRUE);
                        vhInvoke<void>(nat::SET_VEHICLE_ENGINE_ON, sv, TRUE, TRUE, FALSE);
                        if (g_caps.canPaint && vItem.paintPrimary != 0) ApplyPaintSlot(sv, kPaintSlotPrimary, vItem.paintPrimary, true);
                        SyncedTrafficVeh rec{};
                        rec.netId = vItem.netId;
                        rec.model = vItem.model;
                        rec.paintPrimary = vItem.paintPrimary;
                        rec.ent = sv;
                        rec.lastSeenMs = nowMs;
                        rec.targetPos = tPos;
                        rec.targetVel = tVel;
                        rec.targetRot = tRot;
                        rec.targetHeading = vItem.heading;
                        rec.targetSpeed = vItem.fwdSpeed;
                        rec.lastPktMs = remoteWorldMs;
                        rec.graceUntilMs = nowMs + 1000;
                        g_syncedVehs.push_back(rec);
                    }
                }
            } else {
                it->lastSeenMs = nowMs;
                it->targetPos = tPos;
                it->targetVel = tVel;
                it->targetRot = tRot;
                it->targetHeading = vItem.heading;
                it->targetSpeed = vItem.fwdSpeed;
                it->lastPktMs = remoteWorldMs;
            }
        }

        int np = std::min<int>(kMaxWorldPeds, static_cast<int>(remoteWorldCopy.pedCount));
        for (int i = 0; i < np; ++i) {
            const auto& pItem = remoteWorldCopy.peds[i];
            if (pItem.netId == 0 || pItem.model == 0) continue;
            Vector3 tPos{pItem.pos[0], pItem.pos[1], pItem.pos[2], 0.0f};
            Vector3 tVel{pItem.vel[0], pItem.vel[1], pItem.vel[2], 0.0f};

            auto it = std::find_if(g_syncedPeds.begin(), g_syncedPeds.end(),
                                   [&](const SyncedPed& s) { return s.netId == pItem.netId; });
            if (it == g_syncedPeds.end()) {
                if (g_syncedPeds.size() < static_cast<size_t>(kMaxWorldPeds) &&
                    (nowMs - g_lastAmbientSpawnMs) >= 280 && DistVec(myPos, tPos) > 1.8f && g_spawnPed) {
                    g_lastAmbientSpawnMs = nowMs;
                    Entity sp{};
                    if (g_spawnPed(pItem.model, tPos, pItem.heading, &sp) && sp.valid()) {
                        if (g_caps.canVis) vhInvoke<void>(nat::SET_ENTITY_VISIBLE, sp, TRUE);
                        vhInvoke<void>(nat::SET_ENTITY_AS_MISSION_ENTITY, sp, TRUE, TRUE);
                        vhInvoke<void>(nat::SET_BLOCKING_OF_NON_TEMP_EVENTS, sp, TRUE);
                        vhInvoke<void>(nat::SET_PED_CAN_RAGDOLL, sp, FALSE);
                        if (g_caps.canKeepTask) vhInvoke<void>(nat::SET_PED_KEEP_TASK, sp, TRUE);
                        SyncedPed rec{};
                        rec.netId = pItem.netId;
                        rec.model = pItem.model;
                        rec.ent = sp;
                        rec.lastSeenMs = nowMs;
                        rec.targetPos = tPos;
                        rec.targetVel = tVel;
                        rec.targetHeading = pItem.heading;
                        rec.targetSpeed = pItem.speed;
                        g_syncedPeds.push_back(rec);
                    }
                }
            } else {
                it->lastSeenMs = nowMs;
                it->targetPos = tPos;
                it->targetVel = tVel;
                it->targetHeading = pItem.heading;
                it->targetSpeed = pItem.speed;
            }
        }

        for (auto it = g_syncedVehs.begin(); it != g_syncedVehs.end();) {
            if ((nowMs - it->lastSeenMs) > 2500) {
                DeleteEntitySafe(it->ent);
                it = g_syncedVehs.erase(it);
            } else ++it;
        }
        for (auto it = g_syncedPeds.begin(); it != g_syncedPeds.end();) {
            if ((nowMs - it->lastSeenMs) > 2500) {
                DeleteEntitySafe(it->ent);
                it = g_syncedPeds.erase(it);
            } else ++it;
        }
    }

    // Drive synced traffic vehicles per frame with radian NetBlender
    for (auto& sv : g_syncedVehs) {
        if (!sv.ent.valid() || !vhInvoke<bool>(nat::DOES_ENTITY_EXIST, sv.ent)) continue;
        if (std::fabs(sv.targetSpeed) < 0.3f) {
            if (sv.parkedSinceMs == 0) sv.parkedSinceMs = nowMs;
            if ((nowMs - sv.parkedSinceMs) >= 1000 && !sv.frozen) {
                vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, sv.ent, sv.targetPos, FALSE, FALSE, FALSE, -1.0f);
                vhInvoke<void>(nat::SET_ENTITY_ROTATION, sv.ent, sv.targetRot, 2, TRUE);
                if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, sv.ent, TRUE);
                sv.frozen = true;
            }
        } else {
            sv.parkedSinceMs = 0;
            if (sv.frozen) {
                if (g_caps.canFreeze) vhInvoke<void>(nat::FREEZE_ENTITY_POSITION, sv.ent, FALSE);
                sv.frozen = false;
            }
            float age = ClampF(static_cast<float>(nowMs - sv.lastPktMs) / 1000.0f, 0.0f, 0.14f);
            DriveVehicleNetBlender(sv.ent, sv.targetPos, sv.targetVel, sv.targetRot, sv.targetSpeed, 0.0f, false,
                                   age, sv.graceUntilMs, nowMs);
        }
    }

    // Walk synced street NPCs per frame (PeagaG TASK_GO_TO_COORD_ANY_MEANS)
    for (auto& item : g_syncedPeds) {
        if (!item.ent.valid() || !vhInvoke<bool>(nat::DOES_ENTITY_EXIST, item.ent)) continue;
        if (g_caps.canVis && vhInvoke<BOOL>(nat::IS_ENTITY_VISIBLE, item.ent) == FALSE) {
            vhInvoke<void>(nat::SET_ENTITY_VISIBLE, item.ent, TRUE);
        }
        Vector3 curP = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, item.ent, FALSE);
        float dp = DistVec(curP, item.targetPos);
        float spdXY = VecLenXY(item.targetVel.x, item.targetVel.y);
        if (dp > 10.0f) {
            vhInvoke<void>(nat::SET_ENTITY_COORDS_NO_OFFSET, item.ent, item.targetPos, FALSE, FALSE, FALSE, -1.0f);
            vhInvoke<void>(nat::SET_ENTITY_HEADING, item.ent, item.targetHeading);
            item.moving = false;
        } else if (spdXY > 0.35f || dp > 0.9f) {
            Vector3 carrot = item.targetPos;
            if (spdXY > 0.5f) {
                carrot.x += (item.targetVel.x / spdXY) * 4.0f;
                carrot.y += (item.targetVel.y / spdXY) * 4.0f;
            }
            if (!item.moving || (nowMs - item.lastTaskMs) >= 850 || DistVec(carrot, item.lastGoal) > 1.5f) {
                item.lastTaskMs = nowMs;
                item.lastGoal = carrot;
                item.moving = true;
                float pace = (item.targetSpeed > 4.2f) ? 3.0f : ((item.targetSpeed > 1.9f) ? 2.1f : 1.2f);
                if (g_caps.canPedMove) {
                    vhInvoke<void>(nat::TASK_GO_TO_COORD_ANY_MEANS, item.ent, carrot, pace, Entity{}, FALSE, 0u, -1.0f);
                }
            }
        } else {
            if (item.moving) {
                if (g_caps.canPedMove) vhInvoke<void>(nat::TASK_STAND_STILL, item.ent, 1500);
                item.moving = false;
            }
            if (g_caps.canDesiredHead && (nowMs - item.lastTaskMs) >= 250) {
                float curH = vhInvoke<float>(nat::GET_ENTITY_HEADING, item.ent);
                if (std::fabs(AngleDiffRad(curH, item.targetHeading)) > 0.20f) {
                    item.lastTaskMs = nowMs;
                    vhInvoke<void>(nat::SET_PED_DESIRED_HEADING, item.ent, item.targetHeading);
                }
            }
        }
    }
}

// ---- Shared Drops & Pickups (J to Drop, E to Pick Up) ----
static void ProcessSharedDrops(const Entity& myPed, Vector3 myPos, bool inVeh, uint32_t localWeaponHash,
                               int netMode, bool peerConn, ULONGLONG nowMs, std::string& outPrompt) {
    outPrompt.clear();
    if (!peerConn) {
        if (!g_sharedDrops.empty()) ClearAllDrops();
        g_localPickWepTarget = 0;
        return;
    }

    // Complete pending async weapon pickup scan for local player if needed
    if (g_localPickWepTarget != 0) {
        uint32_t dummy = 0;
        StepPedWeaponCollection(myPed, g_localPickWepTarget, dummy,
                                g_localPickWepTarget, g_localPickWepIdx, g_localPickWepNextMs, nowMs);
        if (dummy == g_localPickWepTarget) g_localPickWepTarget = 0;
    }

    // Drain incoming drops & pickups
    std::vector<PktDrop> newDrops;
    std::vector<uint32_t> pickedIds;
    {
        std::lock_guard<std::mutex> lk(g_netMutex);
        if (!g_inDrops.empty()) newDrops.swap(g_inDrops);
        if (!g_inPickups.empty()) pickedIds.swap(g_inPickups);
    }

    for (uint32_t pid : pickedIds) {
        for (auto it = g_sharedDrops.begin(); it != g_sharedDrops.end();) {
            if (it->dropId == pid) {
                RemoveBlipSafe(it->blip);
                it = g_sharedDrops.erase(it);
            } else ++it;
        }
    }

    for (const auto& pd : newDrops) {
        bool dup = false;
        for (const auto& ex : g_sharedDrops) if (ex.dropId == pd.dropId) { dup = true; break; }
        if (dup || g_sharedDrops.size() >= 16) continue;
        SharedDrop d{};
        d.dropId = pd.dropId;
        d.kind = pd.kind;
        d.weaponHash = pd.weaponHash;
        d.pos = Vector3{pd.pos[0], pd.pos[1], pd.pos[2], 0.0f};
        strncpy_s(d.ownerName, pd.ownerName, sizeof(d.ownerName) - 1);
        if (g_caps.canBlip) {
            d.blip = vhInvoke<int>(nat::BLIP_ADD_FOR_COORDS, kBlipStyleCompanion, d.pos);
            if (d.blip != 0 && g_nativeExists(nat::SET_BLIP_SPRITE)) {
                vhInvoke<void>(nat::SET_BLIP_SPRITE, d.blip, kBlipIconLoot, FALSE);
            }
        }
        g_sharedDrops.push_back(d);
    }

    // Handle drop trigger (J key or F2 row)
    bool jDown = (!g_menuOpen.load() && !inVeh) && ((GetAsyncKeyState('J') & 0x8000) != 0);
    bool wantDrop = g_wantDropNow.exchange(false) || (jDown && !g_jWasDown);
    g_jWasDown = jDown;

    if (wantDrop && !inVeh && g_sharedDrops.size() < 16) {
        if (g_unarmedHash == 0 && g_caps.canUnarmedHash) {
            g_unarmedHash = vhInvoke<uint32_t>(nat::GET_DEFAULT_UNARMED_WEAPON_HASH, myPed);
        }
        bool isWep = (localWeaponHash != 0 && localWeaponHash != g_unarmedHash);
        Vector3 dropPos = myPos;
        if (g_caps.canFwdVec) {
            Vector3 fwd = vhInvoke<Vector3>(nat::GET_ENTITY_FORWARD_VECTOR, myPed);
            dropPos.x += fwd.x * 1.25f;
            dropPos.y += fwd.y * 1.25f;
        } else {
            dropPos.x += 1.0f;
        }
        uint32_t side = (netMode == MODE_CLIENT) ? 2u : 1u;
        uint32_t did = (side << 24) | (g_nextDropCounter++ & 0x00FFFFFFu);
        SharedDrop d{};
        d.dropId = did;
        d.kind = isWep ? 1 : 2;
        d.weaponHash = isWep ? localWeaponHash : 0u;
        d.pos = dropPos;
        {
            std::lock_guard<std::mutex> lk(g_cfgMutex);
            strncpy_s(d.ownerName, g_cfg.nickname, sizeof(d.ownerName) - 1);
        }
        if (g_caps.canBlip) {
            d.blip = vhInvoke<int>(nat::BLIP_ADD_FOR_COORDS, kBlipStyleCompanion, d.pos);
            if (d.blip != 0 && g_nativeExists(nat::SET_BLIP_SPRITE)) {
                vhInvoke<void>(nat::SET_BLIP_SPRITE, d.blip, kBlipIconLoot, FALSE);
            }
        }
        g_sharedDrops.push_back(d);

        PktDrop pkt{};
        pkt.dropId = did;
        pkt.kind = d.kind;
        pkt.weaponHash = d.weaponHash;
        pkt.pos[0] = dropPos.x; pkt.pos[1] = dropPos.y; pkt.pos[2] = dropPos.z;
        strncpy_s(pkt.ownerName, d.ownerName, sizeof(pkt.ownerName) - 1);
        {
            std::lock_guard<std::mutex> lk(g_netMutex);
            g_outDropQueue.push_back({pkt, 3});
        }
        if (isWep && g_caps.canWeapon && g_unarmedHash != 0) {
            vhInvoke<void>(nat::SET_CURRENT_PED_WEAPON, myPed, g_unarmedHash, TRUE, 0, FALSE, FALSE, 0);
        }
        Notify(isWep ? "Silah yere birakildi ([E] ile alinabilir)" : "Can Paketi yere birakildi ([E] ile alinabilir)");
    }

    // Check closest drop within 2.6m for E pickup
    int bestIdx = -1;
    float bestDist = 2.6f;
    for (int i = 0; i < static_cast<int>(g_sharedDrops.size()); ++i) {
        float dd = DistVec(myPos, g_sharedDrops[i].pos);
        if (dd < bestDist) { bestDist = dd; bestIdx = i; }
    }
    if (bestIdx >= 0 && !inVeh) {
        const SharedDrop& d = g_sharedDrops[bestIdx];
        outPrompt = (d.kind == 2)
            ? std::string("[E] Can Paketi Al (") + d.ownerName + ")"
            : std::string("[E] Silah Al (") + d.ownerName + ")";
        bool eDown = (!g_menuOpen.load()) && ((GetAsyncKeyState('E') & 0x8000) != 0);
        if (eDown && !g_eWasDown) {
            uint32_t pid = d.dropId;
            if (d.kind == 2) {
                int maxH = vhInvoke<int>(nat::GET_ENTITY_MAX_HEALTH, myPed, FALSE);
                vhInvoke<void>(nat::SET_ENTITY_HEALTH, myPed, maxH > 50 ? maxH : 200, Entity{}, FALSE, FALSE);
                Notify("Can Paketi alindi (Can Full)!");
            } else if (d.weaponHash != 0) {
                g_localPickWepTarget = d.weaponHash;
                g_localPickWepIdx = 0;
                g_localPickWepNextMs = 0;
                uint32_t dummy = 0;
                StepPedWeaponCollection(myPed, d.weaponHash, dummy,
                                        g_localPickWepTarget, g_localPickWepIdx, g_localPickWepNextMs, nowMs);
                Notify("Arkadasinin silahi alindi!");
            }
            {
                std::lock_guard<std::mutex> lk(g_netMutex);
                PktPickup pp{};
                pp.dropId = pid;
                g_outPickupQueue.push_back({pp, 3});
            }
            RemoveBlipSafe(g_sharedDrops[bestIdx].blip);
            g_sharedDrops.erase(g_sharedDrops.begin() + bestIdx);
        }
        g_eWasDown = eDown;
    } else {
        g_eWasDown = false;
    }
}

static void UpdateRemoteBlip(Vector3 pos, bool inVehicle) {
    if (!g_caps.canBlip) return;
    if (g_remoteBlip == 0 || vhInvoke<BOOL>(nat::DOES_BLIP_EXIST, g_remoteBlip) == FALSE) {
        g_remoteBlip = vhInvoke<int>(nat::BLIP_ADD_FOR_COORDS, kBlipStyleCompanion, pos);
        g_remoteBlipMode = -1;
        if (g_remoteBlip != 0 && g_nativeExists(nat::SET_BLIP_SCALE)) {
            vhInvoke<BOOL>(nat::SET_BLIP_SCALE, g_remoteBlip, 1.15f);
        }
    }
    if (g_remoteBlip != 0) {
        vhInvoke<BOOL>(nat::SET_BLIP_COORDS, g_remoteBlip, pos);
        int desiredMode = inVehicle ? 1 : 0;
        if (desiredMode != g_remoteBlipMode && g_nativeExists(nat::SET_BLIP_SPRITE)) {
            vhInvoke<void>(nat::SET_BLIP_SPRITE, g_remoteBlip, desiredMode ? kBlipIconCar : kBlipIconPed, FALSE);
            g_remoteBlipMode = desiredMode;
        }
    }
}

static void ResetSessionState() {
    DeleteEntitySafe(g_remotePed);
    DeletePuppetNetVehs();
    g_netVehs.clear();
    RemoveBlipSafe(g_remoteBlip);
    ClearSyncedWorld();
    ClearAllDrops();
    g_remoteBlipMode = -1;
    g_remotePedModel = 0;
    g_prevRemoteVehNetId = 0;
    g_pendingRideUntilMs = 0;
    g_lastRemotePuppetHp = -1;
    g_lastRemoteWeapon = 0;
    g_wepScanTarget = 0;
    g_wepScanIdx = 0;
    g_prevRemoteJumping = false;
    g_prevRemoteCrouch = false;
    g_pedMovingTaskActive = false;
    g_lastPedTaskMs = 0;
    g_hasSmoothTagPos = false;
    g_clockSyncedOnce = false;
    g_lastAppliedWorldSeq = 0;
    g_outfitPendingApply = false;
}

// ---- Main Game Script Fiber ----
static void ScriptMain() {
    InitCaps();
    Logf("KozmosCoop v6: Ready (core=%d, move=%d, duck=%d, wep=%d, col=%d, inv=%d, vehHp=%d, spdVec=%d)",
         g_caps.coreOk ? 1 : 0, g_caps.canPedMove ? 1 : 0, g_caps.canPedDuck ? 1 : 0,
         g_caps.canWeapon ? 1 : 0, g_caps.canGiveCol ? 1 : 0, g_caps.canWardrobe ? 1 : 0,
         g_caps.canVehHealth ? 1 : 0, g_caps.canSpeedVec ? 1 : 0);

    while (!g_stopping.load(std::memory_order_relaxed)) {
        try {
            const bool coopMenuOpen = g_menuOpen.load();
            kozmos_bus::setOverlayOpen(kozmos_bus::OVL_COOP, coopMenuOpen);
            if (coopMenuOpen && g_blockGameInput) {
                g_blockGameInput(1); // VH_BLOCK_KEYBOARD
            }

            if (!g_caps.coreOk) {
                DrawMenuAndHud(false, 0.0f, 0, 0, false, Vector3{}, false, false, nullptr);
                g_scriptWait(0);
                continue;
            }

            Entity myPed = vhInvoke<Entity>(nat::PLAYER_PED_ID);
            if (!myPed.valid()) {
                DrawMenuAndHud(false, 0.0f, 0, 0, false, Vector3{}, false, false, nullptr);
                g_scriptWait(0);
                continue;
            }

            bool inVeh = vhInvoke<bool>(nat::IS_PED_IN_ANY_VEHICLE, myPed, FALSE, FALSE, FALSE);
            Entity myVeh = inVeh ? vhInvoke<Entity>(nat::GET_VEHICLE_PED_IS_USING, myPed, FALSE) : Entity{};
            Entity trackEnt = (inVeh && myVeh.valid()) ? myVeh : myPed;

            if (g_wantDisconnect.exchange(false)) {
                if (g_swActive && g_netMode.load() != MODE_HOST) LeaveServerWorld(myPed, myVeh, true);
                ResetSessionState();
            }

            if (g_wantReturnStory.exchange(false)) {
                if (g_netMode.load() == MODE_CLIENT) {
                    {
                        std::lock_guard<std::mutex> lk(g_netMutex);
                        g_swInValid = false;
                        g_swIn = PktSW{};
                    }
                    g_pendingNetCmd.store(3);
                }
                LeaveServerWorld(myPed, myVeh, true);
                g_scriptWait(0);
                continue;
            }

            // Apply incoming PvP damage
            int dmg = g_incomingHitDamage.exchange(0);
            if (dmg > 0 && !vhInvoke<bool>(nat::IS_ENTITY_DEAD, myPed)) {
                int curHp = vhInvoke<int>(nat::GET_ENTITY_HEALTH, myPed);
                int nextHp = std::max(0, curHp - dmg);
                vhInvoke<void>(nat::SET_ENTITY_HEALTH, myPed, nextHp, Entity{}, FALSE, FALSE);
            }

            ULONGLONG nowMs = GetTickCount64();
            float dtTick = (g_prevTickMs != 0 && nowMs > g_prevTickMs)
                ? ClampF(static_cast<float>(nowMs - g_prevTickMs) / 1000.0f, 0.001f, 0.25f)
                : 0.016f;
            g_prevTickMs = nowMs;

            Vector3 myPos = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, trackEnt, FALSE);
            float myHead = vhInvoke<float>(nat::GET_ENTITY_HEADING, trackEnt);
            Vector3 myRot = vhInvoke<Vector3>(nat::GET_ENTITY_ROTATION, trackEnt, 2);
            uint64_t myPedMdl = vhInvoke<uint64_t>(nat::GET_ENTITY_MODEL, myPed);
            uint64_t myVehMdl = (inVeh && myVeh.valid()) ? vhInvoke<uint64_t>(nat::GET_ENTITY_MODEL, myVeh) : 0;

            if (g_rotUnitMode == 0 && std::fabs(myHead) > 0.35f) {
                if (std::fabs(myRot.z) > 6.4f) {
                    g_rotUnitMode = 2;
                    Logf("KozmosCoop v6: Calibrated GET_ENTITY_ROTATION = degrees");
                } else if (std::fabs(AngleDiffRad(myRot.z, myHead)) < 0.25f &&
                           std::fabs(myHead * 57.2957795f - myRot.z) > 8.0f) {
                    g_rotUnitMode = 1;
                    Logf("KozmosCoop v6: Calibrated GET_ENTITY_ROTATION = radians");
                }
            }

            int8_t mySeat = -1;
            if (inVeh && myVeh.valid()) {
                for (int s = -1; s <= 5; ++s) {
                    Entity seatPed = vhInvoke<Entity>(nat::GET_PED_IN_VEHICLE_SEAT, myVeh, s);
                    if (seatPed == myPed) { mySeat = static_cast<int8_t>(s); break; }
                }
            }

            static Vector3 prevLocalPos{};
            static ULONGLONG prevLocalSampleMs = 0;
            Vector3 fdVel{};
            if (prevLocalSampleMs != 0 && nowMs > prevLocalSampleMs) {
                float dt = static_cast<float>(nowMs - prevLocalSampleMs) / 1000.0f;
                if (dt > 0.002f && dt < 0.5f) {
                    fdVel.x = (myPos.x - prevLocalPos.x) / dt;
                    fdVel.y = (myPos.y - prevLocalPos.y) / dt;
                    fdVel.z = (myPos.z - prevLocalPos.z) / dt;
                }
            }
            prevLocalPos = myPos;
            prevLocalSampleMs = nowMs;
            Vector3 estVel = GetTrueVelocity(trackEnt, fdVel);

            Vector3 aimDir{0.0f, 1.0f, 0.0f, 0.0f};
            bool shooting = false;
            if (g_caps.canShootSync && !inVeh) {
                shooting = (vhInvoke<BOOL>(nat::IS_PED_SHOOTING, myPed) != FALSE);
                Vector3 camRot = vhInvoke<Vector3>(nat::GET_GAMEPLAY_CAM_ROT, 2);
                float rx = camRot.x, rz = camRot.z;
                if (std::fabs(rz) > 6.3f || std::fabs(rx) > 6.3f) {
                    constexpr float kDeg2Rad = 0.01745329252f;
                    rx *= kDeg2Rad;
                    rz *= kDeg2Rad;
                }
                float cosX = std::cos(rx);
                aimDir.x = -std::sin(rz) * cosX;
                aimDir.y = std::cos(rz) * cosX;
                aimDir.z = std::sin(rx);
            }

            float localMoveSpeed = g_caps.canSpeed ? vhInvoke<float>(nat::GET_ENTITY_SPEED, trackEnt) : VecLen(estVel);

            static float prevLocalHead = 0.0f;
            static ULONGLONG prevLocalHeadMs = 0;
            static float smoothedSteer = 0.0f;
            float vehFwdSpeed = 0.0f;
            float vehSteerOut = 0.0f;
            uint8_t actFlags = 0;
            uint8_t extraFlags = 0;

            if (inVeh && myVeh.valid()) {
                vehFwdSpeed = g_caps.canFwdVec ? DotVec(estVel, vhInvoke<Vector3>(nat::GET_ENTITY_FORWARD_VECTOR, myVeh)) : localMoveSpeed;
                float kbSteer = 0.0f;
                if ((GetAsyncKeyState('A') & 0x8000) != 0) kbSteer += 1.0f;
                if ((GetAsyncKeyState('D') & 0x8000) != 0) kbSteer -= 1.0f;
                float yawSteer = 0.0f;
                if (prevLocalHeadMs != 0 && nowMs > prevLocalHeadMs) {
                    float dtH = static_cast<float>(nowMs - prevLocalHeadMs) / 1000.0f;
                    if (dtH > 0.002f && dtH < 0.5f) {
                        yawSteer = ClampF(AngleDiffRad(prevLocalHead, myHead) / dtH / 1.35f, -1.0f, 1.0f);
                    }
                }
                prevLocalHead = myHead;
                prevLocalHeadMs = nowMs;
                float rawSteer = (std::fabs(vehFwdSpeed) > 0.35f) ? ClampF(yawSteer * 0.7f + kbSteer * 0.3f, -1.0f, 1.0f) : kbSteer;
                smoothedSteer = smoothedSteer * 0.65f + rawSteer * 0.35f;
                vehSteerOut = smoothedSteer;

                bool spaceDown = (GetAsyncKeyState(VK_SPACE) & 0x8000) != 0;
                bool sDown = (GetAsyncKeyState('S') & 0x8000) != 0;
                if (spaceDown || (sDown && vehFwdSpeed > 0.5f) || std::fabs(vehFwdSpeed) < 0.35f) actFlags |= ACT_BRAKE;
            } else {
                prevLocalHead = myHead;
                prevLocalHeadMs = nowMs;
                smoothedSteer = 0.0f;
                if (g_caps.canPedWalkFlag && vhInvoke<BOOL>(nat::IS_PED_WALKING, myPed) != FALSE) actFlags |= ACT_WALK;
                if (g_caps.canPedRunFlag && vhInvoke<BOOL>(nat::IS_PED_RUNNING, myPed) != FALSE) actFlags |= ACT_RUN;
                if (g_caps.canPedSprFlag && vhInvoke<BOOL>(nat::IS_PED_SPRINTING, myPed) != FALSE) actFlags |= ACT_SPRINT;
                if (g_caps.canPedJumpFlag && vhInvoke<BOOL>(nat::IS_PED_JUMPING, myPed) != FALSE) actFlags |= ACT_JUMP;
                if (g_caps.canInAirFlag && vhInvoke<BOOL>(nat::IS_ENTITY_IN_AIR, myPed) != FALSE) actFlags |= ACT_IN_AIR;
                if (g_caps.canFreeAimFlag && vhInvoke<BOOL>(nat::IS_PLAYER_FREE_AIMING, 0) != FALSE) actFlags |= ACT_AIM;
                if (g_caps.canPedRagFlag && vhInvoke<BOOL>(nat::IS_PED_RAGDOLL, myPed) != FALSE) actFlags |= ACT_RAGDOLL;
                if (g_caps.canPedDuckFlag && vhInvoke<BOOL>(nat::IS_PED_DUCKING, myPed) != FALSE) extraFlags |= XACT_CROUCH;
            }

            uint32_t localWeaponHash = 0;
            if (g_caps.canWeapon) {
                alignas(16) uint64_t wOut[2] = {};
                vhInvoke<uint64_t>(nat::GET_CURRENT_PED_WEAPON, myPed, reinterpret_cast<uint64_t>(wOut), 0, FALSE);
                localWeaponHash = static_cast<uint32_t>(wOut[0]);
            }

            if (g_lastLocalWeatherSampleMs == 0 || (nowMs - g_lastLocalWeatherSampleMs) >= 1500) {
                g_lastLocalWeatherSampleMs = nowMs;
                if (g_caps.canWeatherState) {
                    alignas(16) uint32_t cW[4] = {}, nW[4] = {};
                    alignas(16) float bW[4] = {};
                    vhInvoke<void>(nat::GET_CURR_WEATHER_STATE, reinterpret_cast<uint64_t>(cW),
                                   reinterpret_cast<uint64_t>(nW), reinterpret_cast<uint64_t>(bW));
                    g_cachedWeatherHash = cW[0];
                    g_cachedWeatherNext = nW[0];
                    g_cachedWeatherBlend = bW[0];
                } else if (g_caps.canWeather) {
                    g_cachedWeatherHash = vhInvoke<uint32_t>(nat::GET_PREV_WEATHER_TYPE_HASH_NAME);
                }
            }

            // Sample local wardrobe periodically (every 3000ms) for clothes sync
            bool peerConn = g_peerConnected.load();
            int netMode = g_netMode.load();
            if (peerConn && g_caps.canWardrobe && (g_lastOutfitSampleMs == 0 || (nowMs - g_lastOutfitSampleMs) >= 3000)) {
                g_lastOutfitSampleMs = nowMs;
                std::vector<WardrobeEntry> wEntries;
                int inv = ScanWardrobeTree(myPed, wEntries);
                if (inv != 0 && inv != -1 && !wEntries.empty()) {
                    std::vector<uint32_t> ids;
                    for (const auto& e : wEntries) if (e.worn) ids.push_back(e.itemId);
                    std::sort(ids.begin(), ids.end());
                    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
                    PktOutfit po{};
                    uint8_t cnt = static_cast<uint8_t>(std::min<size_t>(ids.size(), kMaxOutfitItems));
                    po.count = cnt;
                    for (uint8_t k = 0; k < cnt; ++k) po.items[k] = ids[k];
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_outOutfit = po;
                    g_hasOutOutfit = true;
                }
            }

            bool wantPvp = false;
            int cfgTrafficMode = 0;
            {
                std::lock_guard<std::mutex> lk(g_cfgMutex);
                wantPvp = g_cfg.pvpDamage;
                cfgTrafficMode = g_cfg.trafficMode;
            }

            // Host auto-enter on Sunucu Kur OR traffic mode toggle
            bool autoEnter = g_swAutoEnterOnHost.exchange(false) && !g_swActive;
            bool manualToggle = g_swWantToggle.exchange(false);
            if ((autoEnter || manualToggle) && netMode == MODE_HOST) {
                SaveStorySnapshot(trackEnt);
                if (!g_swActive) {
                    g_swSpawn = myPos;
                    g_swHeading = myHead;
                }
                ++g_swSeq;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_swOut.seq = g_swSeq;
                    g_swOut.active = 1;
                    g_swOut.trafficMode = static_cast<uint8_t>(cfgTrafficMode);
                    g_swOut.spawn[0] = g_swSpawn.x;
                    g_swOut.spawn[1] = g_swSpawn.y;
                    g_swOut.spawn[2] = g_swSpawn.z;
                    g_swOut.spawnHeading = g_swHeading;
                    g_swDirty = true;
                }
                EnterServerWorldLocal(myPed, myVeh, myPos, cfgTrafficMode);
            }

            // Client responds to incoming PKT_SW
            if (netMode == MODE_CLIENT) {
                PktSW swInCopy{};
                bool swValid = false;
                {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    swValid = g_swInValid;
                    if (swValid) swInCopy = g_swIn;
                }
                if (swValid) {
                    bool targetActive = (swInCopy.active != 0);
                    int targetTm = static_cast<int>(swInCopy.trafficMode);
                    if (targetActive && (!g_swActive || swInCopy.seq != g_swSeq)) {
                        bool needTp = !g_swActive;
                        g_swSeq = swInCopy.seq;
                        g_swSpawn = Vector3{swInCopy.spawn[0], swInCopy.spawn[1], swInCopy.spawn[2], 0.0f};
                        g_swHeading = swInCopy.spawnHeading;
                        SaveStorySnapshot(trackEnt);
                        if (needTp) {
                            Vector3 dst = SideBySidePos(g_swSpawn, g_swHeading, 3.0f);
                            TeleportSafe(trackEnt, dst, g_swHeading);
                        }
                        EnterServerWorldLocal(myPed, myVeh, g_swSpawn, targetTm);
                    } else if (!targetActive && g_swActive) {
                        LeaveServerWorld(myPed, myVeh, true);
                    }
                }
            }

            uint32_t myVehNetId = 0;
            ProcessVehicles(myPed, myVeh, inVeh, mySeat, myVehNetId, estVel, vehFwdSpeed, vehSteerOut,
                            actFlags, nowMs, netMode, peerConn);

            // Publish outgoing PktState
            PktState out{};
            out.pos[0] = myPos.x; out.pos[1] = myPos.y; out.pos[2] = myPos.z;
            out.vel[0] = estVel.x; out.vel[1] = estVel.y; out.vel[2] = estVel.z;
            out.rot[0] = myRot.x; out.rot[1] = myRot.y; out.rot[2] = myRot.z;
            out.heading = myHead;
            out.aimDir[0] = aimDir.x; out.aimDir[1] = aimDir.y; out.aimDir[2] = aimDir.z;
            out.pedModel = myPedMdl;
            out.vehModel = myVehMdl;
            out.health = static_cast<int16_t>(vhInvoke<int>(nat::GET_ENTITY_HEALTH, myPed));
            out.maxHealth = static_cast<int16_t>(vhInvoke<int>(nat::GET_ENTITY_MAX_HEALTH, myPed, FALSE));
            out.inVehicle = (inVeh && myVeh.valid()) ? 1 : 0;
            out.seatIdx = mySeat;
            out.shooting = shooting ? 1 : 0;
            out.dead = vhInvoke<bool>(nat::IS_ENTITY_DEAD, myPed) ? 1 : 0;
            if (g_caps.canClockSync) {
                out.clockHour = static_cast<uint8_t>(vhInvoke<int>(nat::GET_CLOCK_HOURS));
                out.clockMinute = static_cast<uint8_t>(vhInvoke<int>(nat::GET_CLOCK_MINUTES));
                out.clockSecond = g_caps.canClockSec ? static_cast<uint8_t>(vhInvoke<int>(nat::GET_CLOCK_SECONDS)) : 0;
            }
            out.extraFlags = extraFlags;
            out.weatherHash = g_cachedWeatherHash;
            out.weatherNext = g_cachedWeatherNext;
            out.weatherBlend = g_cachedWeatherBlend;
            out.moveSpeed = localMoveSpeed;
            out.vehForwardSpeed = vehFwdSpeed;
            out.vehSteer = vehSteerOut;
            out.weaponHash = localWeaponHash;
            out.actionFlags = actFlags;
            out.vehNetId = myVehNetId;
            out.inServerWorld = g_swActive ? 1 : 0;
            {
                std::lock_guard<std::mutex> lk(g_cfgMutex);
                strncpy_s(out.nickname, g_cfg.nickname, sizeof(out.nickname) - 1);
            }
            {
                std::lock_guard<std::mutex> lk(g_netMutex);
                g_localOutState = out;
                g_hasLocalOutState = true;
            }

            StateSample prevS, currS;
            PktWorld remoteWorldCopy{};
            ULONGLONG remoteWorldMs = 0;
            bool hasRemoteWorld = false;
            {
                std::lock_guard<std::mutex> lk(g_netMutex);
                prevS = g_remotePrev;
                currS = g_remoteCurr;
                if (g_hasRemoteWorld) {
                    remoteWorldCopy = g_remoteWorld;
                    remoteWorldMs = g_remoteWorldRecvMs;
                    hasRemoteWorld = true;
                }
            }

            float remoteDist = 0.0f;
            bool hasRemotePos = false;
            Vector3 interpPos{};
            bool showRidePrompt = false;
            std::string dropPrompt;

            static Vector3 s_smoothPos{};
            static float s_smoothHead = 0.0f;
            static bool s_hasSmooth = false;
            static ULONGLONG s_lastSmoothMs = 0;

            if (peerConn && currS.valid) {
                hasRemotePos = true;
                float interpHead = currS.pkt.heading;
                Vector3 currPos{currS.pkt.pos[0], currS.pkt.pos[1], currS.pkt.pos[2], 0.0f};
                Vector3 currVel{currS.pkt.vel[0], currS.pkt.vel[1], currS.pkt.vel[2], 0.0f};

                if (prevS.valid && DistVec({prevS.pkt.pos[0], prevS.pkt.pos[1], prevS.pkt.pos[2], 0.0f}, currPos) < 40.0f) {
                    float span = static_cast<float>(std::max<ULONGLONG>(16, currS.recvMs - prevS.recvMs));
                    float alpha = static_cast<float>(nowMs - currS.recvMs) / span;
                    if (alpha <= 1.0f) {
                        alpha = std::max(0.0f, alpha);
                        interpPos.x = prevS.pkt.pos[0] + (currPos.x - prevS.pkt.pos[0]) * alpha;
                        interpPos.y = prevS.pkt.pos[1] + (currPos.y - prevS.pkt.pos[1]) * alpha;
                        interpPos.z = prevS.pkt.pos[2] + (currPos.z - prevS.pkt.pos[2]) * alpha;
                        interpHead = LerpAngleRad(prevS.pkt.heading, currS.pkt.heading, alpha);
                    } else {
                        float extra = std::min(0.08f, static_cast<float>(nowMs - currS.recvMs - static_cast<ULONGLONG>(span)) / 1000.0f);
                        interpPos.x = currPos.x + currVel.x * extra;
                        interpPos.y = currPos.y + currVel.y * extra;
                        interpPos.z = currPos.z + currVel.z * extra;
                    }
                } else {
                    interpPos = currPos;
                }

                if (!s_hasSmooth || DistVec(s_smoothPos, interpPos) > 35.0f) {
                    s_smoothPos = interpPos;
                    s_smoothHead = interpHead;
                    s_hasSmooth = true;
                    s_lastSmoothMs = nowMs;
                } else {
                    float dtSec = std::min(0.1f, static_cast<float>(nowMs - s_lastSmoothMs) / 1000.0f);
                    s_lastSmoothMs = nowMs;
                    float blend = 1.0f - std::exp(-dtSec * 20.0f);
                    s_smoothPos.x += (interpPos.x - s_smoothPos.x) * blend;
                    s_smoothPos.y += (interpPos.y - s_smoothPos.y) * blend;
                    s_smoothPos.z += (interpPos.z - s_smoothPos.z) * blend;
                    s_smoothHead = LerpAngleRad(s_smoothHead, interpHead, blend);
                    interpPos = s_smoothPos;
                    interpHead = s_smoothHead;
                }

                remoteDist = DistVec(myPos, interpPos);
                UpdateRemoteBlip(interpPos, currS.pkt.vehNetId != 0 || currS.pkt.inVehicle != 0);

                // Teleport-to-friend
                if (g_wantTeleport.exchange(false)) {
                    float lateral = (currS.pkt.inVehicle || inVeh) ? 6.0f : 3.5f;
                    Vector3 dst = SideBySidePos(currPos, currS.pkt.heading, lateral);
                    TeleportSafe(trackEnt, dst, currS.pkt.heading);
                    Notify("Arkadasinin yanina isinlandin!");
                }

                // Natural [F] Passenger Boarding prompt & Menu Row 8
                if (!inVeh && currS.pkt.vehNetId != 0 && !g_menuOpen.load()) {
                    NetVeh* nv = FindNetVehById(currS.pkt.vehNetId);
                    if (nv && nv->ent.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, nv->ent)) {
                        Vector3 vp = vhInvoke<Vector3>(nat::GET_ENTITY_COORDS, nv->ent, FALSE);
                        if (DistVec(myPos, vp) <= 5.0f) {
                            showRidePrompt = true;
                            bool fDown = (GetAsyncKeyState('F') & 0x8000) != 0;
                            if (fDown && !g_fWasDown) g_wantRideFriend.store(true);
                            g_fWasDown = fDown;
                        } else {
                            g_fWasDown = false;
                        }
                    } else g_fWasDown = false;
                } else g_fWasDown = false;

                if (g_wantRideFriend.exchange(false)) {
                    if (currS.pkt.vehNetId == 0) {
                        SetBanner("Arkadasin su an bir aracta degil!");
                    } else {
                        NetVeh* nv = FindNetVehById(currS.pkt.vehNetId);
                        if (nv && nv->ent.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, nv->ent)) {
                            if (g_caps.canVehLock) vhInvoke<void>(nat::SET_VEHICLE_DOORS_LOCKED, nv->ent, 1);
                            int freeSeat = FindFreePassengerSeat(nv->ent, g_caps.canSeatCheck, g_caps.canMaxPass);
                            SeatPedSafe(myPed, nv->ent, freeSeat, g_caps.canSetIntoV);
                            Notify("Arkadasinin arabasina bindin!");
                        } else {
                            Vector3 dst = SideBySidePos(currPos, currS.pkt.heading, 6.0f);
                            TeleportSafe(myPed, dst, currS.pkt.heading);
                            g_pendingRideUntilMs = nowMs + 4500;
                            Notify("Arkadasinin arabasina geciliyor...");
                        }
                    }
                }

                if (g_pendingRideUntilMs != 0) {
                    if (nowMs > g_pendingRideUntilMs) g_pendingRideUntilMs = 0;
                    else if (currS.pkt.vehNetId != 0) {
                        NetVeh* nv = FindNetVehById(currS.pkt.vehNetId);
                        if (nv && nv->ent.valid() && vhInvoke<bool>(nat::DOES_ENTITY_EXIST, nv->ent)) {
                            int freeSeat = FindFreePassengerSeat(nv->ent, g_caps.canSeatCheck, g_caps.canMaxPass);
                            SeatPedSafe(myPed, nv->ent, freeSeat, g_caps.canSetIntoV);
                            g_pendingRideUntilMs = 0;
                            Notify("Arkadasinin arabasina bindin!");
                        }
                    }
                }

                bool pedOk = false;
                Vector3 rawTag = UpdateRemotePed(myPed, currS, interpPos, currVel, interpHead,
                                                 nowMs, wantPvp, remoteDist, pedOk);

                if (!g_hasSmoothTagPos || DistVec(g_smoothTagPos, rawTag) > 6.0f) {
                    g_smoothTagPos = rawTag;
                    g_hasSmoothTagPos = true;
                } else {
                    float a = 1.0f - std::exp(-dtTick * 14.0f);
                    g_smoothTagPos.x += (rawTag.x - g_smoothTagPos.x) * a;
                    g_smoothTagPos.y += (rawTag.y - g_smoothTagPos.y) * a;
                    g_smoothTagPos.z += (rawTag.z - g_smoothTagPos.z) * a;
                }

                ProcessSharedDrops(myPed, myPos, inVeh, localWeaponHash, netMode, peerConn, nowMs, dropPrompt);

                if (g_swActive) {
                    UpdateSharedWorldLiving(myPed, myVeh, myPos, currS, interpPos, remoteDist,
                                            netMode, nowMs, remoteWorldCopy, remoteWorldMs, hasRemoteWorld);

                    bool deadNow = vhInvoke<bool>(nat::IS_ENTITY_DEAD, myPed);
                    if (g_prevDead && !deadNow) g_respawnAtMs = nowMs + 2000;
                    g_prevDead = deadNow;
                    if (g_respawnAtMs != 0 && nowMs >= g_respawnAtMs) {
                        g_respawnAtMs = 0;
                        Vector3 spPos = (netMode == MODE_CLIENT) ? SideBySidePos(g_swSpawn, g_swHeading, 3.0f) : g_swSpawn;
                        TeleportSafe(myPed, spPos, g_swHeading);
                    }
                } else {
                    ClearSyncedWorld();
                }
            } else {
                s_hasSmooth = false;
                g_clockSyncedOnce = false;
                g_hasSmoothTagPos = false;
                g_fWasDown = false;
                g_jWasDown = false;
                g_eWasDown = false;
                if (g_remoteBlip != 0) { RemoveBlipSafe(g_remoteBlip); g_remoteBlipMode = -1; }
                ClearSyncedWorld();
                ClearAllDrops();
                if (netMode == MODE_HOST) {
                    std::lock_guard<std::mutex> lk(g_netMutex);
                    g_hasLocalWorld = false;
                }
            }

            bool screenHidden = (g_caps.canFadeCheck && vhInvoke<BOOL>(nat::IS_SCREEN_FADED_OUT) != FALSE) ||
                                (g_caps.canSwitchCheck && vhInvoke<BOOL>(nat::IS_PLAYER_SWITCH_IN_PROGRESS) != FALSE);
            if (!screenHidden) {
                DrawMenuAndHud(peerConn, remoteDist,
                               currS.valid ? currS.pkt.health : 100,
                               currS.valid ? currS.pkt.maxHealth : 100,
                               hasRemotePos && g_hasSmoothTagPos, g_smoothTagPos, remoteDist < 400.0f,
                               showRidePrompt, dropPrompt.empty() ? nullptr : dropPrompt.c_str());
            }
        } catch (...) {
            Logf("KozmosCoop v6: Caught unexpected exception in script tick (recovered safely)");
        }
        g_scriptWait(0);
    }

    ApplyClientPopulationSuppression(false);
    if (g_caps.canNoRandomCops) vhInvoke<void>(nat::SET_CREATE_RANDOM_COPS, TRUE);
    if (g_weatherModified && g_caps.canClearWeather) vhInvoke<void>(nat::CLEAR_WEATHER_TYPE_PERSIST);
    ResetSessionState();
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_thisModule = hModule;
        DisableThreadLibraryCalls(hModule);

        InitIniPath();
        LoadConfig();
        g_localIpsText = DetectLocalIps();

        HMODULE vh = GetModuleHandleA("ViceHook.dll");
        if (vh) {
            g_scriptRegister     = reinterpret_cast<FnScriptRegister>(GetProcAddress(vh, "scriptRegister"));
            g_scriptUnregister   = reinterpret_cast<FnScriptUnregister>(GetProcAddress(vh, "scriptUnregister"));
            g_scriptWait         = reinterpret_cast<FnScriptWait>(GetProcAddress(vh, "scriptWait"));
            g_nativeInit         = reinterpret_cast<FnNativeInit>(GetProcAddress(vh, "nativeInit"));
            g_nativePush64       = reinterpret_cast<FnNativePush64>(GetProcAddress(vh, "nativePush64"));
            g_nativeCall         = reinterpret_cast<FnNativeCall>(GetProcAddress(vh, "nativeCall"));
            g_nativeExists       = reinterpret_cast<FnNativeExists>(GetProcAddress(vh, "nativeExists"));
            g_keyboardRegister   = reinterpret_cast<FnKeyboardRegister>(GetProcAddress(vh, "keyboardHandlerRegister"));
            g_keyboardUnregister = reinterpret_cast<FnKeyboardUnregister>(GetProcAddress(vh, "keyboardHandlerUnregister"));
            g_blockGameInput     = reinterpret_cast<FnBlockGameInput>(GetProcAddress(vh, "blockGameInput"));
            g_drawRect           = reinterpret_cast<FnDrawRect>(GetProcAddress(vh, "drawRect"));
            g_drawText           = reinterpret_cast<FnDrawText>(GetProcAddress(vh, "drawText"));
            g_createTexture      = reinterpret_cast<FnCreateTexture>(GetProcAddress(vh, "createTexture"));
            g_drawImage          = reinterpret_cast<FnDrawImage>(GetProcAddress(vh, "drawImage"));
            g_showNotification   = reinterpret_cast<FnShowNotification>(GetProcAddress(vh, "showNotification"));
            g_spawnVehicle       = reinterpret_cast<FnSpawnVehicle>(GetProcAddress(vh, "spawnVehicle"));
            g_spawnPed           = reinterpret_cast<FnSpawnPed>(GetProcAddress(vh, "spawnPed"));
            g_logLine            = reinterpret_cast<FnLogLine>(GetProcAddress(vh, "logLine"));

            if (g_keyboardRegister) g_keyboardRegister(OnKeyEvent);
            if (g_scriptRegister && g_scriptWait) g_scriptRegister(hModule, ScriptMain);
            Logf("KozmosCoop v6: Loaded (F2 menu, Living Shared World, Outfits, Drops, Damage Sync, IP: %s)", g_localIpsText.c_str());
        }

        HANDLE hNet = CreateThread(nullptr, 0, NetworkThreadProc, nullptr, 0, nullptr);
        if (hNet) CloseHandle(hNet);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true);
        kozmos_bus::setOverlayOpen(kozmos_bus::OVL_COOP, false);
        if (g_keyboardUnregister) {
            g_keyboardUnregister(OnKeyEvent);
            g_keyboardUnregister = nullptr;
        }
        if (g_scriptUnregister && g_thisModule) {
            g_scriptUnregister(g_thisModule);
            g_scriptUnregister = nullptr;
        }
    }
    return TRUE;
}
