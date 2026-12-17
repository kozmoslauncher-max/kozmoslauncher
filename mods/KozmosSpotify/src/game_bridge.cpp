#include "game_bridge.h"
#include "user_data.h"

#include "../../KozmosMenu/sdk/vicehook/inc/main.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <unordered_map>

namespace kzmusic {

namespace {

// Verified GTA VI (1.0.2.1) natives
constexpr uint64_t kNatPlayerPedId            = 0x6471F11FF69D8A77ull;
constexpr uint64_t kNatDoesEntityExist        = 0xD1F0E9882BD42914ull;
constexpr uint64_t kNatIsEntityDead           = 0x18AFB44582A4E077ull;
constexpr uint64_t kNatIsPedInAnyVehicle      = 0xE2DA35F466854298ull;
constexpr uint64_t kNatIsMobilePhoneTask      = 0x7D0DA88AD501AD08ull;
constexpr uint64_t kNatGetGameTimer           = 0x582C0998B0981713ull;
constexpr uint64_t kNatIsAnySpeechPlaying     = 0xA05C61368D6F8DCAull;
constexpr uint64_t kNatIsScriptedConvPlaying  = 0xD099E30AE1338986ull;
constexpr uint64_t kNatIsControlPressed       = 0x6A8DA5B50C5DE432ull;
constexpr uint64_t kNatIsPedMale              = 0x8B7745B99260A055ull;
constexpr uint64_t kNatWearNative             = 0x33E80177B03DA5B6ull;
constexpr uint64_t kNatTakeOffNative          = 0xD91AA37E72B91618ull;

// Verified GTA VI (1.0.2.1) DataBinding natives & path hash resolver
constexpr uint64_t kNatDbReadBool   = 0x92832914A11042B4ull;
constexpr uint64_t kNatDbReadInt    = 0x7DA68AEDA8F87B28ull;
constexpr uint64_t kDbMgrPtrRva     = 0x09E24970ull;
constexpr uint64_t kDbHashPathRva   = 0x01541560ull;
const uint8_t kDbHashPathSig[]      = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xC7, 0x02, 0x00, 0x00, 0x00, 0x00};
using DbHashPathFn = void(__fastcall*)(uint32_t rootHash, uint32_t* outHandle, const uint32_t* hashes, uint64_t count);

// Verified GTA VI (1.0.2.1) radio natives & direct emitter tuner
constexpr uint64_t kNatGetPlayerRadioIndex     = 0x3F95236C1750883Bull;
constexpr uint64_t kNatGetNumUnlockedRadios    = 0xAF1FE2180E9DF134ull;
constexpr uint64_t kNatGetRadioStationNameHash = 0xFB9357464D7135EAull;
constexpr uint64_t kNatTurnOffPlayerRadio      = 0xCCF4C8D984F88D22ull;
constexpr uint64_t kNatTurnOffPortableRadio    = 0x40AAB1CCD2216464ull;
constexpr uint32_t kHashRadioOff               = 0x077E9145u; // joaat("off")

constexpr uint64_t kRadioEntityPtrRva    = 0x0AB5CDF8ull;
constexpr uint64_t kGetPlayerEmitterRva  = 0x00643DB0ull;
constexpr uint64_t kEmitterSetStationRva = 0x02432610ull;

const uint8_t kGetPlayerEmitterSig[]  = {0x56, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x89, 0xD3};
const uint8_t kEmitterSetStationSig[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x60};

using GetPlayerEmitterFn  = uint64_t(__fastcall*)(uint64_t, uint8_t);
using EmitterSetStationFn = void(__fastcall*)(uint64_t, uint32_t, uint32_t, uint8_t);

// MetaPed 1.0.2.1 constants
constexpr uint32_t kGameStamp    = 1794606036u;
constexpr uint32_t kImageSize    = 0x0B06D000u;
constexpr uint64_t kResolveRva   = 0x0526E340ull;
constexpr uint64_t kMetaRva      = 0x00FE83B0ull;
constexpr uint64_t kRemoveRva    = 0x027AB720ull;
constexpr uint64_t kKeyRva       = 0x01A67930ull;
constexpr uint64_t kResidentRva  = 0x019E4DD0ull;
constexpr uint64_t kRequestRva   = 0x007A0E80ull;
constexpr uint32_t kEcsOff       = 0x9Cu;
constexpr uint32_t kCountOff     = 0x160u;
constexpr uint32_t kBlocksOff    = 0x168u;
constexpr uint32_t kEntrySize    = 0x28u;
constexpr uint32_t kCatOff       = 0x54u;
constexpr uint32_t kModelInfoOff = 0x20u;
constexpr uint32_t kGenderOff    = 0x264u;
constexpr uint32_t kGenderOther  = 0xF6A70676u;
constexpr uint32_t kMaxComp      = 512u;
constexpr uint8_t  kRemoveFlags  = 0x1Du;

constexpr uint32_t kCatHeadphones      = 0xBCC9A791u;
constexpr uint32_t kCatAltHeadphones   = 0xC721C2ABu;
constexpr uint32_t kCatProxyHeadphones = 0x29972BF5u;

// Gender-matched Clef Headphones & Earbuds hashes from wardrobe catalog (gender=2 Female, gender=1 Male)
constexpr uint32_t kFemaleHeadphones[] = {
    0x58A3096Fu, // Clef Headphones Red (Female - Lucia)
    0xFD5152D1u, // Clef Headphones Black (Female)
    0xC645E4BBu, // Clef Headphones Green (Female)
    0xB45840E0u, // Clef Headphones Purple (Female)
    0x2B6BA4B2u, // Clef Earbuds Black (Female)
};
constexpr uint32_t kMaleHeadphones[] = {
    0xDE6DE310u, // Clef Headphones Black (Male - Jason)
    0x6CE98009u, // Clef Headphones Red (Male)
    0x397E1933u, // Clef Headphones Green (Male)
    0xAC1F7E74u, // Clef Headphones Purple (Male)
    0x4389A18Cu, // Clef Earbuds Black (Male)
};

const uint8_t kResolveSig[]  = {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8};
const uint8_t kMetaSig[]     = {0x89, 0xC8, 0x25, 0x00, 0x00, 0x3E, 0x00, 0x3D, 0x00, 0x00, 0x06, 0x00};
const uint8_t kRemoveSig[]   = {0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x85, 0xC9};
const uint8_t kKeySig[]      = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x44, 0x89, 0xC0};
const uint8_t kResidentSig[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0x48, 0x8D, 0x7C, 0x24, 0x20};
const uint8_t kRequestSig[]  = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x78, 0x4C, 0x89, 0xC8};

struct Slice { const uint32_t* cats; uint32_t count; uint32_t res; };
struct Delegate { const void* ctx; uint64_t invoke, copy, destroy; };
using ResolveFn  = uint64_t(__fastcall*)(const void*);
using MetaFn     = uint64_t(__fastcall*)(uint32_t);
using RemoveFn   = void(__fastcall*)(uint64_t, const Slice*, void*, uint8_t);
using KeyFn      = uint8_t*(__fastcall*)(uint8_t*, uint32_t, uint32_t, uint32_t);
using ResidentFn = uint8_t(__fastcall*)(const uint8_t*);
using RequestFn  = void*(__fastcall*)(uint8_t*, const uint8_t*, uint32_t, const float*, const Delegate*, const Delegate*);

uint64_t g_base = 0;
int g_metaOk = 0;  // 0=unchecked, 1=ready, -1=unsupported
int g_radioOk = 0; // 0=unchecked, 1=ready, -1=unsupported
bool g_faulted = false;
bool g_radioFaulted = false;

static bool Readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi{};
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000) {
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) ||
            mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
            !(mi.Protect & 0xEE)) {
            return false;
        }
    }
    return true;
}

static bool SameSig(uint64_t rva, const uint8_t* sig, size_t n) {
    return Readable(g_base + rva, n) && memcmp(reinterpret_cast<const void*>(g_base + rva), sig, n) == 0;
}

static bool CheckMetaSupport() {
    if (g_faulted) return false;
    if (g_metaOk != 0) return g_metaOk > 0;
    g_metaOk = -1;
    g_base = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_base || !Readable(g_base, 0x400)) return false;
    uint32_t pe = 0, stamp = 0, size = 0;
    memcpy(&pe, reinterpret_cast<const void*>(g_base + 0x3C), 4);
    if (pe < 0x40 || pe > 0x1000 || !Readable(g_base + pe, 0x60)) return false;
    memcpy(&stamp, reinterpret_cast<const void*>(g_base + pe + 8), 4);
    memcpy(&size, reinterpret_cast<const void*>(g_base + pe + 0x18 + 0x38), 4);
    if (stamp != kGameStamp || size != kImageSize) return false;
    if (!SameSig(kResolveRva, kResolveSig, sizeof(kResolveSig)) ||
        !SameSig(kMetaRva, kMetaSig, sizeof(kMetaSig)) ||
        !SameSig(kRemoveRva, kRemoveSig, sizeof(kRemoveSig)) ||
        !SameSig(kKeyRva, kKeySig, sizeof(kKeySig)) ||
        !SameSig(kResidentRva, kResidentSig, sizeof(kResidentSig)) ||
        !SameSig(kRequestRva, kRequestSig, sizeof(kRequestSig)) ||
        !nativeExists(kNatWearNative)) {
        return false;
    }
    g_metaOk = 1;
    return true;
}

static bool CheckRadioSupport() {
    if (g_radioFaulted) return false;
    if (g_radioOk != 0) return g_radioOk > 0;
    g_radioOk = -1;
    if (!g_base) g_base = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_base || !Readable(g_base, 0x400)) return false;
    uint32_t pe = 0, stamp = 0, size = 0;
    memcpy(&pe, reinterpret_cast<const void*>(g_base + 0x3C), 4);
    if (pe < 0x40 || pe > 0x1000 || !Readable(g_base + pe, 0x60)) return false;
    memcpy(&stamp, reinterpret_cast<const void*>(g_base + pe + 8), 4);
    memcpy(&size, reinterpret_cast<const void*>(g_base + pe + 0x18 + 0x38), 4);
    if (stamp != kGameStamp || size != kImageSize) return false;
    if (!SameSig(kGetPlayerEmitterRva, kGetPlayerEmitterSig, sizeof(kGetPlayerEmitterSig)) ||
        !SameSig(kEmitterSetStationRva, kEmitterSetStationSig, sizeof(kEmitterSetStationSig)) ||
        !Readable(g_base + kRadioEntityPtrRva, 8)) {
        return false;
    }
    g_radioOk = 1;
    return true;
}

static bool GuardedTunePlayerRadio(uint32_t stationHash, bool immediate) {
    if (!CheckRadioSupport()) return false;
    __try {
        if (!Readable(g_base + kRadioEntityPtrRva, 8)) return false;
        uint64_t radioEnt = *reinterpret_cast<const uint64_t*>(g_base + kRadioEntityPtrRva);
        if (!radioEnt || !Readable(radioEnt, 0x1000)) return false;
        uint64_t emitter = reinterpret_cast<GetPlayerEmitterFn>(g_base + kGetPlayerEmitterRva)(radioEnt, 1);
        if (!emitter || !Readable(emitter, 0x400)) return false;
        reinterpret_cast<EmitterSetStationFn>(g_base + kEmitterSetStationRva)(
            emitter, 8u, stationHash, immediate ? 1u : 0u);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_radioFaulted = true;
        return false;
    }
}

static uint32_t JoaatLower(const char* s) {
    uint32_t h = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
        unsigned char c = *p;
        if (c >= 'A' && c <= 'Z') c = c + ('a' - 'A');
        h += c;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

static std::string ResolveRadioDisplayName(uint32_t hash, int index) {
    if (hash == 0 || hash == kHashRadioOff) return "Kapalı";
    static const std::unordered_map<uint32_t, const char*>& table = []() -> const std::unordered_map<uint32_t, const char*>& {
        static std::unordered_map<uint32_t, const char*> map;
        auto add = [&](const char* display, const std::initializer_list<const char*>& keys) {
            for (const char* k : keys) {
                map[JoaatLower(k)] = display;
            }
        };
        add("Flash FM",              {"flash_fm", "radio_flash_fm", "radio_01_flash_fm", "flashfm", "radio_flash"});
        add("V-Rock",                {"v_rock", "radio_v_rock", "radio_02_v_rock", "vrock"});
        add("Emotion 98.3",          {"emotion", "radio_emotion", "emotion_98_3", "radio_emotion_98_3"});
        add("Vice City FM",          {"vice_city_fm", "radio_vice_city_fm", "vicecityfm"});
        add("VCRR",                  {"vcrr", "radio_vcrr", "vice_city_record_radio"});
        add("Honey FM",              {"honey_fm", "radio_honey_fm", "honeyfm"});
        add("Dirty South Classics",  {"dirty_south_classics", "radio_dirty_south_classics"});
        add("The Chamber",           {"the_chamber", "radio_the_chamber"});
        add("Cocoteo FM",            {"cocoteo_fm", "radio_cocoteo_fm", "cocoteo"});
        add("Radio La Ola",          {"radio_la_ola", "la_ola", "la_ola_fm"});
        add("Back Country Radio",    {"back_country_radio", "radio_back_country", "back_country"});
        add("Gloriana Blues",        {"gloriana_blues_radio", "radio_gloriana_blues", "gloriana_blues"});
        add("Leonida Jazz Radio",    {"leonida_jazz_radio", "radio_leonida_jazz", "leonida_jazz"});
        add("Symphony FM",           {"symphony_fm", "radio_symphony_fm"});
        add("Stockyard FM",          {"stockyard_fm", "radio_stockyard_fm"});
        add("Kaleidoscope FM",       {"kaleidoscope_fm", "radio_kaleidoscope", "kaleidoscope"});
        add("CircoLoco Radio",       {"circoloco", "radio_circoloco", "circoloco_radio"});
        add("Worldwide FM",          {"wwfm", "worldwide_fm", "radio_worldwide_fm", "radio_wwfm"});
        add("On-U Sound",            {"radio_on_u", "on_u", "on_u_sound"});
        add("Afrobeats & Highlife",  {"african", "radio_afrobank_fm", "afrobank_fm", "afrobeats"});
        add("Mudclub Radio",         {"mudclub", "radio_mudclub", "mud_club"});
        add("The Wipe",              {"the_wipe", "radio_the_wipe"});
        add("WKTT Talk Radio",       {"wktt", "radio_wktt", "wktt_radio"});
        add("Haitian Mixtape",       {"haitian_mixtape", "audio_mix_haitian", "radio_haitian"});
        add("Club & Nightlife Mix",  {"club_joh_tracks", "audio_mix_joh_01"});
        add("The Vault Mix",         {"rusty_anchor_jukebox", "audio_mix_the_vault"});
        add("DJ Mixes",              {"dj_mixes_giorgios_apartment", "audio_mix_vyb_01"});
        add("Drunk Kings Podcast",   {"audio_podcast_drunk_kings", "podcast_drunk_kings", "drunk_kings"});
        add("Early AF Podcast",      {"audio_podcast_early_af", "podcast_early_af", "early_af"});
        add("Final Act Podcast",     {"audio_podcast_final_act", "podcast_final_act", "final_act"});
        add("FMM Podcast",           {"audio_podcast_fmm", "podcast_fmm"});
        add("Safe Trap Podcast",     {"audio_podcast_the_safe_trap", "podcast_safetrap", "the_safe_trap"});
        add("Vice City True Stories",{"audio_podcast_vc_true_stories", "podcast_vc_true_stories"});
        return map;
    }();
    auto it = table.find(hash);
    if (it != table.end()) return it->second;
    return "GTA VI İstasyon #" + std::to_string(index + 1);
}

static uint32_t JoaatRaw(const char* s) {
    uint32_t h = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
        h += *p;
        h += (h << 10);
        h ^= (h >> 6);
    }
    h += (h << 3);
    h ^= (h >> 11);
    h += (h << 15);
    return h;
}

static int g_dbOk = 0;
static bool g_dbFaulted = false;
static bool g_dbLoggedOnce = false;

static bool CheckDbSupport() {
    if (g_dbFaulted) return false;
    if (g_dbOk != 0) return g_dbOk > 0;
    g_dbOk = -1;
    if (!g_base) g_base = reinterpret_cast<uint64_t>(getGameBase());
    if (!g_base || !Readable(g_base, 0x400)) return false;
    uint32_t pe = 0, stamp = 0, size = 0;
    memcpy(&pe, reinterpret_cast<const void*>(g_base + 0x3C), 4);
    if (pe < 0x40 || pe > 0x1000 || !Readable(g_base + pe, 0x60)) return false;
    memcpy(&stamp, reinterpret_cast<const void*>(g_base + pe + 8), 4);
    memcpy(&size, reinterpret_cast<const void*>(g_base + pe + 0x18 + 0x38), 4);
    if (stamp != kGameStamp || size != kImageSize) return false;
    if (!SameSig(kDbHashPathRva, kDbHashPathSig, sizeof(kDbHashPathSig)) ||
        !Readable(g_base + kDbMgrPtrRva, 8) ||
        !nativeExists(kNatDbReadBool) || !nativeExists(kNatDbReadInt)) {
        return false;
    }
    g_dbOk = 1;
    return true;
}

static int GuardedComputeDbHandle(uint32_t hContainer, uint32_t hField) {
    if (!CheckDbSupport()) return 0;
    __try {
        if (!Readable(g_base + kDbMgrPtrRva, 8)) return 0;
        uint64_t mgr = *reinterpret_cast<const uint64_t*>(g_base + kDbMgrPtrRva);
        if (!mgr || !Readable(mgr + 0x4A8, 4)) return 0;
        uint32_t root = *reinterpret_cast<const uint32_t*>(mgr + 0x4A8);
        uint32_t hashes[3] = {root, hContainer, hField};
        uint32_t outH = 0;
        reinterpret_cast<DbHashPathFn>(g_base + kDbHashPathRva)(root, &outH, hashes, 3ull);
        return static_cast<int>(outH);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_dbFaulted = true;
        return 0;
    }
}

static int GuardedComputeDbPath4(uint32_t h1, uint32_t h2, uint32_t h3) {
    if (!CheckDbSupport()) return 0;
    __try {
        if (!Readable(g_base + kDbMgrPtrRva, 8)) return 0;
        uint64_t mgr = *reinterpret_cast<const uint64_t*>(g_base + kDbMgrPtrRva);
        if (!mgr || !Readable(mgr + 0x4A8, 4)) return 0;
        uint32_t root = *reinterpret_cast<const uint32_t*>(mgr + 0x4A8);
        uint32_t hashes[4] = {root, h1, h2, h3};
        uint32_t outH = 0;
        reinterpret_cast<DbHashPathFn>(g_base + kDbHashPathRva)(root, &outH, hashes, 4ull);
        return static_cast<int>(outH);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_dbFaulted = true;
        return 0;
    }
}

static bool NatDbReadBool(int h) {
    if (h == 0 || !nativeExists(kNatDbReadBool)) return false;
    nativeInit(kNatDbReadBool);
    nativePush64(static_cast<uint64_t>(uint32_t(h)));
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static int NatDbReadInt(int h) {
    if (h == 0 || !nativeExists(kNatDbReadInt)) return 0;
    nativeInit(kNatDbReadInt);
    nativePush64(static_cast<uint64_t>(uint32_t(h)));
    uint64_t* r = nativeCall();
    return r ? static_cast<int>(r[0] & 0xFFFFFFFFull) : 0;
}

static bool NatBool1E(uint64_t id, const Entity& e);

static bool NatIsPedMale(const Entity& ped) {
    if (!nativeExists(kNatIsPedMale)) return true;
    return NatBool1E(kNatIsPedMale, ped);
}

static int GuardedGetPedGender(uint64_t ped, const Entity& pedEnt) {
    __try {
        if (ped && Readable(ped + kModelInfoOff, 8)) {
            uint64_t mi = *reinterpret_cast<const uint64_t*>(ped + kModelInfoOff);
            if (mi && Readable(mi + kGenderOff, 4)) {
                uint32_t h = *reinterpret_cast<const uint32_t*>(mi + kGenderOff);
                return (h != 0 && h != kGenderOther) ? 1 : 0;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
    }
    return NatIsPedMale(pedEnt) ? 1 : 0;
}

static uint64_t GuardedResolve(uint64_t a, uint64_t b) {
    alignas(16) uint64_t ref[2] = {a, b};
    __try {
        return reinterpret_cast<ResolveFn>(g_base + kResolveRva)(ref);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return 0;
    }
}

static uint64_t GuardedMeta(uint32_t ecs) {
    __try {
        return reinterpret_cast<MetaFn>(g_base + kMetaRva)(ecs);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return 0;
    }
}

static bool GuardedHasHeadphoneCat(uint64_t meta) {
    __try {
        if (!Readable(meta + kCountOff, 16)) return false;
        uint32_t count = *reinterpret_cast<const uint32_t*>(meta + kCountOff);
        if (count > kMaxComp) return false;
        for (uint32_t i = 0; i < count; ++i) {
            uint64_t blkAddr = meta + kBlocksOff + (i / 3) * 8;
            if (!Readable(blkAddr, 8)) return false;
            uint64_t blk = *reinterpret_cast<const uint64_t*>(blkAddr);
            if (!blk) continue;
            uint64_t ent = blk + (i % 3) * kEntrySize;
            if (!Readable(ent, 8)) return false;
            uint64_t def = *reinterpret_cast<const uint64_t*>(ent);
            if (!def || !Readable(def + kCatOff, 4)) continue;
            uint32_t cat = *reinterpret_cast<const uint32_t*>(def + kCatOff);
            if (cat == kCatHeadphones || cat == kCatAltHeadphones || cat == kCatProxyHeadphones) {
                return true;
            }
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return false;
    }
}

static int GuardedBuildKey(uint64_t ped, uint32_t item, uint8_t* outKey) {
    __try {
        if (!Readable(ped + kModelInfoOff, 8)) return 0;
        uint64_t mi = *reinterpret_cast<const uint64_t*>(ped + kModelInfoOff);
        if (!Readable(mi + kGenderOff, 4)) return 0;
        uint32_t h = *reinterpret_cast<const uint32_t*>(mi + kGenderOff);
        uint32_t gender = (h != 0 && h != kGenderOther) ? 1u : 0u;
        reinterpret_cast<KeyFn>(g_base + kKeyRva)(outKey, item, gender, 0u);
        outKey[10] = 0x0F;
        uint32_t got = 0;
        memcpy(&got, outKey, 4);
        return (got == item) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return -1;
    }
}

static int GuardedResident(const uint8_t* key) {
    __try {
        return reinterpret_cast<ResidentFn>(g_base + kResidentRva)(key) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return -1;
    }
}

static int GuardedRequest(const uint8_t* key) {
    alignas(16) uint8_t out[16] = {};
    alignas(16) float pos[4] = {};
    alignas(16) Delegate none[2] = {};
    __try {
        reinterpret_cast<RequestFn>(g_base + kRequestRva)(out, key, 0, pos, &none[0], &none[1]);
        return memcmp(out, key, 12) == 0 ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return -1;
    }
}

static bool GuardedRemoveCategories(uint64_t ped, const uint32_t* cats, uint32_t count) {
    Slice s{cats, count, 0};
    __try {
        reinterpret_cast<RemoveFn>(g_base + kRemoveRva)(ped, &s, nullptr, kRemoveFlags);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_faulted = true;
        return false;
    }
}

static Entity NatPlayerPedId() {
    nativeInit(kNatPlayerPedId);
    uint64_t* r = nativeCall();
    return r ? Entity{r[0], r[1]} : Entity{};
}

static bool NatBool1E(uint64_t id, const Entity& e) {
    nativeInit(id);
    nativePush64(e.a);
    nativePush64(e.b);
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static bool NatIsPedInAnyVehicle(const Entity& ped) {
    nativeInit(kNatIsPedInAnyVehicle);
    nativePush64(ped.a);
    nativePush64(ped.b);
    nativePush64(0);
    nativePush64(0);
    nativePush64(0);
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static bool NatIsMobilePhoneTask(const Entity& ped) {
    nativeInit(kNatIsMobilePhoneTask);
    nativePush64(ped.a);
    nativePush64(ped.b);
    nativePush64(1);
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static bool NatIsScriptedConvPlaying() {
    if (!nativeExists(kNatIsScriptedConvPlaying)) return false;
    nativeInit(kNatIsScriptedConvPlaying);
    nativePush64(0);
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static bool NatWearPiece(const Entity& ped, const uint8_t* key) {
    uint64_t lo = 0;
    uint32_t hi = 0;
    memcpy(&lo, key, 8);
    memcpy(&hi, key + 8, 4);
    nativeInit(kNatWearNative);
    nativePush64(ped.a);
    nativePush64(ped.b);
    nativePush64(lo);
    nativePush64(hi);
    nativePush64(1);
    uint64_t* r = nativeCall();
    return r && ((r[0] & 0xFFFFFFFFull) != 0);
}

static int NatGetPlayerRadioIndex() {
    if (!nativeExists(kNatGetPlayerRadioIndex)) return 255;
    nativeInit(kNatGetPlayerRadioIndex);
    uint64_t* r = nativeCall();
    return r ? int(r[0] & 0xFFFFFFFFull) : 255;
}

static int NatGetNumUnlockedRadios() {
    if (!nativeExists(kNatGetNumUnlockedRadios)) return 0;
    nativeInit(kNatGetNumUnlockedRadios);
    uint64_t* r = nativeCall();
    int c = r ? int(r[0] & 0xFFFFFFFFull) : 0;
    return (c > 0 && c <= 64) ? c : 0;
}

static uint32_t NatGetRadioStationNameHash(int idx) {
    if (!nativeExists(kNatGetRadioStationNameHash)) return 0;
    nativeInit(kNatGetRadioStationNameHash);
    nativePush64(static_cast<uint64_t>(idx));
    uint64_t* r = nativeCall();
    return r ? static_cast<uint32_t>(r[0] & 0xFFFFFFFFull) : 0;
}

static void NatTurnOffRadio(bool inVehicle, bool immediate) {
    if (nativeExists(kNatTurnOffPlayerRadio)) {
        nativeInit(kNatTurnOffPlayerRadio);
        nativePush64(immediate ? 1 : 0);
        nativeCall();
    }
    if (!inVehicle && nativeExists(kNatTurnOffPortableRadio)) {
        nativeInit(kNatTurnOffPortableRadio);
        nativePush64(immediate ? 1 : 0);
        nativeCall();
    }
    if (CheckRadioSupport() && NatGetPlayerRadioIndex() != 255) {
        GuardedTunePlayerRadio(kHashRadioOff, immediate);
    }
}

static int NatGetGameTimer() {
    if (!nativeExists(kNatGetGameTimer)) return -1;
    nativeInit(kNatGetGameTimer);
    uint64_t* r = nativeCall();
    return r ? int(r[0] & 0xFFFFFFFFull) : -1;
}

static int ParseVkName(const std::string& raw) {
    std::string s;
    for (char c : raw) if (!isspace(uint8_t(c))) s.push_back(char(tolower(uint8_t(c))));
    if (s == "tab") return VK_TAB;
    if (s == "q") return 'Q';
    if (s == "e") return 'E';
    if (s == "r") return 'R';
    if (s == "capslock") return VK_CAPITAL;
    if (s == "shift" || s == "lshift") return VK_LSHIFT;
    if (s == "ctrl" || s == "lctrl") return VK_LCONTROL;
    if (s == "alt" || s == "lalt") return VK_LMENU;
    if (s.size() == 1 && isalnum(uint8_t(s[0]))) return toupper(uint8_t(s[0]));
    return VK_TAB;
}

}  // namespace

void GameBridge::Initialize(const std::wstring& modRootDir) {
    m_modRoot = modRootDir;
    LoadWheelBinding(modRootDir);
    m_state.metaPedSupported = CheckMetaSupport();
    m_state.radioControlSupported = CheckRadioSupport();
}

void GameBridge::LoadWheelBinding(const std::wstring& modRootDir) {
    // Check sibling ..\vodka\bindings.ini for user's LB binding
    std::wstring ini = modRootDir + L"\\..\\vodka\\bindings.ini";
    FILE* f = _wfsopen(ini.c_str(), L"rb", _SH_DENYNO);
    if (!f) return;
    char buf[4096]{};
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    std::string content(buf);
    size_t pos = 0;
    while (pos < content.size()) {
        size_t nl = content.find('\n', pos);
        if (nl == std::string::npos) nl = content.size();
        std::string line = content.substr(pos, nl - pos);
        pos = nl + 1;
        if (line.rfind("LB", 0) == 0) {
            size_t eq = line.find('=');
            if (eq != std::string::npos) {
                std::string val = line.substr(eq + 1);
                size_t comma = val.find(',');
                if (comma != std::string::npos) val = val.substr(0, comma);
                m_wheelKeyVK = ParseVkName(val);
            }
        }
    }
}

void GameBridge::Update() {
    Entity ped = NatPlayerPedId();
    bool exists = ped.valid() && NatBool1E(kNatDoesEntityExist, ped);
    bool dead = exists && NatBool1E(kNatIsEntityDead, ped);
    m_state.gameReady = exists && !dead;
    m_state.metaPedSupported = CheckMetaSupport();
    m_state.radioControlSupported = CheckRadioSupport();

    if (!m_state.gameReady) {
        m_state.inVehicle = false;
        m_state.phoneOpen = false;
        m_state.pauseMenuOpen = false;
        m_state.wheelHeld = false;
        m_state.speechActive = false;
        return;
    }

    ULONGLONG nowMs = GetTickCount64();
    int gt = NatGetGameTimer();
    if (gt >= 0) {
        if (gt != m_lastGameTimer) {
            m_lastGameTimer = gt;
            m_lastGameTimerMs = nowMs;
            m_state.pauseMenuOpen = false;
        } else if (m_lastGameTimerMs > 0 && (nowMs - m_lastGameTimerMs) >= 180) {
            m_state.pauseMenuOpen = true;
        }
    } else {
        m_state.pauseMenuOpen = false;
    }

    m_state.inVehicle = NatIsPedInAnyVehicle(ped);
    m_state.phoneOpen = NatIsMobilePhoneTask(ped);

    bool sp = NatBool1E(kNatIsAnySpeechPlaying, ped) || NatIsScriptedConvPlaying();
    m_state.speechActive = sp;

    // Detect wheel hold (Tab / LB binding or Mouse3 or controller Left Shoulder)
    VhPad pad{};
    bool padLB = getPadState(&pad) && (pad.buttons & 0x0100 /* XINPUT_GAMEPAD_LEFT_SHOULDER */);
    bool keyLB = GameInViewSafe() && ((GetAsyncKeyState(m_wheelKeyVK) & 0x8000) != 0 ||
                                  (m_wheelMouse3 && (GetAsyncKeyState(VK_MBUTTON) & 0x8000) != 0));
    m_state.wheelHeld = (padLB || keyLB) && !m_state.phoneOpen;

    // Kulaklik durumu artik bellekten periyodik okunmuyor: o tarama oyunu her seferinde
    // 150-400 ms durduruyordu (play.log: 1,5 sn'de bir takilma). Durum, modun kendi
    // tak/cikar islemlerinden gelir; muzik zaten kulakliksiz da calar.
    m_state.wearingHeadphones = m_hpOn || m_virtualHpFallback;

    StepHeadphoneTask();
    UpdateRadioStateAndRequests();

    // Telefon: yalniz acik/kapali bilgisi (IS_MOBILE_PHONE_TASK native'i, ucuz).
    // Oyunun telefon arayuzu verisi (DataBinding) artik okunmuyor: o yoklama telefon
    // acikken her seferinde oyunu ~0.5 sn durduruyordu (play.log: telefon acilinca 4 FPS).
    m_state.phoneHomeKnown = false;
    m_state.phoneOnHomeScreen = m_state.phoneOpen;
    m_state.phoneFocusedIndex = -1;
}

void GameBridge::RefreshLiveStations(bool force) {
    ULONGLONG now = GetTickCount64();
    int count = NatGetNumUnlockedRadios();
    if (!force && count == m_state.liveRadioCount && !m_liveStations.empty() && (now - m_lastStationListMs) < 30000) {
        return;
    }
    m_lastStationListMs = now;

    std::vector<LiveRadioStation> built;
    built.reserve(size_t(count));
    for (int i = 0; i < count; ++i) {
        uint32_t h = NatGetRadioStationNameHash(i);
        if (h == 0 || h == kHashRadioOff) continue;
        LiveRadioStation st;
        st.index = i;
        st.hash = h;
        st.name = ResolveRadioDisplayName(h, i);
        built.push_back(std::move(st));
    }

    std::lock_guard<std::mutex> lk(m_radioMtx);
    m_liveStations = std::move(built);
    m_state.liveRadioCount = count;
}

void GameBridge::UpdateRadioStateAndRequests() {
    RefreshLiveStations(false);

    bool spotifyPlaying = false;
    bool autoResumeRadio = true;
    int pendingStep = 0;
    bool hasPendingHash = false;
    uint32_t pendingHash = 0;
    bool pendingToggleMute = false;
    std::vector<LiveRadioStation> stationsCopy;
    {
        std::lock_guard<std::mutex> lk(m_radioMtx);
        spotifyPlaying = m_spotifyPlaying;
        autoResumeRadio = m_autoResumeRadio;
        pendingStep = m_pendingRadioStep;
        m_pendingRadioStep = 0;
        hasPendingHash = m_hasPendingRadioHash;
        pendingHash = m_pendingRadioHash;
        m_hasPendingRadioHash = false;
        pendingToggleMute = m_pendingRadioToggleMute;
        m_pendingRadioToggleMute = false;
        stationsCopy = m_liveStations;
    }

    const ULONGLONG nowPoll = GetTickCount64();
    const bool needPoll = hasPendingHash || pendingToggleMute || (pendingStep != 0) ||
                          (spotifyPlaying != m_prevSpotifyPlaying) ||
                          (m_lastRadioPollMs == 0) || (nowPoll - m_lastRadioPollMs >= 250);
    if (!needPoll) return;
    m_lastRadioPollMs = nowPoll;

    int curIdx = NatGetPlayerRadioIndex();
    uint32_t curHash = 0;
    std::string curName = "Kapalı";
    if (curIdx >= 0 && curIdx != 255) {
        curHash = NatGetRadioStationNameHash(curIdx);
        if (curHash == 0 || curHash == kHashRadioOff) {
            curIdx = 255;
            curHash = 0;
        } else {
            curName = ResolveRadioDisplayName(curHash, curIdx);
        }
    } else {
        curIdx = 255;
    }

    // Handle explicit user commands from UI first
    if (hasPendingHash) {
        if (pendingHash == 0 || pendingHash == kHashRadioOff) {
            if (curIdx != 255 && curHash != 0) {
                m_savedRadioIdx = curIdx;
                m_savedRadioHash = curHash;
            }
            NatTurnOffRadio(m_state.inVehicle, true);
            if (m_hpAuto) { m_hpAuto = false; if (m_state.wearingHeadphones) RequestToggleHeadphones(); }
            curIdx = 255; curHash = 0; curName = "Kapalı";
        } else {
            // Yayan iken oyun radyosu icin kulaklik takilir; radyo kapaninca geri cikarilir.
            if (!m_state.canListen()) { RequestToggleHeadphones(); m_hpAuto = m_state.wearingHeadphones || m_state.headphonesBusy; }
            if (GuardedTunePlayerRadio(pendingHash, true)) {
                m_savedRadioHash = pendingHash;
                curHash = pendingHash;
                for (const auto& s : stationsCopy) {
                    if (s.hash == pendingHash) { curIdx = s.index; curName = s.name; m_savedRadioIdx = s.index; break; }
                }
            }
        }
        m_radioSuppressedByUs = false;
    } else if (pendingToggleMute) {
        if (curIdx != 255 && curHash != 0) {
            m_savedRadioIdx = curIdx;
            m_savedRadioHash = curHash;
            NatTurnOffRadio(m_state.inVehicle, true);
            if (m_hpAuto) { m_hpAuto = false; if (m_state.wearingHeadphones) RequestToggleHeadphones(); }
            curIdx = 255; curHash = 0; curName = "Kapalı";
        } else if (!stationsCopy.empty()) {
            uint32_t targetHash = (m_savedRadioHash != 0) ? m_savedRadioHash : stationsCopy[0].hash;
            if (GuardedTunePlayerRadio(targetHash, true)) {
                curHash = targetHash;
                for (const auto& s : stationsCopy) {
                    if (s.hash == targetHash) { curIdx = s.index; curName = s.name; break; }
                }
            }
        }
        m_radioSuppressedByUs = false;
    } else if (pendingStep != 0 && !stationsCopy.empty()) {
        int listPos = -1;
        uint32_t refHash = (curHash != 0) ? curHash : m_savedRadioHash;
        for (size_t i = 0; i < stationsCopy.size(); ++i) {
            if (stationsCopy[i].hash == refHash || (curIdx != 255 && stationsCopy[i].index == curIdx)) {
                listPos = int(i);
                break;
            }
        }
        int n = int(stationsCopy.size());
        int nextPos = (listPos < 0) ? (pendingStep > 0 ? 0 : n - 1) : ((listPos + pendingStep % n + n) % n);
        const auto& target = stationsCopy[nextPos];
        if (GuardedTunePlayerRadio(target.hash, true)) {
            m_savedRadioIdx = target.index;
            m_savedRadioHash = target.hash;
            curIdx = target.index;
            curHash = target.hash;
            curName = target.name;
        }
        m_radioSuppressedByUs = false;
    }

    // Automatic radio mute when Spotify starts playing, and auto-resume when Spotify pauses/stops
    if (spotifyPlaying && !m_prevSpotifyPlaying) {
        if (curIdx != 255 && curHash != 0) {
            m_savedRadioIdx = curIdx;
            m_savedRadioHash = curHash;
            m_radioSuppressedByUs = true;
        }
        NatTurnOffRadio(m_state.inVehicle, true);
        curIdx = 255; curHash = 0; curName = "Kapalı";
    } else if (spotifyPlaying && curIdx != 255 && m_state.canListen()) {
        // Player entered a vehicle whose radio auto-turned ON while Spotify is playing
        if (curHash != 0) {
            m_savedRadioIdx = curIdx;
            m_savedRadioHash = curHash;
            m_radioSuppressedByUs = true;
        }
        NatTurnOffRadio(m_state.inVehicle, true);
        curIdx = 255; curHash = 0; curName = "Kapalı";
    } else if (!spotifyPlaying && m_prevSpotifyPlaying) {
        if (autoResumeRadio && m_radioSuppressedByUs && m_savedRadioHash != 0 && m_state.canListen()) {
            if (GuardedTunePlayerRadio(m_savedRadioHash, true)) {
                curHash = m_savedRadioHash;
                curIdx = m_savedRadioIdx;
                curName = ResolveRadioDisplayName(curHash, (curIdx >= 0) ? curIdx : 0);
            }
        }
        m_radioSuppressedByUs = false;
    }
    m_prevSpotifyPlaying = spotifyPlaying;

    m_state.liveRadioIdx = curIdx;
    m_state.liveRadioHash = curHash;
    m_state.liveRadioName = curName;
    m_state.gameRadioSuppressed = spotifyPlaying && m_radioSuppressedByUs;
}

void GameBridge::SetSpotifyPlaying(bool playing, bool autoResumeRadio) {
    std::lock_guard<std::mutex> lk(m_radioMtx);
    m_spotifyPlaying = playing;
    m_autoResumeRadio = autoResumeRadio;
}

void GameBridge::RequestStepGameRadio(int delta) {
    std::lock_guard<std::mutex> lk(m_radioMtx);
    m_pendingRadioStep += delta;
}

void GameBridge::RequestTuneGameRadioHash(uint32_t stationHash) {
    std::lock_guard<std::mutex> lk(m_radioMtx);
    m_hasPendingRadioHash = true;
    m_pendingRadioHash = stationHash;
}

void GameBridge::RequestToggleGameRadioMute() {
    std::lock_guard<std::mutex> lk(m_radioMtx);
    m_pendingRadioToggleMute = true;
}

std::vector<LiveRadioStation> GameBridge::GetLiveRadioStations() const {
    std::lock_guard<std::mutex> lk(m_radioMtx);
    return m_liveStations;
}

void GameBridge::SetEquippingVirtualFallback(bool on) {
    m_virtualHpFallback = on;
    m_state.wearingHeadphones = on;
}

void GameBridge::RequestToggleHeadphones() {
    m_hpErr.clear();
    if (!m_state.gameReady) return;

    if (!CheckMetaSupport()) {
        m_virtualHpFallback = !m_virtualHpFallback;
        m_state.wearingHeadphones = m_virtualHpFallback;
        return;
    }

    Entity ped = NatPlayerPedId();
    uint64_t pObj = GuardedResolve(ped.a, ped.b);
    if (!pObj) {
        m_virtualHpFallback = !m_virtualHpFallback;
        m_state.wearingHeadphones = m_virtualHpFallback;
        return;
    }

    if (m_state.wearingHeadphones) {
        m_hpTask = 0;
        m_state.headphonesBusy = false;
        const uint32_t cats[] = {kCatHeadphones, kCatAltHeadphones, kCatProxyHeadphones};
        GuardedRemoveCategories(pObj, cats, 3);
        m_virtualHpFallback = false;
        m_hpOn = false;
        m_state.wearingHeadphones = false;
        m_lastMetaCheckMs = 0;
        return;
    }

    // Find Clef Headphones / Earbuds strictly matching ped gender (Male=1, Female=0)
    int pedGender = GuardedGetPedGender(pObj, ped);
    const uint32_t* cands = (pedGender == 1) ? kMaleHeadphones : kFemaleHeadphones;
    size_t candCount = (pedGender == 1) ? (sizeof(kMaleHeadphones) / sizeof(kMaleHeadphones[0]))
                                        : (sizeof(kFemaleHeadphones) / sizeof(kFemaleHeadphones[0]));
    alignas(16) uint8_t key[16] = {};
    bool built = false;
    for (size_t i = 0; i < candCount; ++i) {
        if (GuardedBuildKey(pObj, cands[i], key) > 0) {
            built = true;
            break;
        }
    }
    if (!built) {
        m_hpErr = "Bu karakter modeli icin kulaklik bulunamadi";
        m_virtualHpFallback = true;
        m_state.wearingHeadphones = true;
        return;
    }

    if (GuardedResident(key) > 0) {
        NatWearPiece(ped, key);
        m_hpOn = true;
        m_state.wearingHeadphones = true;
        m_lastMetaCheckMs = 0;
        return;
    }

    memcpy(m_pendingKey, key, 16);
    GuardedRequest(m_pendingKey);
    m_hpTask = 1;
    m_hpStartMs = GetTickCount64();
    m_hpRetryMs = m_hpStartMs;
    m_state.headphonesBusy = true;
}

void GameBridge::StepHeadphoneTask() {
    if (m_hpTask != 1) {
        m_state.headphonesBusy = false;
        return;
    }
    ULONGLONG now = GetTickCount64();
    if (GuardedResident(m_pendingKey) > 0) {
        Entity ped = NatPlayerPedId();
        if (ped.valid()) {
            NatWearPiece(ped, m_pendingKey);
        }
        m_hpTask = 0;
        m_state.headphonesBusy = false;
        m_hpOn = true;
        m_state.wearingHeadphones = true;
        m_lastMetaCheckMs = 0;
        return;
    }
    if (now - m_hpStartMs > 4500) {
        m_hpTask = 0;
        m_state.headphonesBusy = false;
        // Fallback so user can still listen cleanly even if asset streaming stalled
        m_virtualHpFallback = true;
        m_state.wearingHeadphones = true;
        return;
    }
    if (now - m_hpRetryMs > 600) {
        m_hpRetryMs = now;
        GuardedRequest(m_pendingKey);
    }
}

}  // namespace kzmusic
