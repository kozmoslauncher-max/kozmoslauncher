// Kozmos Menu (KeroKozmos GTA VI) - Kozmos'un Kerosene'e ekledikleri.
//
// Kozmos Menu, Kerosene'in (ACDevkit ve katkida bulunanlar, MIT) kucuk bir yamayla derlenmis halidir. Bu dosya ve
// "KOZMOS" diye isaretli satirlar disinda Kerosene'in kodu degismez, boylece yeni Kerosene surumleri kolayca alinir.
//   Diller          Ana menunun en basinda: Turkce dahil butun diller, kendi adlariyla.
//   Renk adlari     Mod Shop'taki boyalar "Paint 119 #B31B37" yerine Turkce adiyla ("Kiraz Kirmizisi") ve renk karesiyle.
//   Kozmos Ekstra   Emniyet kemeri, motoru acik birakma, kapi kilidi, gokkusagi boya, rastgele boya, boya kopyalama.
#include "kerosene.h"

#include <cmath>
#include <map>
#include <sstream>

namespace kozmos {
namespace {

// ---- Turkce renk adlari ------------------------------------------------------------------------------------------------
struct Named { const char* name; uint8_t r, g, b; };
const Named kColours[] = {
    // kirmizilar ve pembeler
    {"Kırmızı", 215, 25, 32},        {"Kiraz Kırmızısı", 190, 15, 45},
    {"Kan Kırmızısı", 135, 8, 10}, {"Bordo", 110, 18, 35},
    {"Vişne", 128, 10, 42},                          {"Şarap", 88, 18, 38},
    {"Yakut", 160, 15, 35},                                  {"Ateş Kırmızısı", 238, 45, 20},
    {"Mercan", 250, 110, 85},                                {"Somon", 245, 140, 115},
    {"Gül Kurusu", 185, 115, 120},                    {"Pembe", 250, 150, 185},
    {"Açık Pembe", 255, 195, 210},             {"Toz Pembe", 225, 170, 180},
    {"Şeker Pembe", 255, 105, 180},                {"Fuşya", 225, 30, 160},
    {"Neon Pembe", 255, 45, 170},                            {"Ahududu", 195, 30, 90},
    {"Macenta", 195, 0, 135},
    // turuncular ve kahveler
    {"Turuncu", 250, 125, 0},                                {"Açık Turuncu", 255, 170, 75},
    {"Mandalina", 255, 145, 40},                             {"Kiremit", 185, 80, 45},
    {"Pas", 145, 60, 25},                                    {"Bakır", 184, 115, 51},
    {"Bronz", 140, 100, 50},                                 {"Kahverengi", 110, 65, 35},
    {"Koyu Kahve", 62, 38, 22},                              {"Çikolata", 88, 50, 30},
    {"Kestane", 120, 52, 32},                                {"Tarçın", 160, 92, 50},
    {"Karamel", 190, 125, 65},                               {"Bal Rengi", 210, 150, 60},
    {"Ten Rengi", 225, 182, 148},                            {"Bej", 215, 198, 160},
    {"Krem", 240, 230, 200},                                 {"Kum", 196, 172, 128},
    {"Şampanya", 232, 212, 175},                   {"Haki", 145, 138, 92},
    {"Taba", 168, 108, 60},
    // sarilar
    {"Sarı", 250, 215, 0},                            {"Limon Sarısı", 240, 238, 60},
    {"Hardal", 200, 160, 30},                                {"Altın", 212, 175, 55},
    {"Açık Sarı", 255, 240, 140},       {"Kehribar", 255, 188, 0},
    {"Saman", 228, 210, 132},
    // yesiller
    {"Yeşil", 30, 155, 60},                           {"Çimen Yeşili", 88, 175, 40},
    {"Fıstık Yeşili", 150, 200, 80},    {"Limon Yeşili", 178, 228, 40},
    {"Neon Yeşil", 60, 255, 80},                      {"Nane", 152, 230, 180},
    {"Zümrüt", 10, 135, 88},                   {"Orman Yeşili", 30, 85, 40},
    {"Koyu Yeşil", 15, 58, 30},                       {"Asker Yeşili", 75, 84, 45},
    {"Zeytin Yeşili", 108, 108, 40},                  {"Yosun", 88, 98, 58},
    {"Çam Yeşili", 20, 74, 60},             {"Adaçayı", 150, 165, 130},
    {"Su Yeşili", 108, 200, 170},
    // camgobekleri ve maviler
    {"Turkuaz", 40, 200, 200},                               {"Camgöbeği", 0, 222, 232},
    {"Petrol Mavisi", 0, 92, 105},                           {"Koyu Turkuaz", 0, 120, 122},
    {"Okyanus Mavisi", 0, 108, 150},                         {"Mavi", 30, 90, 220},
    {"Gök Mavisi", 110, 180, 240},                    {"Açık Mavi", 160, 200, 240},
    {"Bebek Mavisi", 192, 220, 245},                         {"Buz Mavisi", 212, 235, 245},
    {"Deniz Mavisi", 20, 110, 190},                          {"Kobalt", 0, 70, 170},
    {"Saks Mavisi", 40, 80, 170},                            {"Lacivert", 20, 30, 90},
    {"Gece Mavisi", 15, 20, 55},                             {"Çelik Mavisi", 70, 110, 150},
    {"Gri Mavi", 100, 125, 150},                             {"Elektrik Mavisi", 40, 120, 255},
    {"Neon Mavi", 60, 165, 255},                             {"Kraliyet Mavisi", 35, 60, 190},
    // morlar
    {"Mor", 120, 40, 170},                                   {"Koyu Mor", 70, 20, 100},
    {"Patlıcan", 60, 25, 60},                      {"Lavanta", 180, 160, 222},
    {"Leylak", 200, 160, 210},                               {"Eflatun", 150, 100, 190},
    {"Meneşe", 130, 60, 200},                      {"Erik", 100, 30, 80},
    {"Mürdüm", 88, 30, 70},                    {"Neon Mor", 170, 60, 255},
    // notr renkler
    {"Siyah", 10, 10, 10},                                   {"Gece Siyahı", 22, 22, 28},
    {"Antrasit", 50, 52, 56},                                {"Füme", 75, 78, 82},
    {"Koyu Gri", 92, 92, 92},                                {"Gri", 128, 128, 128},
    {"Kurşuni", 108, 114, 120},                       {"Gümüş", 175, 178, 182},
    {"Açık Gri", 200, 200, 200},               {"Platin", 222, 222, 216},
    {"Kırık Beyaz", 240, 237, 228},            {"İnci Beyazı", 246, 245, 240},
    {"Beyaz", 253, 253, 253},
};

// sRGB -> CIELAB (D65): renk yakinligi insan gozune gore olculur
void lab(int r8, int g8, int b8, float* L, float* A, float* B) {
    auto lin = [](int c) { const float v = float(c) / 255.f; return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f); };
    const float r = lin(r8), g = lin(g8), b = lin(b8);
    float x = (r * 0.4124f + g * 0.3576f + b * 0.1805f) / 0.95047f;
    float y = (r * 0.2126f + g * 0.7152f + b * 0.0722f);
    float z = (r * 0.0193f + g * 0.1192f + b * 0.9505f) / 1.08883f;
    auto f = [](float t) { return t > 0.008856f ? std::cbrt(t) : 7.787f * t + 16.f / 116.f; };
    x = f(x), y = f(y), z = f(z);
    *L = 116.f * y - 16.f, *A = 500.f * (x - y), *B = 200.f * (y - z);
}
struct LabC { float L, A, B; };
const std::vector<LabC>& labs() {
    static std::vector<LabC> v;
    if (v.empty())
        for (const Named& n : kColours) { LabC c; lab(n.r, n.g, n.b, &c.L, &c.A, &c.B); v.push_back(c); }
    return v;
}

// ---- Kozmos Ekstra ------------------------------------------------------------------------------------------------
constexpr uint32_t kSlotPrimary = 0xFDB508CBu, kSlotSecondary = 0x96853611u;
bool g_seatbelt = false, g_engineOn = false, g_rainbow = false;
int g_rainbowSpeed = 1;  // 0 yavas, 1 normal, 2 hizli
float g_hue = 0.f;
double g_nextRainbow = 0, g_nextBelt = 0;
Vehicle g_lastVeh{};
double g_leftAt = -1;
bool g_beltApplied = false;

void hsv(float h, float s, float v, int* r, int* g, int* b) {
    const float c = v * s, x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f)), m = v - c;
    float R = 0, G = 0, B = 0;
    if (h < 60) R = c, G = x; else if (h < 120) R = x, G = c; else if (h < 180) G = c, B = x;
    else if (h < 240) G = x, B = c; else if (h < 300) R = x, B = c; else R = c, B = x;
    *r = int((R + m) * 255.f), *g = int((G + m) * 255.f), *b = int((B + m) * 255.f);
}

Vehicle needCar() {
    const Vehicle v = game::vehicle();
    if (!game::exists(v)) util::notify("%s", "Önce bir araca bin");
    return v;
}
Vehicle carOrLast() {
    const Vehicle v = game::vehicle();
    if (game::exists(v)) return v;
    return game::exists(g_lastVeh) ? g_lastVeh : Vehicle{};
}

void paintRandom(bool both) {
    const Vehicle v = needCar();
    if (!game::exists(v)) return;
    const auto& all = vmods::paints();
    if (all.empty()) { util::notify("%s", "Oyunun boya listesi okunamadı (yalnız 1.0.2.1)"); return; }
    vshop::beginBatch("Rastgele Boya");
    for (uint32_t slot : {kSlotPrimary, kSlotSecondary}) {
        if (slot == kSlotSecondary && !both) break;
        for (int tries = 0; tries < 64; ++tries) {
            const vmods::PaintItem& p = all[size_t(rand()) % all.size()];
            if (p.slot == slot) { vshop::fit(v, slot, p.item, false); break; }
        }
    }
    vshop::endBatch();
}

void copyNearestPaint() {
    const Vehicle v = needCar();
    if (!game::exists(v)) return;
    const Vector3 me = game::coords(v);
    Vehicle best{};
    float bd = 1e9f;
    for (const Vehicle& o : game::nearbyVehicles(40.f, 24)) {
        if (o == v || !game::exists(o)) continue;
        const float d = game::dist(me, game::coords(o));
        if (d < bd) bd = d, best = o;
    }
    if (!game::exists(best)) { util::notify("%s", "Yakında boyası kopyalanacak araç yok (40 m)"); return; }
    vshop::beginBatch("Boya Kopyala");
    int n = 0;
    for (uint32_t slot : {kSlotPrimary, kSlotSecondary}) {
        const int64_t it = vshop::readSlot(best, slot);
        if (it > 0) { vshop::fit(v, slot, uint32_t(it), false); ++n; }
    }
    vshop::endBatch();
    if (!n) util::notify("%s", "O aracın boyası okunamadı");
}

void doorLocks(bool lock) {
    const Vehicle v = carOrLast();
    if (!game::exists(v)) { util::notify("%s", "Kilitlenecek araç yok: önce bir araca bin"); return; }
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, lock ? 2 : 1);
    util::notify("%s", lock ? "Kapılar kilitlendi" : "Kapıların kilidi açıldı");
}

int g_langM = -1, g_extraM = -1;

// ---- Baslangic bilgi karti (secili launcher diline gore, dinamik kutu genisligi) -----------------------------------
bool g_bannerPending = false;
bool g_bannerActive = false;
double g_bannerStart = 0.0;
std::string g_bannerKey = "F4";
std::string g_bannerPad;
std::string g_bannerLang;

std::string resolveBannerLang() {
    // Launcher'in yazdigi kozmos\kozmos.ini [genel] dil= oncelikli, yoksa aktif menu dili
    std::wstring dir = util::moduleDir();  // ...\mods
    while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/')) dir.pop_back();
    const size_t sl = dir.find_last_of(L"\\/");
    if (sl != std::wstring::npos) {
        const std::wstring iniPath = dir.substr(0, sl) + L"\\kozmos\\kozmos.ini";
        for (const std::string& raw : util::readLines(iniPath)) {
            std::string l = util::trim(raw);
            if (l.empty() || l[0] == ';' || l[0] == '#' || l[0] == '[') continue;
            const size_t eq = l.find('=');
            if (eq == std::string::npos) continue;
            if (util::lower(util::trim(l.substr(0, eq))) == "dil") {
                std::string v = util::trim(l.substr(eq + 1));
                if (!v.empty()) return v;
            }
        }
    }
    return i18n::language();
}

bool g_ctlOpen = false;

struct BannerCopy {
    const char* title;
    const char* row1;
    const char* row2;
    const char* row3;
    const char* row4;
};

BannerCopy pickBannerCopy(const std::string& langCode) {
    const std::string lc = util::lower(langCode);
    if (lc.rfind("tr", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"KOZMOS MOD AKT\u0130F"),
            reinterpret_cast<const char*>(u8"Hile & Mod Men\u00FCs\u00FC"),
            reinterpret_cast<const char*>(u8"Kozmos Mod Y\u00F6neticisi (Canl\u0131 A\u00E7/Kapat)"),
            reinterpret_cast<const char*>(u8"Online / Kozmos Co-op (Beta)"),
            reinterpret_cast<const char*>(u8"Oyun \u0130\u00E7i Ayarlar (VODKA \u2022 Grafik / Ekran)")
        };
    }
    if (lc.rfind("de", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"KOZMOS MOD AKTIV"),
            reinterpret_cast<const char*>(u8"Mod- & Cheat-Men\u00FC"),
            reinterpret_cast<const char*>(u8"Kozmos Mod-Manager (Live Ein/Aus)"),
            reinterpret_cast<const char*>(u8"Online / Kozmos Co-op (Beta)"),
            reinterpret_cast<const char*>(u8"Spieleinstellungen (VODKA \u2022 Grafik / Anzeige)")
        };
    }
    if (lc.rfind("fr", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"MOD KOZMOS ACTIF"),
            reinterpret_cast<const char*>(u8"Menu Mods & Triches"),
            reinterpret_cast<const char*>(u8"Gestionnaire de Mods (Activer/D\u00E9sactiver)"),
            reinterpret_cast<const char*>(u8"En ligne / Kozmos Co-op (B\u00EAta)"),
            reinterpret_cast<const char*>(u8"Param\u00E8tres en jeu (VODKA \u2022 Graphismes / \u00C9cran)")
        };
    }
    if (lc.rfind("es", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"MOD KOZMOS ACTIVO"),
            reinterpret_cast<const char*>(u8"Men\u00FA de Mods y Trucos"),
            reinterpret_cast<const char*>(u8"Gestor de Mods (Activar/Desactivar)"),
            reinterpret_cast<const char*>(u8"En l\u00EDnea / Kozmos Co-op (Beta)"),
            reinterpret_cast<const char*>(u8"Ajustes del juego (VODKA \u2022 Gr\u00E1ficos / Pantalla)")
        };
    }
    if (lc.rfind("pt", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"MOD KOZMOS ATIVO"),
            reinterpret_cast<const char*>(u8"Menu de Mods e Cheats"),
            reinterpret_cast<const char*>(u8"Gerenciador de Mods (Ativar/Desativar)"),
            reinterpret_cast<const char*>(u8"Online / Kozmos Co-op (Beta)"),
            reinterpret_cast<const char*>(u8"Configura\u00E7\u00F5es do jogo (VODKA \u2022 Gr\u00E1ficos / Tela)")
        };
    }
    if (lc.rfind("ru", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"KOZMOS \u041C\u041E\u0414 \u0410\u041A\u0422\u0418\u0412\u0415\u041D"),
            reinterpret_cast<const char*>(u8"\u041C\u0435\u043D\u044E \u043C\u043E\u0434\u043E\u0432 \u0438 \u0447\u0438\u0442\u043E\u0432"),
            reinterpret_cast<const char*>(u8"\u041C\u0435\u043D\u0435\u0434\u0436\u0435\u0440 \u043C\u043E\u0434\u043E\u0432 Kozmos"),
            reinterpret_cast<const char*>(u8"\u041E\u043D\u043B\u0430\u0439\u043D / Kozmos Co-op (\u0411\u0435\u0442\u0430)"),
            reinterpret_cast<const char*>(u8"\u041D\u0430\u0441\u0442\u0440\u043E\u0439\u043A\u0438 (VODKA \u2022 \u0413\u0440\u0430\u0444\u0438\u043A\u0430 / \u042D\u043A\u0440\u0430\u043D)")
        };
    }
    if (lc.rfind("zh", 0) == 0) {
        return {
            reinterpret_cast<const char*>(u8"KOZMOS \u6A21\u7EC4\u5DF2\u6FC0\u6D3B"),
            reinterpret_cast<const char*>(u8"\u6A21\u7EC4\u4E0E\u4F5C\u5F0A\u83DC\u5355"),
            reinterpret_cast<const char*>(u8"Kozmos \u6A21\u7EC4\u7BA1\u7406"),
            reinterpret_cast<const char*>(u8"\u5728\u7EBF / Kozmos Co-op\uFF08\u6D4B\u8BD5\u7248\uFF09"),
            reinterpret_cast<const char*>(u8"\u6E38\u620F\u5185\u8BBE\u7F6E\uFF08VODKA \u2022 \u753B\u9762 / \u663E\u793A\uFF09")
        };
    }
    return {
        "KOZMOS MOD ACTIVE",
        "Mod & Cheat Menu",
        "Kozmos Mod Manager (Live Toggle)",
        "Online / Kozmos Co-op (Beta)",
        "In-Game Settings (VODKA \xE2\x80\xA2 Graphics / Display)"
    };
}

struct BannerTex {
    int card = -2, keycap = -2;
    void loadAll() {
        if (card != -2) return;
        auto load = [](const wchar_t* name) -> int {
            const std::wstring w = util::dataDir() + L"ui\\" + name;
            return util::fileExists(w) ? createTexture(util::toUtf8(w).c_str()) : -1;
        };
        card   = load(L"kz_welcome_card.png");
        keycap = load(L"kz_welcome_keycap.png");
    }
};
BannerTex g_bannerTex;

uint32_t scaleAlpha(uint32_t rgba, float mul) {
    const float a = float(rgba & 0xFFu) * std::max(0.0f, std::min(1.0f, mul));
    return (rgba & 0xFFFFFF00u) | uint32_t(std::min(255, int(a + 0.5f)));
}

bool isGameVisible() {
    using FnGameInView = BOOL (*)();
    static FnGameInView pInView = reinterpret_cast<FnGameInView>(
        GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), "gameInView"));
    return game::exists(game::me()) || (pInView && pInView() != FALSE);
}

void drawBanner(double now) {
    if (!g_bannerPending && !g_bannerActive) return;
    if (ui::settings.cleanMode) return;
    if (g_bannerPending) {
        if (!isGameVisible()) return;
        g_bannerPending = false;
        g_bannerActive = true;
        g_bannerStart = now;
    }
    const double elapsed = now - g_bannerStart;
    constexpr double kTotalSec = 11.0;
    if (elapsed >= kTotalSec) {
        g_bannerActive = false;
        return;
    }
    if (ui::isOpen() || g_ctlOpen) return;

    float alpha = 1.0f;
    if (elapsed < 0.45) alpha = float(elapsed / 0.45);
    else if (elapsed > kTotalSec - 1.0) alpha = float((kTotalSec - elapsed) / 1.0);
    alpha = std::max(0.0f, std::min(1.0f, alpha));
    if (alpha <= 0.01f) return;

    g_bannerTex.loadAll();

    const BannerCopy cp = pickBannerCopy(g_bannerLang);
    std::string r1 = cp.row1;
    if (!g_bannerPad.empty() && g_bannerPad != "none") {
        const std::string withPad = r1 + " \xE2\x80\xA2 " + g_bannerPad;
        if (ui::textWidth(withPad, 0.0146f) <= 0.34f) r1 = withPad;
    }
    const std::string r2 = cp.row2;
    const std::string r3 = cp.row3;
    const std::string r4 = cp.row4;
    const std::string k1 = g_bannerKey.empty() ? std::string("F4") : g_bannerKey;
    const std::string k2 = "F3";
    const std::string k3 = "F2";
    const std::string k4 = "F10";

    const float szTitle = 0.0156f, szKey = 0.0132f, szDesc = 0.0146f;
    const float badgePadX = 0.0065f;
    const float badgeH = 0.0245f;
    const float badgeW = std::max({0.030f,
                                   ui::textWidth(k1, szKey) + badgePadX * 2.0f,
                                   ui::textWidth(k2, szKey) + badgePadX * 2.0f,
                                   ui::textWidth(k3, szKey) + badgePadX * 2.0f,
                                   ui::textWidth(k4, szKey) + badgePadX * 2.0f});
    const float padL = 0.015f, padR = 0.016f, gap = 0.010f;
    const float contentW = std::max({ui::textWidth(cp.title, szTitle),
                                     badgeW + gap + ui::textWidth(r1, szDesc),
                                     badgeW + gap + ui::textWidth(r2, szDesc),
                                     badgeW + gap + ui::textWidth(r3, szDesc),
                                     badgeW + gap + ui::textWidth(r4, szDesc)});
    const float cardW = std::max(0.24f, std::min(0.46f, contentW + padL + padR));
    const float x = 0.016f, y = 0.026f, cardH = 0.178f;
    const float px1 = ui::PX(1.0f), py1 = ui::PY(1.0f);

    // Smoked-obsidian Nano Banana HUD backdrop (fallback: flat smoked glass + champagne-gold rim)
    if (g_bannerTex.card >= 0) {
        drawImage(g_bannerTex.card, x, y, cardW, cardH, 0.96f * alpha);
    } else {
        drawRect(x - ui::PX(2.0f), y + ui::PY(3.0f), cardW + ui::PX(4.0f), cardH + ui::PY(4.0f), scaleAlpha(0x00000070u, alpha));
        drawRect(x, y, cardW, cardH, scaleAlpha(0x0C0E13EEu, alpha));
        drawRect(x, y, cardW, 0.039f, scaleAlpha(0x151922F2u, alpha));
        drawRect(x, y, 0.0024f, cardH, scaleAlpha(0xDFAA62CCu, alpha));
        drawRect(x, y, cardW, py1, scaleAlpha(0xFFFFFF22u, alpha));
        drawRect(x, y + cardH - py1, cardW, py1, scaleAlpha(0xFFFFFF1Cu, alpha));
        drawRect(x + cardW - px1, y, px1, cardH, scaleAlpha(0xFFFFFF1Cu, alpha));
        drawRect(x + padL, y + 0.039f, cardW - padL - padR, py1, scaleAlpha(0xDFAA6266u, alpha));
    }

    auto drawT = [&](const std::string& txt, float tx, float cy, float sz, uint32_t col, int align) {
        const float ty = cy - sz * (0.74f - ui::settings.textNudge);
        drawText(txt.c_str(), tx + px1, ty + py1, sz, scaleAlpha(0x000000B0u, alpha), align);
        drawText(txt.c_str(), tx, ty, sz, scaleAlpha(col, alpha), align);
    };

    // Header (aligned with the brushed gunmetal top band)
    drawT(cp.title, x + padL, y + 0.0195f, szTitle, 0xF2F4F8FFu, 0);

    // 4 themed rows: F4, F3, F2, F10
    const float rowPitch = 0.031f;
    const float rowStartY = y + 0.048f;
    const std::string keys[4] = {k1, k2, k3, k4};
    const std::string descs[4] = {r1, r2, r3, r4};
    const float descMaxW = cardW - padL - padR - badgeW - gap;
    for (int i = 0; i < 4; ++i) {
        const float ry = rowStartY + float(i) * rowPitch;
        const float cy = ry + badgeH * 0.5f;
        if (g_bannerTex.keycap >= 0) {
            drawImage(g_bannerTex.keycap, x + padL, ry, badgeW, badgeH, 0.98f * alpha);
        } else {
            drawRect(x + padL, ry, badgeW, badgeH, scaleAlpha(0x1B1F28F0u, alpha));
            drawRect(x + padL, ry, badgeW, py1, scaleAlpha(0xDFAA6266u, alpha));
            drawRect(x + padL, ry + badgeH - py1, badgeW, py1, scaleAlpha(0x2E3442CCu, alpha));
        }
        drawT(keys[i], x + padL + badgeW * 0.5f, cy, szKey, 0xDFAA62FFu, 1);
        drawT(ui::fitText(descs[i], descMaxW, szDesc), x + padL + badgeW + gap, cy, szDesc, 0xE8ECF4FFu, 0);
    }
}

// ---- Kozmos Vice-Noir Glass Birlesik Ayarlar & Kontroller (F10) ---------------------------------------------------
struct RStarOpt {
    int page;           // 0 = GRAFIK, 1 = EKRAN, 3 = OYUN & SES
    bool inKozmosIni;   // false -> data/7952987A/settings.ini, true -> kozmos/kozmos.ini
    const char* section;
    const char* key;
    const char* label;
    const char* desc;
    std::vector<std::string> vals;
    std::vector<std::string> disp;
    std::string cur;
    bool liveImmediate;
    bool isHeader = false;
    bool isToggle = false;
};

int g_menuPage = 0; // 0 = GRAFIK, 1 = EKRAN, 2 = KONTROLLER, 3 = OYUN & SES
std::vector<RStarOpt> g_setOpts;
int g_setSel[4] = {1, 1, 0, 1};
int g_setScroll[4] = {0, 0, 0, 0};
float g_selAnimVis[4] = {0.f, 0.f, 0.f, 0.f};
bool g_selAnimInit[4] = {false, false, false, false};
double g_ctlLastTick = 0.0;
int g_holdNavDir = 0;       // -1 up, +1 down, 0 none
double g_holdNavSince = 0.0;
double g_holdNavNext = 0.0;

std::wstring installBaseDir() {
    std::wstring m = util::moduleDir();
    while (!m.empty() && (m.back() == L'\\' || m.back() == L'/')) m.pop_back();
    const size_t p = m.find_last_of(L"\\/");
    return (p == std::wstring::npos) ? m : m.substr(0, p);
}

std::string readTextFile(const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return "";
    fseek(f, 0, SEEK_END);
    const long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::string out;
    if (sz > 0 && sz < 1048576) {
        out.resize(size_t(sz));
        if (!out.empty()) fread(&out[0], 1, out.size(), f);
    }
    fclose(f);
    return out;
}

std::string iniGetRaw(const std::string& txt, const std::string& key, const std::string& defVal) {
    const std::string lk = util::lower(key);
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t end = txt.find('\n', pos);
        if (end == std::string::npos) end = txt.size();
        std::string line = util::trim(txt.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        if (util::lower(util::trim(line.substr(0, eq))) == lk) {
            std::string val = line.substr(eq + 1);
            const size_t c1 = val.find(';');
            const size_t c2 = val.find('#');
            const size_t cpos = std::min(c1, c2);
            if (cpos != std::string::npos) val.resize(cpos);
            return util::trim(val);
        }
    }
    return defVal;
}

std::string iniSetRaw(const std::string& txt, const std::string& key, const std::string& val, bool vodkaFmt) {
    const std::string lk = util::lower(key);
    const std::string formatted = key + (vodkaFmt ? " = " : "=") + val;
    std::string out;
    out.reserve(txt.size() + 64);
    bool replaced = false;
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t end = txt.find('\n', pos);
        const bool hasNl = (end != std::string::npos);
        if (!hasNl) end = txt.size();
        std::string raw = txt.substr(pos, end - pos);
        const bool hasCr = (!raw.empty() && raw.back() == '\r');
        if (hasCr) raw.pop_back();
        const std::string tr = util::trim(raw);
        bool match = false;
        if (!tr.empty() && tr[0] != ';' && tr[0] != '#' && tr[0] != '[') {
            const size_t eq = tr.find('=');
            if (eq != std::string::npos && util::lower(util::trim(tr.substr(0, eq))) == lk) match = true;
        }
        if (match) {
            out += replaced ? "" : (formatted + "\r\n");
            replaced = true;
        } else {
            out += raw + (hasNl || !out.empty() ? "\r\n" : "");
        }
        pos = end + 1;
    }
    if (!replaced) {
        if (!out.empty() && out.back() != '\n') out += "\r\n";
        out += formatted + "\r\n";
    }
    return out;
}

std::string iniSetSectionRaw(const std::string& txt, const std::string& section,
                             const std::string& key, const std::string& val, bool vodkaFmt) {
    const std::string lk = util::lower(key);
    const std::string formatted = key + (vodkaFmt ? " = " : "=") + val;
    bool found = false;
    size_t pos = 0;
    while (pos < txt.size()) {
        size_t end = txt.find('\n', pos);
        if (end == std::string::npos) end = txt.size();
        const std::string tr = util::trim(txt.substr(pos, end - pos));
        if (!tr.empty() && tr[0] != ';' && tr[0] != '#' && tr[0] != '[') {
            const size_t eq = tr.find('=');
            if (eq != std::string::npos && util::lower(util::trim(tr.substr(0, eq))) == lk) {
                found = true;
                break;
            }
        }
        pos = end + 1;
    }
    if (found) return iniSetRaw(txt, key, val, vodkaFmt);

    const std::string secHdr = "[" + util::lower(section) + "]";
    std::string out;
    out.reserve(txt.size() + 64);
    bool inserted = false;
    pos = 0;
    while (pos < txt.size()) {
        size_t end = txt.find('\n', pos);
        const bool hasNl = (end != std::string::npos);
        if (!hasNl) end = txt.size();
        std::string raw = txt.substr(pos, end - pos);
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        out += raw + "\r\n";
        if (!inserted && util::lower(util::trim(raw)) == secHdr) {
            out += formatted + "\r\n";
            inserted = true;
        }
        pos = end + 1;
    }
    if (!inserted) {
        if (!out.empty() && out.back() != '\n') out += "\r\n";
        out += "[" + section + "]\r\n" + formatted + "\r\n";
    }
    return out;
}

void initSetOpts() {
    if (!g_setOpts.empty()) return;
    auto u = [](const char* s) { return reinterpret_cast<const char*>(s); };
    auto makeHdr = [&](int page, const char* lbl) {
        RStarOpt o;
        o.page = page; o.inKozmosIni = false; o.section = ""; o.key = "";
        o.label = lbl; o.desc = ""; o.liveImmediate = true; o.isHeader = true;
        return o;
    };
    auto makeQual = [&](const char* key, const char* lbl, const char* desc, bool live) {
        RStarOpt o;
        o.page = 0; o.inKozmosIni = false; o.section = "untested"; o.key = key;
        o.label = lbl; o.desc = desc; o.liveImmediate = live;
        o.vals = {"default", "low", "medium", "high", "ultra"};
        o.disp = {u("Varsay\u0131lan"), u("D\u00FC\u015F\u00FCk"), "Orta", u("Y\u00FCksek"), "Ultra"};
        return o;
    };

    g_setOpts = {
        // GRAFIK (Page 0)
        makeHdr(0, u("PERFORMANS & \u00D6L\u00C7EKLEME")),
        {0, true, "grafik", "kalite", u("Kalite Paketi"),
         u("G\u00F6lge, ayd\u0131nlatma, yans\u0131ma, su ve doku mesafesi seviyelerini tek ad\u0131mda toplu ayarlar. Yans\u0131ma hari\u00E7 an\u0131nda uygulan\u0131r."),
         {"ozel", "dusuk", "orta", "yuksek", "ultra"},
         {u("\u00D6zel"), u("D\u00FC\u015F\u00FCk"), "Orta", u("Y\u00FCksek"), "Ultra"}, "", true},
        {0, false, "picture", "frame_rate", u("FPS S\u0131n\u0131r\u0131"),
         u("Oyunun hedefledi\u011Fi temel kare h\u0131z\u0131 (30 / 40 / 60 FPS). Kare olu\u015Fturma (FG) bu temel kareleri \u00E7o\u011Falt\u0131r."),
         {"default", "30", "40", "60"}, {u("Varsay\u0131lan"), "30 FPS", "40 FPS", "60 FPS"}, "", true},
        {0, false, "picture", "upscaler", u("\u00D6l\u00E7ekleyici (Upscaler)"),
         u("G\u00F6r\u00FCnt\u00FC y\u00FCkseltme motoru: NVIDIA DLSS, AMD FSR, Intel XeSS veya oyunun kendi TAAU \u00F6l\u00E7ekleyicisi."),
         {"default", "off", "dlss", "fsr", "xess"},
         {u("Varsay\u0131lan"), u("Oyunun Kendi (TAAU)"), "NVIDIA DLSS", "AMD FSR", "Intel XeSS"}, "", true},
        {0, false, "picture", "upscaler_mode", u("\u00D6l\u00E7ekleme Kalitesi"),
         u("\u0130\u00E7 \u00E7\u00F6z\u00FCn\u00FCrl\u00FCk oran\u0131. Performans daha y\u00FCksek FPS verir; Kalite ve DLAA daha net g\u00F6r\u00FCnt\u00FC sunar."),
         {"default", "native", "ultra quality", "quality", "balanced", "performance", "ultra performance"},
         {u("Varsay\u0131lan"), "Yerel (DLAA)", "Ultra Kalite", "Kalite", "Dengeli", "Performans", "Ultra Perf."}, "", true},
        {0, false, "picture", "upscaler_sharpening", u("G\u00F6r\u00FCnt\u00FC Keskinle\u015Ftirme"),
         u("DLSS / FSR sonras\u0131 kenar ve doku keskinli\u011Fini anl\u0131k ayarlar."),
         {"default", "off", "0.2", "0.4", "0.6", "0.8", "1"},
         {u("Varsay\u0131lan"), u("Kapal\u0131"), "%20", "%40", "%60", "%80", "%100"}, "", true},
        {0, false, "picture", "upscaler_sharpener", u("Keskinle\u015Ftirme Filtresi"),
         u("DLSS \u00E7\u0131kt\u0131s\u0131nda kullan\u0131lan keskinle\u015Ftirme filtresi: AMD RCAS (halkalanma \u00F6nleyici) veya AMD CAS (kontrast uyarl\u0131)."),
         {"default", "rcas", "cas"},
         {u("Varsay\u0131lan"), "AMD RCAS", "AMD CAS"}, "", true},
        {0, false, "picture", "frame_generation", u("Kare Olu\u015Fturma (FG)"),
         u("Temel kareler aras\u0131na yapay kare ekler (2X - 4X). DLSS, FSR veya XeSS \u00F6l\u00E7ekleyici a\u00E7\u0131kken \u00E7al\u0131\u015F\u0131r."),
         {"default", "off", "2x", "3x", "4x"},
         {u("Varsay\u0131lan"), u("Kapal\u0131"), "2X", "3X", "4X"}, "", true},
        {0, false, "picture", "frame_generator", u("Kare \u00DCretici Motor"),
         u("Ara kareleri \u00FCreten teknolojiyi se\u00E7er (NVIDIA DLSS FG, AMD FSR veya Intel XeSS; XeSS de\u011Fi\u015Fimi yeniden ba\u015Flatma isteyebilir)."),
         {"default", "dlss", "fsr", "xess"},
         {u("Varsay\u0131lan"), "NVIDIA DLSS FG", "AMD FSR FG", "Intel XeSS FG"}, "", true},
        {0, false, "picture", "reflex", u("NVIDIA Reflex D\u00FC\u015F\u00FCk Gecikme"),
         u("Giri\u015F gecikmesini azalt\u0131r. Boost modu GPU saat h\u0131z\u0131n\u0131 y\u00FCksek tutarak tepki s\u00FCresini k\u0131salt\u0131r."),
         {"default", "off", "on", "boost"},
         {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k"), u("A\u00E7\u0131k + Boost")}, "", true},

        makeHdr(0, u("NVIDIA RTX & DOKU")),
        {0, false, "picture", "texture_detail", u("VRAM Doku Detay\u0131"),
         u("Ekran kart\u0131 belle\u011Fi doldu\u011Funda dokular\u0131 1 veya 2 kademe k\u00FC\u00E7\u00FClterek tak\u0131lmalar\u0131 ve \u00E7\u00F6kmeleri \u00F6nler."),
         {"default", "full", "1 level down", "2 levels down"},
         {u("Varsay\u0131lan"), "Tam Detay", u("1 Kademe D\u00FC\u015F\u00FCk"), u("2 Kademe D\u00FC\u015F\u00FCk")}, "", true},
        {0, false, "picture", "neural_rendering", u("DLSS 5 N\u00F6ral G\u00F6r\u00FCnt\u00FC"),
         u("N\u00F6ral \u0131\u015F\u0131k ve doku i\u015Fleme. DLSS \u00F6l\u00E7ekleyici ve DLSS 5 modeli gerektirir."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", true},
        {0, false, "picture", "neural_rendering_scale", u("DLSS 5 \u00C7\u00F6z\u00FCn\u00FCrl\u00FC\u011F\u00FC"),
         u("N\u00F6ral model \u00E7\u00F6z\u00FCn\u00FCrl\u00FCk \u00F6l\u00E7e\u011Fi. D\u00FC\u015F\u00FCk oran daha hafif GPU y\u00FCk\u00FC sa\u011Flar."),
         {"default", "100%", "75%", "50%", "25%"},
         {u("Varsay\u0131lan"), "%100 (Tam)", "%75", "%50", "%25"}, "", true},
        {0, false, "picture", "ray_reconstruction", u("I\u015F\u0131n Yeniden Olu\u015Fturma (RR)"),
         u("I\u015F\u0131n izleme yans\u0131ma ve g\u00F6lge g\u00FCr\u00FClt\u00FCs\u00FCn\u00FC DLSS ile temizler."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", true},
        {0, false, "picture", "frame_warp", u("Reflex 2 Frame Warp"),
         u("G\u00F6r\u00FCnt\u00FCy\u00FC son ni\u015Fan hareketine g\u00F6re kayd\u0131rarak gecikmeyi azalt\u0131r (yaln\u0131z DLSS ile)."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", true},

        makeHdr(0, u("G\u00D6LGE, I\u015EIK & D\u00DCNYA DETAYI")),
        {0, false, "picture", "draw_scale", u("\u00C7izim Mesafesi"),
         u("Nesne ve \u00E7im \u00E7izim mesafesini \u00F6l\u00E7ekler. %100 alt\u0131 CPU \u00E7izim y\u00FCk\u00FCn\u00FC anl\u0131k azaltarak FPS'i art\u0131r\u0131r."),
         {"default", "50%", "70%", "80%", "90%", "100%", "125%", "150%"},
         {u("Varsay\u0131lan"), "%50", "%70", "%80", "%90", "%100", "%125", "%150"}, "", true},
        {0, false, "picture", "crowd_density", u("Kalabal\u0131k Yo\u011Funlu\u011Fu"),
         u("Sokaktaki yaya yo\u011Funlu\u011Funu anl\u0131k ayarlar. D\u00FC\u015F\u00FCk de\u011Fer i\u015Flemci y\u00FCk\u00FCn\u00FC azalt\u0131r."),
         {"default", "25%", "50%", "75%", "100%", "125%", "150%"},
         {u("Varsay\u0131lan"), "%25", "%50", "%75", "%100", "%125", "%150"}, "", true},
        {0, false, "picture", "traffic_density", u("Trafik Yo\u011Funlu\u011Fu"),
         u("Yoldaki ve park halindeki ara\u00E7 yo\u011Funlu\u011Funu anl\u0131k ayarlar."),
         {"default", "25%", "50%", "75%", "100%", "125%", "150%"},
         {u("Varsay\u0131lan"), "%25", "%50", "%75", "%100", "%125", "%150"}, "", true},
        makeQual("directional_shadow_quality", u("G\u00FCne\u015F G\u00F6lgeleri"), u("D\u0131\u015F mekan g\u00FCne\u015F g\u00F6lge keskinli\u011Fi ve kalitesi (oyunun kare s\u0131f\u0131rlamas\u0131yla an\u0131nda uygulan\u0131r)."), true),
        makeQual("global_illumination_quality", u("Global Ayd\u0131nlatma"), u("\u00C7evresel \u0131\u015F\u0131k sekmesi ve ortam ayd\u0131nlatma kalitesi."), true),
        makeQual("lighting_quality", u("Ayd\u0131nlatma Kalitesi"), u("Sahne \u0131\u015F\u0131k kaynaklar\u0131n\u0131n hesaplama kalitesi."), true),
        makeQual("shadow_soft_shadows", u("Yumu\u015Fak G\u00F6lgeler"), u("G\u00F6lge kenar yumu\u015Fatma kalitesi."), true),
        makeQual("reflection_quality", u("Yans\u0131ma Kalitesi"), u("Su, cam ve ara\u00E7 y\u00FCzey yans\u0131malar\u0131n\u0131n netli\u011Fi (oyun i\u00E7i \u00E7\u00F6kmeyi \u00F6nlemek i\u00E7in sonraki ba\u015Flatmada uygulan\u0131r)."), false),
        makeQual("water_quality", u("Su Kalitesi"), u("Deniz, dalga ve su k\u0131r\u0131lma detaylar\u0131."), true),
        makeQual("volumetrics_quality", u("Hacimsel Efektler (Sis)"), u("Atmosferik sis, \u0131\u015F\u0131k h\u00FCzmeleri ve bulut kalitesi."), true),
        makeQual("tessellation", u("Y\u00FCzey Detay\u0131 (Tessellation)"), u("Arazi ve y\u00FCzeylerin geometrik detay seviyesi."), true),
        {0, false, "picture", "motion_blur", u("Hareket Bulan\u0131kl\u0131\u011F\u0131"),
         u("H\u0131zl\u0131 kamera ve ara\u00E7 hareketlerinde sinematik bulan\u0131kl\u0131k uygular."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", true},

        // EKRAN (Page 1)
        makeHdr(1, u("\u00C7IKTI & G\u00D6R\u00DCNT\u00DC")),
        {1, true, "grafik", "cozunurluk", u("\u00C7\u00F6z\u00FCn\u00FCrl\u00FCk"),
         u("Oyunun \u00E7\u0131kt\u0131 \u00E7\u00F6z\u00FCn\u00FCrl\u00FC\u011F\u00FCn\u00FC ayarlar (kozmos.ini). De\u011Fi\u015Fiklik sonraki ba\u015Flatmada ge\u00E7erli olur."),
         {"1280x720", "1664x936", "1920x1080", "2560x1440", "3440x1440", "3840x2160"},
         {"1280x720 (HD)", "1664x936", "1920x1080 (FHD)", "2560x1440 (QHD)", "3440x1440 (UW)", "3840x2160 (4K)"}, "", false},
        {1, false, "picture", "display_mode", u("Ekran Modu"),
         u("\u00C7er\u00E7evesiz Tam Ekran veya Pencereli mod aras\u0131nda ge\u00E7i\u015F yapar (Alt+Enter ile de de\u011Fi\u015Fir)."),
         {"borderless", "windowed"},
         {u("\u00C7er\u00E7evesiz Tam Ekran"), "Pencereli"}, "", true},
        {1, false, "picture", "hdr", u("HDR10 G\u00F6r\u00FCnt\u00FC"),
         u("Windows HDR a\u00E7\u0131kken geni\u015F dinamik aral\u0131kl\u0131 renk ve parlakl\u0131k \u00E7\u0131kt\u0131s\u0131 verir (sonraki ba\u015Flatmada)."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", false},
        {1, false, "picture", "hdr_peak_brightness", u("HDR Tepe Parlakl\u0131\u011F\u0131 (Nit)"),
         u("HDR10 a\u00E7\u0131kken en parlak alanlar\u0131n tepe nit seviyesini canl\u0131 kalibre eder."),
         {"default", "400", "600", "800", "1000", "1200", "1500", "2000"},
         {u("Varsay\u0131lan"), "400 nit", "600 nit", "800 nit", "1000 nit", "1200 nit", "1500 nit", "2000 nit"}, "", true},
        {1, false, "picture", "hdr_black_level", u("HDR Siyah Seviyesi"),
         u("HDR10 karanl\u0131k alan kontrast\u0131n\u0131 ve g\u00F6lge derinli\u011Fini canl\u0131 ayarlar."),
         {"default", "0", "25", "50", "75", "100"},
         {u("Varsay\u0131lan"), "0 (Derin)", "25", "50 (Dengeli)", "75", "100"}, "", true},
        {1, false, "picture", "hdr_brightness", u("HDR Genel Parlakl\u0131k"),
         u("HDR10 sahne parlakl\u0131k seviyesini tepe noktas\u0131n\u0131 bozmadan canl\u0131 ayarlar."),
         {"default", "0", "25", "50", "75", "100"},
         {u("Varsay\u0131lan"), "0", "25", "50 (Dengeli)", "75", "100"}, "", true},
        {1, false, "picture", "hdr_paper_white", u("HDR Aray\u00FCz Beyaz\u0131 (Nit)"),
         u("HDR10 men\u00FC ve HUD yaz\u0131lar\u0131n\u0131n parlakl\u0131\u011F\u0131n\u0131 anl\u0131k ayarlar (Varsay\u0131lan: 150 nit)."),
         {"default", "80", "120", "150", "203", "250", "300"},
         {u("Varsay\u0131lan (150)"), "80 nit", "120 nit", "150 nit", "203 nit", "250 nit", "300 nit"}, "", true},
        {1, false, "picture", "gamma", u("Parlakl\u0131k / Gamma"),
         u("G\u00F6r\u00FCnt\u00FC parlakl\u0131k e\u011Frisini anl\u0131k d\u00FCzenler (oyun varsay\u0131lan\u0131: 15)."),
         {"default", "10", "12", "15", "18", "21", "24"},
         {u("Varsay\u0131lan"), "10 (Koyu)", "12", "15 (Dengeli)", "18", "21", "24 (Parlak)"}, "", true},
        {1, false, "picture", "sync_interval", u("V-Sync Aral\u0131\u011F\u0131"),
         u("Monit\u00F6r dikey senkronizasyon aral\u0131\u011F\u0131."),
         {"default", "1", "2", "3", "4"},
         {u("Varsay\u0131lan"), "1 (Tam Yenileme)", "2 (Yar\u0131m)", "3", "4"}, "", true},

        makeHdr(1, u("KAMERA & EKRAN EFEKTLER\u0130")),
        {1, false, "picture", "first_person", u("Birinci \u015Eah\u0131s G\u00F6r\u00FC\u015F (FPS)"),
         u("Y\u00FCr\u00FCrken ve ara\u00E7ta karakterin g\u00F6z\u00FCnden kamera (oyun i\u00E7inde F7 ile de de\u011Fi\u015Fir)."),
         {"default", "off", "on"}, {u("Varsay\u0131lan"), u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", true},
        {1, false, "picture", "first_person_fov", u("Birinci \u015Eah\u0131s G\u00F6r\u00FC\u015F A\u00E7\u0131s\u0131 (FOV)"),
         u("Birinci \u015Fah\u0131s kameras\u0131n\u0131n yatay g\u00F6r\u00FC\u015F a\u00E7\u0131s\u0131n\u0131 anl\u0131k geni\u015Fletir veya daralt\u0131r."),
         {"default", "75", "80", "85", "90", "95", "100", "110", "120"},
         {u("Varsay\u0131lan"), "75\xC2\xB0", "80\xC2\xB0", "85\xC2\xB0", "90\xC2\xB0", "95\xC2\xB0", "100\xC2\xB0", "110\xC2\xB0", "120\xC2\xB0"}, "", true},
        {1, true, "grafik", "alan_derinligi", u("Alan Derinli\u011Fi (DoF)"),
         u("Uzak arka plan bulan\u0131kl\u0131\u011F\u0131n\u0131 kapat\u0131p daha net g\u00F6r\u00FCnt\u00FC alman\u0131 sa\u011Flar (shader derlemesi nedeniyle sonraki ba\u015Flatmada)."),
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", false, false, true},
        {1, true, "grafik", "isi_pusu", u("Is\u0131 Puslanmas\u0131"),
         u("S\u0131cak hava ve asfalt \u00FCst\u00FC dalgalanma efektini a\u00E7ar veya kapat\u0131r (sonraki ba\u015Flatmada)."),
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", false, false, true},
        {1, true, "grafik", "vinyet", u("Vinyet (Kenar Karartma)"),
         u("Ekran k\u00F6\u015Felerindeki koyula\u015Ft\u0131rma efektini kapat\u0131p daha temiz g\u00F6r\u00FCnt\u00FC verir (sonraki ba\u015Flatmada)."),
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", false, false, true},

        // OYUN & SES (Page 3)
        makeHdr(3, u("OYUN & BA\u015ELATMA")),
        {3, true, "baslat", "konsol", u("Konsol Profili"),
         u("Hedef konsol donan\u0131m profilini se\u00E7er (Series X veya Series S). Yeniden ba\u015Flatmada ge\u00E7erli olur."),
         {"series-x", "series-s"},
         {"Xbox Series X (Ultra)", "Xbox Series S (Hafif)"}, "", false},
        {3, true, "baslat", "intro", u("Ba\u015Flang\u0131\u00E7 \u0130ntrosu"),
         u("Oyun a\u00E7\u0131l\u0131\u015F videolar\u0131n\u0131n oynat\u0131l\u0131p oynat\u0131lmayaca\u011F\u0131n\u0131 belirler."),
         {"0", "1"}, {u("Atla (Kapal\u0131)"), u("A\u00E7\u0131k")}, "", false, false, true},

        makeHdr(3, u("D\u0130L & SES")),
        {3, true, "ses", "altyazi", u("Altyaz\u0131 Dili"),
         u("Oyun i\u00E7i altyaz\u0131 dil tercihini belirler (kozmos.ini)."),
         {"auto", "tr-TR", "en-US", "de-DE", "fr-FR", "es-ES", "ru-RU"},
         {"Otomatik", u("T\u00FCrk\u00E7e"), "English", "Deutsch", u("Fran\u00E7ais"), u("Espa\u00F1ol"), "Russian"}, "", false},
        {3, true, "ses", "dublaj", u("Sesli Dublaj Dili"),
         u("Konu\u015Fma ve seslendirme dil tercihini belirler (kozmos.ini)."),
         {"auto", "tr-TR", "en-US"},
         {"Otomatik", u("T\u00FCrk\u00E7e Dublaj"), "English"}, "", false},
        {3, true, "ses", "ui_ses", u("Aray\u00FCz Ses Efektleri"),
         u("Launcher ve men\u00FC ge\u00E7i\u015F ses efektlerini a\u00E7ar veya kapat\u0131r."),
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}, "", false, false, true},
    };
}

void setLoadFromDisk() {
    initSetOpts();
    const std::wstring base = installBaseDir();
    const std::string sIni = readTextFile(base + L"\\data\\7952987A\\settings.ini");
    const std::string kIni = readTextFile(base + L"\\kozmos\\kozmos.ini");
    for (auto& o : g_setOpts) {
        if (o.isHeader) continue;
        const std::string& src = o.inKozmosIni ? kIni : sIni;
        std::string v = util::lower(iniGetRaw(src, o.key, ""));
        if (v.empty() && std::string(o.key) == "display_mode") {
            std::string ek = util::lower(iniGetRaw(kIni, "ekran", ""));
            if (ek == "windowed") v = "windowed";
            else if (ek == "borderless" || ek == "fullscreen") v = "borderless";
        }
        if (v.empty()) v = o.vals.front();
        o.cur = v;
    }
}

std::vector<int> setPageIndices(int page) {
    std::vector<int> out;
    for (size_t i = 0; i < g_setOpts.size(); ++i)
        if (g_setOpts[i].page == page) out.push_back(int(i));
    return out;
}

void setEnsureValidSel(const std::vector<int>& idxs, int& sel) {
    if (idxs.empty()) { sel = 0; return; }
    if (sel < 0 || sel >= int(idxs.size())) sel = 0;
    if (!g_setOpts[idxs[sel]].isHeader) return;
    for (int i = 0; i < int(idxs.size()); ++i) {
        if (!g_setOpts[idxs[i]].isHeader) { sel = i; return; }
    }
}

int setNextSelectable(const std::vector<int>& idxs, int cur, int dir) {
    const int n = int(idxs.size());
    if (n <= 0) return 0;
    int p = cur;
    for (int step = 0; step < n; ++step) {
        p = (p + dir + n) % n;
        if (!g_setOpts[idxs[p]].isHeader) return p;
    }
    return cur;
}

std::string setDisplayVal(const RStarOpt& o) {
    const std::string lc = util::lower(o.cur);
    for (size_t i = 0; i < o.vals.size(); ++i)
        if (util::lower(o.vals[i]) == lc) return o.disp[i];
    return o.cur.empty() ? std::string("default") : o.cur;
}

void setCycleOpt(RStarOpt& o, int dir) {
    if (o.isHeader || o.vals.empty()) return;
    int idx = 0;
    const std::string lc = util::lower(o.cur);
    for (size_t i = 0; i < o.vals.size(); ++i)
        if (util::lower(o.vals[i]) == lc) { idx = int(i); break; }
    const int n = int(o.vals.size());
    idx = (idx + dir + n) % n;
    o.cur = o.vals[idx];

    const std::wstring base = installBaseDir();
    const std::wstring sPath = base + L"\\data\\7952987A\\settings.ini";
    const std::wstring kPath = base + L"\\kozmos\\kozmos.ini";
    auto setLocalOpt = [&](const char* key, const std::string& val) {
        for (auto& so : g_setOpts) {
            if (!so.isHeader && std::string(so.key) == key) so.cur = val;
        }
    };

    if (o.inKozmosIni) {
        CreateDirectoryW((base + L"\\kozmos").c_str(), nullptr);
        std::string txt = readTextFile(kPath);
        txt = iniSetSectionRaw(txt, o.section, o.key, o.cur, false);
        util::writeFile(kPath, txt);

        if (std::string(o.key) == "alan_derinligi" || std::string(o.key) == "isi_pusu" || std::string(o.key) == "vinyet") {
            const char* skey = (std::string(o.key) == "alan_derinligi") ? "depth_of_field"
                             : (std::string(o.key) == "isi_pusu")       ? "heat_haze" : "vignette";
            std::string st = readTextFile(sPath);
            if (!st.empty()) {
                st = iniSetSectionRaw(st, "picture", skey, o.cur == "1" ? "on" : "off", true);
                util::writeFile(sPath, st);
            }
        } else if (std::string(o.key) == "kalite" && o.cur != "ozel") {
            const char* qv = "high";
            const char* rtv = "medium";
            const char* bvhv = "low";
            const char* grassv = "1";
            if (o.cur == "dusuk")      { qv = "low";    rtv = "low";    bvhv = "low";    grassv = "0.5"; }
            else if (o.cur == "orta")  { qv = "medium"; rtv = "low";    bvhv = "low";    grassv = "0.75"; }
            else if (o.cur == "ultra") { qv = "ultra";  rtv = "high";   bvhv = "medium"; grassv = "1.5"; }
            std::string st = readTextFile(sPath);
            if (!st.empty()) {
                static const char* const kQualKeys[] = {
                    "directional_shadow_quality", "global_illumination_quality",
                    "local_shadow_quality", "mirror_quality", "particle_quality", "reflection_quality",
                    "tessellation", "volumetrics_quality", "water_quality", "decal_quality",
                    "lighting_quality", "shadow_soft_shadows"
                };
                for (const char* qk : kQualKeys) {
                    st = iniSetSectionRaw(st, "untested", qk, qv, true);
                    setLocalOpt(qk, qv);
                }
                st = iniSetSectionRaw(st, "untested", "bvh_quality", bvhv, true);
                st = iniSetSectionRaw(st, "untested", "rt_directional_shadows", rtv, true);
                st = iniSetSectionRaw(st, "untested", "rt_local_shadows", rtv, true);
                st = iniSetSectionRaw(st, "untested", "grass_lod", grassv, true);
                st = iniSetSectionRaw(st, "untested", "lod_scale", grassv, true);
                util::writeFile(sPath, st);
            }
        }
    } else {
        std::string txt = readTextFile(sPath);
        if (txt.empty()) txt = "[picture]\r\n";
        txt = iniSetSectionRaw(txt, o.section, o.key, o.cur, true);

        // Akilli eslesme: upscaler / FG tutarliligi + display_mode kozmos.ini esitleme
        const std::string kstr = o.key;
        if (kstr == "upscaler") {
            if (o.cur == "fsr" || o.cur == "dlss" || o.cur == "xess") {
                txt = iniSetSectionRaw(txt, "picture", "frame_generator", o.cur, true);
                setLocalOpt("frame_generator", o.cur);
                if (o.cur == "fsr") {
                    const std::string fg = util::lower(iniGetRaw(txt, "frame_generation", "off"));
                    if (fg == "3x" || fg == "4x") {
                        txt = iniSetSectionRaw(txt, "picture", "frame_generation", "2x", true);
                        setLocalOpt("frame_generation", "2x");
                    }
                }
            } else if (o.cur == "off") {
                const std::string fg = util::lower(iniGetRaw(txt, "frame_generation", "off"));
                if (fg != "off" && fg != "default") {
                    txt = iniSetSectionRaw(txt, "picture", "frame_generation", "off", true);
                    setLocalOpt("frame_generation", "off");
                }
            }
        } else if (kstr == "display_mode") {
            std::string kt = readTextFile(kPath);
            if (!kt.empty()) {
                kt = iniSetSectionRaw(kt, "grafik", "ekran", o.cur, false);
                util::writeFile(kPath, kt);
            }
        } else if (std::string(o.section) == "untested") {
            std::string kt = readTextFile(kPath);
            if (!kt.empty()) {
                kt = iniSetSectionRaw(kt, "grafik", "kalite", "ozel", false);
                util::writeFile(kPath, kt);
            }
            setLocalOpt("kalite", "ozel");
        }
        util::writeFile(sPath, txt);
    }
    util::toast("%s: %s (%s)", o.label, setDisplayVal(o).c_str(),
                o.liveImmediate ? reinterpret_cast<const char*>(u8"An\u0131nda")
                                : reinterpret_cast<const char*>(u8"Yeniden ba\u015Flatma"));
}

struct CtlEntry {
    const char* iniKey;
    int cat;
    const char* label;
    const char* desc;
    std::string cur;
    std::vector<std::string> tuneVals;
    std::vector<std::string> tuneDisp;
};

const char* const kCtlTabNames[7] = {
    reinterpret_cast<const char*>(u8"Hareket"),
    reinterpret_cast<const char*>(u8"\u00C7at\u0131\u015Fma"),
    reinterpret_cast<const char*>(u8"Ara\u00E7"),
    reinterpret_cast<const char*>(u8"Hava"),
    reinterpret_cast<const char*>(u8"Etkile\u015Fim"),
    reinterpret_cast<const char*>(u8"Kamera & Men\u00FC"),
    reinterpret_cast<const char*>(u8"Fare & S\u00FCr\u00FC\u015F"),
};

const char* const kCtlCatTitles[7] = {
    reinterpret_cast<const char*>(u8"HAREKET & Y\u00DCR\u00DCY\u00DC\u015E"),
    reinterpret_cast<const char*>(u8"\u00C7ATI\u015EMA & S\u0130LAHLAR"),
    reinterpret_cast<const char*>(u8"ARA\u00C7 S\u00DCR\u00DC\u015E\u00DC & \u00C7ALMA"),
    reinterpret_cast<const char*>(u8"HAVA ARA\u00C7LARI (U\u00C7AK / HEL\u0130KOPTER)"),
    reinterpret_cast<const char*>(u8"ETK\u0130LE\u015E\u0130M, RADYO & D-PAD"),
    reinterpret_cast<const char*>(u8"KAMERA, MEN\u00DC & BAKI\u015E"),
    reinterpret_cast<const char*>(u8"FARE HASSAS\u0130YET\u0130, \u00C7ARK & S\u00DCR\u00DC\u015E"),
};

const char* kKozmosDefBinds =
    "# Kozmos Ozel tus duzeni (canli duzenleme: F10 -> Kontroller)\r\n"
    "# Bagaj / Yerine Koy / Sarjor: R, G | Etkilesim: Sag Ok | Radyo: Mouse3 veya Sol Ok\r\n"
    "# Araba surus: W/S gaz-fren, A/D direksiyon, Space el freni, N korna, H farlar\r\n"
    "Sensitivity = 0.135\r\nNativeAim = 1\r\nAimSensitivity = 0.0020\r\nInvertY = 0\r\nMenuMouse = 1\r\n"
    "Prompts = keys\r\nAutoPadLayout = 0\r\nKeyboardDriving = 1\r\nVehicleAutoCenter = off\r\nNativeActions = 1\r\n"
    "WheelWeaponSwitch = 0\r\nWheelArrows = 1\r\nWheelRecenter = 400\r\n"
    "Headlights = H\r\nQuickThrow = none\r\nSwitchShoulder = X\r\nDive = Ctrl\r\nVehicleAim = Mouse2\r\n"
    "Horn = N\r\nHandbrake = Space\r\nAircraftYawLeft = Q\r\nAircraftYawRight = E\r\n"
    "AircraftPitchForward = Shift\r\nAircraftPitchBack = Ctrl\r\nAircraftGear = G\r\nFocus = CapsLock, Mouse4\r\n"
    "RightStickMouse = Mouse5\r\nMoveUp = W\r\nMoveDown = S\r\nMoveLeft = A\r\nMoveRight = D\r\n"
    "Sprint = none\r\nSprintMode = tap\r\nRT = Mouse1\r\nLT = Mouse2\r\nA = Space, Enter\r\n"
    "B = Ctrl, Backspace\r\nX = R, G\r\nY = F\r\nLB = Tab, Q\r\nRB = E\r\nLS = Shift\r\nRS = C\r\n"
    "Menu = Esc, P\r\nView = M\r\nDpadUp = Up\r\nDpadDown = Down\r\nDpadLeft = Mouse3, Left\r\n"
    "DpadRight = Right\r\nLookUp = I\r\nLookDown = K\r\nLookLeft = J\r\nLookRight = L\r\n";

const char* kGta5DefBinds =
    "# Kozmos - GTA V PC Klasik tus duzeni\r\n"
    "Sensitivity = 0.135\r\nNativeAim = 1\r\nAimSensitivity = 0.0015\r\nInvertY = 0\r\nMenuMouse = 1\r\n"
    "Prompts = keys\r\nAutoPadLayout = 1\r\nKeyboardDriving = 1\r\nVehicleAutoCenter = off\r\nNativeActions = 1\r\n"
    "WheelWeaponSwitch = 1\r\nWheelArrows = 1\r\nWheelRecenter = 400\r\n"
    "Headlights = H\r\nQuickThrow = G\r\nSwitchShoulder = X\r\nDive = Ctrl\r\n"
    "VehicleAim = Mouse2\r\nHorn = N\r\nHandbrake = Space\r\nAircraftYawLeft = Q\r\nAircraftYawRight = E\r\n"
    "AircraftPitchForward = Shift\r\nAircraftPitchBack = Ctrl\r\nAircraftGear = G\r\nFocus = CapsLock, Mouse4\r\n"
    "RightStickMouse = Alt\r\nMoveUp = W\r\nMoveDown = S\r\nMoveLeft = A\r\nMoveRight = D\r\nSprint = none\r\n"
    "SprintMode = tap\r\nRT = Mouse1\r\nLT = Mouse2\r\nA = Shift, Enter\r\nB = R, Backspace\r\nX = Space, X\r\n"
    "Y = F\r\nLB = Tab\r\nRB = Q, Mouse5\r\nLS = Ctrl\r\nRS = C, Mouse3\r\nMenu = Esc\r\nView = V\r\n"
    "DpadUp = Up\r\nDpadDown = Down\r\nDpadLeft = Left\r\nDpadRight = E, Right\r\n"
    "LookUp = I\r\nLookDown = K\r\nLookLeft = J\r\nLookRight = L\r\n";

std::vector<CtlEntry> g_ctlBinds;
int g_ctlCat = 0;
int g_ctlRow = 0;
std::string g_ctlProfile = "kozmos-ozel";
bool g_ctlCapturing = false;
double g_ctlCaptureSince = 0.0;
bool g_ctlMousePrev[5] = {};
double g_ctlClosedUntil = 0.0;

void initCtlList() {
    if (!g_ctlBinds.empty()) return;
    auto u = [](const char* s) { return reinterpret_cast<const char*>(s); };
    g_ctlBinds = {
        {"MoveUp",               0, u("\u0130leri / Gaz"),
         u("Y\u00FCr\u00FCrken ileri gider; ara\u00E7ta gaz verir."), ""},
        {"MoveDown",             0, u("Geri / Fren"),
         u("Y\u00FCr\u00FCrken geri gider; ara\u00E7ta fren ve geri vites uygular."), ""},
        {"MoveLeft",             0, u("Sola Git / Direksiyon"),
         u("Karakteri sola ad\u0131mlar veya ara\u00E7 direksiyonunu sola \u00E7evirir."), ""},
        {"MoveRight",            0, u("Sa\u011Fa Git / Direksiyon"),
         u("Karakteri sa\u011Fa ad\u0131mlar veya ara\u00E7 direksiyonunu sa\u011Fa \u00E7evirir."), ""},
        {"A",                    0, u("Ko\u015F / Z\u0131pla / Onayla (A)"),
         u("T\u0131rmanma, z\u0131plama, ko\u015Fma ve men\u00FC onay i\u015Flemleri."), ""},
        {"Sprint",               0, u("Otomatik Ko\u015Fma (Sprint)"),
         u("A tu\u015Fundan ba\u011F\u0131ms\u0131z iste\u011Fe ba\u011Fl\u0131 ayr\u0131 depar tu\u015Fu."), ""},
        {"B",                    0, u("B\u0131rak / Geri Koy / \u0130ptal (B)"),
         u("Eldeki e\u015Fyay\u0131 b\u0131rak\u0131r veya geri koyar; siperden \u00E7\u0131kar, d\u00F6v\u00FC\u015F ve iptal tu\u015Fu."), ""},
        {"LS",                   0, u("\u00C7\u00F6mel / Gizlilik / Korna (LS)"),
         u("Y\u00FCr\u00FCrken e\u011Filme/gizlilik modu, ara\u00E7 i\u00E7inde korna."), ""},
        {"Dive",                 0, u("Su Alt\u0131 Dal\u0131\u015F"),
         u("Y\u00FCzerken su alt\u0131na dalar veya dal\u0131\u015F a\u00E7\u0131s\u0131n\u0131 y\u00F6netir."), ""},

        {"RT",                   1, u("Ate\u015F Et / Gaz (RT)"),
         u("Silahla ate\u015F eder; klasik tetik modunda ara\u00E7 gaz\u0131 verir."), ""},
        {"LT",                   1, u("Ni\u015Fan Al / Fren (LT)"),
         u("Ni\u015Fan al\u0131r veya kilitlenir; ara\u00E7ta s\u00FCr\u00FC\u015F freni/geri vites."), ""},
        {"X",                    1, u("Bagaja / Yerine Koy / \u015Earj\u00F6r (X)"),
         u("Ara\u00E7 bagaj\u0131nda silah/e\u015Fyay\u0131 yerine koyar veya al\u0131r; \u00E7at\u0131\u015Fmada \u015Farj\u00F6r de\u011Fi\u015Ftirir."), ""},
        {"LB",                   1, u("Silah \u00C7ark\u0131 (LB)"),
         u("Bas\u0131l\u0131 tutarak silah, e\u015Fya ve te\u00E7hizat \u00E7ark\u0131n\u0131 a\u00E7ar."), ""},
        {"RB",                   1, u("Siper Al / El Freni (RB)"),
         u("Y\u00FCr\u00FCrken duvara/siper arkasına ge\u00E7er; s\u00FCr\u00FC\u015Fte ikincil el freni."), ""},
        {"QuickThrow",           1, u("H\u0131zl\u0131 Bomba / Patlat"),
         u("Ni\u015Fan almadan h\u0131zl\u0131 el bombas\u0131 atar veya yerle\u015Ftirilen patlay\u0131c\u0131y\u0131 patlat\u0131r."), ""},
        {"SwitchShoulder",       1, u("Omuz Kameras\u0131 De\u011Fi\u015Ftir"),
         u("Ni\u015Fan al\u0131rken sa\u011F ve sol omuz kamera a\u00E7\u0131s\u0131 aras\u0131nda ge\u00E7i\u015F yapar."), ""},
        {"Focus",                1, u("Odak / \u00D6zel Yetenek"),
         u("Karakterin \u00F6zel yetene\u011Fini veya a\u011F\u0131r \u00E7ekim odak modunu tetikler."), ""},

        {"Y",                    2, u("Araca Bin / \u0130n / \u00C7al (Y)"),
         u("En yak\u0131n araca biner, iner veya kap\u0131s\u0131 kilitli ara\u00E7larda kilit k\u0131rma/ek eylem başlat\u0131r."), ""},
        {"Handbrake",            2, u("El Freni"),
         u("Ara\u00E7 drift ve ani duru\u015F el freni tu\u015Fu (Varsay\u0131lan: Space)."), ""},
        {"VehicleAim",           2, u("Ara\u00E7 \u0130\u00E7i Ni\u015Fan"),
         u("Ara\u00E7 s\u00FCrerken camdan d\u0131\u015Far\u0131 silahla ni\u015Fan alma/ate\u015F tu\u015Fu."), ""},
        {"Headlights",           2, u("Farlar"),
         u("Ara\u00E7 farlar\u0131n\u0131 k\u0131sa/uzun/kapal\u0131 modlar\u0131 aras\u0131nda de\u011Fi\u015Ftirir."), ""},
        {"Horn",                 2, u("Korna"),
         u("Ara\u00E7 kornas\u0131n\u0131 \u00E7alar (sinematik kamerada da \u00E7al\u0131\u015F\u0131r)."), ""},
        {"RightStickMouse",      2, u("Sa\u011F Analog Fare (Ara\u00E7 \u00C7alma)"),
         u("Bas\u0131l\u0131 tutuldu\u011Funda fareyi do\u011Frudan sa\u011F analog kola ba\u011Flar (kilit a\u00E7ma/bal\u0131k\u00E7\u0131l\u0131k)."), ""},

        {"AircraftYawLeft",      3, u("U\u00E7ak Sola Sapma (Yaw)"),
         u("U\u00E7ak veya helikopter kuyru\u011Funu sola d\u00F6nd\u00FCr\u00FCr."), ""},
        {"AircraftYawRight",     3, u("U\u00E7ak Sa\u011Fa Sapma (Yaw)"),
         u("U\u00E7ak veya helikopter kuyru\u011Funu sa\u011Fa d\u00F6nd\u00FCr\u00FCr."), ""},
        {"AircraftPitchForward", 3, u("U\u00E7ak Burun A\u015Fa\u011F\u0131 (Pitch)"),
         u("U\u00E7a\u011F\u0131n burnunu a\u015Fa\u011F\u0131 e\u011Fer / dal\u0131\u015Fa ge\u00E7er."), ""},
        {"AircraftPitchBack",    3, u("U\u00E7ak Burun Yukar\u0131 (Pitch)"),
         u("U\u00E7a\u011F\u0131n burnunu yukar\u0131 kald\u0131r\u0131r / t\u0131rman\u0131r."), ""},
        {"AircraftGear",         3, u("\u0130ni\u015F Tak\u0131m\u0131 A\u00E7 / Kapat"),
         u("U\u00E7ak ini\u015F tekerleklerini a\u00E7ar veya g\u00F6vde i\u00E7ine toplar."), ""},

        {"DpadLeft",             4, u("Radyo / Ara\u00E7 Men\u00FCs\u00FC (Sol)"),
         u("Ara\u00E7 i\u00E7i radyo/ek men\u00FCy\u00FC a\u00E7ar. A\u00E7\u0131kken fareyi Yukar\u0131/A\u015Fa\u011F\u0131/Sa\u011Fa/Sola kayd\u0131rabilirsin."), ""},
        {"DpadRight",            4, u("Bagaj / Kap\u0131 / Etkile\u015Fim (Sa\u011F)"),
         u("Bagaj kapa\u011F\u0131, NPC konu\u015Fmas\u0131 veya ba\u011Flamsal etkile\u015Fim eylemlerini ba\u015Flat\u0131r."), ""},
        {"DpadUp",               4, u("Telefon / Yukar\u0131 (\u00DCst)"),
         u("Oyun i\u00E7i ak\u0131ll\u0131 telefonu \u00E7\u0131kar\u0131r veya men\u00FCde yukar\u0131 gezinir."), ""},
        {"DpadDown",             4, u("Karakter / Harita (Alt)"),
         u("Karakter se\u00E7im tekerini a\u00E7ar veya mini haritay\u0131 geni\u015Fletir."), ""},

        {"RS",                   5, u("Arkaya Bak / Yak\u0131nla\u015Ft\u0131r (RS)"),
         u("Ara\u00E7ta veya yaya arkaya bakar; keskin ni\u015Fan\u0131 yak\u0131nla\u015Ft\u0131r\u0131r."), ""},
        {"View",                 5, u("Kamera A\u00E7\u0131s\u0131 / Harita (View)"),
         u("Kamera yak\u0131nl\u0131\u011F\u0131 ve sinematik bak\u0131\u015F modlar\u0131 aras\u0131nda ge\u00E7i\u015F yapar."), ""},
        {"Menu",                 5, u("Duraklatma Men\u00FCs\u00FC (Menu)"),
         u("Oyunun ana harita ve duraklatma men\u00FCs\u00FCn\u00FC a\u00E7ar."), ""},
        {"LookUp",               5, u("Kameray\u0131 Yukar\u0131 \u00C7evir"),
         u("Mini oyunlar (kilit a\u00E7ma/d\u00FCz kontak) i\u00E7in klavye Sa\u011F Analog Yukar\u0131."), ""},
        {"LookDown",             5, u("Kameray\u0131 A\u015Fa\u011F\u0131 \u00C7evir"),
         u("Mini oyunlar i\u00E7in klavye Sa\u011F Analog A\u015Fa\u011F\u0131."), ""},
        {"LookLeft",             5, u("Kameray\u0131 Sola \u00C7evir"),
         u("Mini oyunlar i\u00E7in klavye Sa\u011F Analog Sol."), ""},
        {"LookRight",            5, u("Kameray\u0131 Sa\u011Fa \u00C7evir"),
         u("Mini oyunlar i\u00E7in klavye Sa\u011F Analog Sa\u011F."), ""},

        {"Sensitivity",          6, u("Genel Kamera Hassasiyeti"),
         u("Silah/radyo \u00E7ark\u0131 ve sanal sa\u011F analog fare h\u0131z\u0131 (An\u0131nda uygulan\u0131r)."), "",
         {"0.08", "0.10", "0.135", "0.18", "0.24", "0.30"},
         {u("0.08 (A\u011F\u0131r)"), "0.10", u("0.135 (Dengeli)"), "0.18", "0.24", u("0.30 (H\u0131zl\u0131)")}},
        {"AimSensitivity",       6, u("Ni\u015Fan Alma Hassasiyeti"),
         u("1:1 do\u011Frudan kamera ve ni\u015Fan fare hassasiyeti (Oyun i\u00E7inde [ ve ] ile de de\u011Fi\u015Fir)."), "",
         {"0.0010", "0.0015", "0.0020", "0.0030", "0.0040"},
         {"0.0010 (Hassas)", "0.0015", "0.0020 (Dengeli)", "0.0030", u("0.0040 (H\u0131zl\u0131)")}},
        {"InvertY",              6, u("Dikey Kamera Tersi (Invert Y)"),
         u("Fareyi yukar\u0131 itince kameran\u0131n a\u015Fa\u011F\u0131 bakmas\u0131n\u0131 sa\u011Flar."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"KeyboardDriving",      6, u("Klavye Direksiyon Deste\u011Fi"),
         u("Ara\u00E7ta W/S gaz-fren ve A/D direksiyon tepkisini yumu\u015Fak PC s\u00FCr\u00FC\u015F\u00FCne ayarlar."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"VehicleAutoCenter",    6, u("Ara\u00E7 Kameras\u0131 Otomatik Ortala"),
         u("Ara\u00E7 s\u00FCrerken hareketsiz farenin arkas\u0131ndan kameray\u0131 arac\u0131n arkas\u0131na toplar (F8 tu\u015Fuyla da ge\u00E7i\u015F yapar)."), "",
         {"off", "auto", "on"}, {u("Kapal\u0131"), "Otomatik", u("A\u00E7\u0131k")}},
        {"WheelWeaponSwitch",    6, u("\u00C7arktan Silah Ge\u00E7i\u015Fi"),
         u("Y\u00FCr\u00FCrken fare tekerle\u011Fiyle h\u0131zl\u0131 silah de\u011Fi\u015Ftirme."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"WheelArrows",          6, u("\u00C7arkta Y\u00F6n Tu\u015Flar\u0131"),
         u("Silah/radyo \u00E7ark\u0131 a\u00E7\u0131kken klavye ok tu\u015Flar\u0131n\u0131n se\u00E7im yapmas\u0131na izin verir."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"WheelRecenter",        6, u("\u00C7ark Fare Ortalama"),
         u("Silah/radyo \u00E7ark\u0131nda fare durunca imlecin otomatik merkeze d\u00F6nme gecikmesi."), "",
         {"0", "200", "400", "800"},
         {u("Kapal\u0131"), "0.2 sn", "0.4 sn", "0.8 sn"}},
        {"SprintMode",           6, u("Ko\u015Fu Modu"),
         u("Tap: bir kez bas\u0131p ko\u015F / bas\u0131l\u0131 tut. Hold: yaln\u0131z bas\u0131l\u0131 tutarken depar atar."), "",
         {"tap", "hold"}, {u("Bas-\u00C7ek (Tap)"), u("Bas\u0131l\u0131 Tut (Hold)")}},
        {"NativeActions",        6, u("Yerel PC K\u0131sayol Tu\u015Flar\u0131"),
         u("Far, h\u0131zl\u0131 bomba, omuz de\u011Fi\u015Ftirme gibi ba\u011Flamsal PC tu\u015F k\u0131sayollar\u0131n\u0131 etkinle\u015Ftirir."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"NativeAim",            6, u("1:1 Do\u011Frudan Fare Ni\u015Fan\u0131"),
         u("Gecikmesiz ger\u00E7ek 1:1 PC fare kameras\u0131 (Yeniden ba\u015Flatma gerektirir)."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"MenuMouse",            6, u("Oyun Men\u00FC Fare Deste\u011Fi"),
         u("Oyunun kendi duraklatma ve ma\u011Faza men\u00FClerinde fare imlecini kullan\u0131r (Yeniden ba\u015Flatma)."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"AutoPadLayout",        6, u("Otomatik Kumanda \u015Eemas\u0131"),
         u("Tak\u0131l\u0131 fiziksel kontrolc\u00FCye g\u00F6re \u00F6zel d\u00FCzeni otomatik e\u015Fle\u015Ftirir."), "",
         {"0", "1"}, {u("Kapal\u0131"), u("A\u00E7\u0131k")}},
        {"Prompts",              6, u("Ekrandaki Tu\u015F Simgeleri"),
         u("Oyun i\u00E7inde g\u00F6sterilen tu\u015F ipucu ikonlar\u0131n\u0131 se\u00E7er (Yeniden ba\u015Flatma)."), "",
         {"auto", "keys", "xbox", "playstation"},
         {"Otomatik", "Klavye", "Xbox", "PlayStation"}},
    };
}

std::string ctlEntryDisp(const CtlEntry& b) {
    if (!b.tuneVals.empty()) {
        const std::string lc = util::lower(b.cur);
        for (size_t i = 0; i < b.tuneVals.size(); ++i)
            if (util::lower(b.tuneVals[i]) == lc && i < b.tuneDisp.size()) return b.tuneDisp[i];
    }
    return b.cur.empty() ? std::string("none") : b.cur;
}

void ctlLoadFromDisk() {
    initCtlList();
    const std::wstring base = installBaseDir();
    const std::string kIni = readTextFile(base + L"\\kozmos\\kozmos.ini");
    std::string prof = util::lower(iniGetRaw(kIni, "tus_profili", ""));
    if (prof.empty()) prof = util::lower(iniGetRaw(kIni, "tus_duzeni", "kozmos-ozel"));
    g_ctlProfile = (prof == "gta5-klasik") ? "gta5-klasik" : "kozmos-ozel";
    std::string data = readTextFile(base + L"\\vodka\\bindings.ini");
    const std::string fb = (g_ctlProfile == "gta5-klasik") ? kGta5DefBinds : kKozmosDefBinds;
    if (data.empty()) data = fb;
    for (auto& b : g_ctlBinds) {
        std::string v = iniGetRaw(data, b.iniKey, "");
        if (v.empty()) v = iniGetRaw(fb, b.iniKey, "none");
        b.cur = v.empty() ? "none" : v;
    }
}

std::vector<int> ctlCatIndices(int cat) {
    std::vector<int> out;
    for (size_t i = 0; i < g_ctlBinds.size(); ++i)
        if (g_ctlBinds[i].cat == cat) out.push_back(int(i));
    return out;
}

void ctlSaveKeyLive(const std::string& iniKey, const std::string& val) {
    const std::wstring base = installBaseDir();
    CreateDirectoryW((base + L"\\vodka").c_str(), nullptr);
    CreateDirectoryW((base + L"\\kozmos").c_str(), nullptr);
    CreateDirectoryW((base + L"\\kozmos\\bindings").c_str(), nullptr);
    const std::string fb = (g_ctlProfile == "gta5-klasik") ? kGta5DefBinds : kKozmosDefBinds;
    const std::wstring livePath = base + L"\\vodka\\bindings.ini";
    std::string liveTxt = readTextFile(livePath);
    if (liveTxt.empty()) liveTxt = fb;
    liveTxt = iniSetRaw(liveTxt, iniKey, val, true);
    util::writeFile(livePath, liveTxt);

    const std::wstring profPath = base + L"\\kozmos\\bindings\\" + util::toWide(g_ctlProfile) + L".ini";
    std::string profTxt = readTextFile(profPath);
    if (profTxt.empty()) profTxt = fb;
    profTxt = iniSetRaw(profTxt, iniKey, val, true);
    util::writeFile(profPath, profTxt);
}

void ctlApplyProfileLive(const std::string& profile, bool forceDefault) {
    g_ctlProfile = (profile == "gta5-klasik") ? "gta5-klasik" : "kozmos-ozel";
    const std::wstring base = installBaseDir();
    CreateDirectoryW((base + L"\\vodka").c_str(), nullptr);
    CreateDirectoryW((base + L"\\kozmos").c_str(), nullptr);
    CreateDirectoryW((base + L"\\kozmos\\bindings").c_str(), nullptr);

    const std::string defTxt = (g_ctlProfile == "gta5-klasik") ? kGta5DefBinds : kKozmosDefBinds;
    const std::wstring profPath = base + L"\\kozmos\\bindings\\" + util::toWide(g_ctlProfile) + L".ini";
    std::string txt = forceDefault ? "" : readTextFile(profPath);
    if (txt.empty()) txt = defTxt;
    util::writeFile(profPath, txt);
    util::writeFile(base + L"\\vodka\\bindings.ini", txt);

    std::string kIni = readTextFile(base + L"\\kozmos\\kozmos.ini");
    kIni = iniSetSectionRaw(kIni, "kontrol", "tus_profili", g_ctlProfile, false);
    util::writeFile(base + L"\\kozmos\\kozmos.ini", kIni);
    ctlLoadFromDisk();
}

std::string vkToVodkaName(DWORD vk) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, char(vk));
    if (vk >= '0' && vk <= '9') return std::string(1, char(vk));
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
    case VK_F1: return "F1";   case VK_F2: return "F2";   case VK_F3: return "F3";   case VK_F4: return "F4";
    case VK_F5: return "F5";   case VK_F6: return "F6";   case VK_F7: return "F7";   case VK_F8: return "F8";
    case VK_F9: return "F9";   case VK_F10: return "F10"; case VK_F11: return "F11"; case VK_F12: return "F12";
    case VK_NUMPAD0: return "Numpad0"; case VK_NUMPAD1: return "Numpad1";
    case VK_NUMPAD2: return "Numpad2"; case VK_NUMPAD3: return "Numpad3";
    case VK_NUMPAD4: return "Numpad4"; case VK_NUMPAD5: return "Numpad5";
    case VK_NUMPAD6: return "Numpad6"; case VK_NUMPAD7: return "Numpad7";
    case VK_NUMPAD8: return "Numpad8"; case VK_NUMPAD9: return "Numpad9";
    case VK_OEM_MINUS: return "-";
    case VK_OEM_PLUS: return "=";
    case VK_OEM_4: return "[";
    case VK_OEM_6: return "]";
    case VK_OEM_1: return ";";
    case VK_OEM_7: return "'";
    case VK_OEM_COMMA: return ",";
    case VK_OEM_PERIOD: return ".";
    case VK_OEM_2: return "/";
    case VK_OEM_5: return "\\";
    case VK_OEM_3: return "`";
    }
    return "";
}

void ctlStartCapture() {
    g_ctlCapturing = true;
    g_ctlCaptureSince = util::now();
    static const int kMouseVks[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    for (int i = 0; i < 5; ++i) g_ctlMousePrev[i] = (GetAsyncKeyState(kMouseVks[i]) & 0x8000) != 0;
}

std::string formatKeycapToken(const std::string& raw) {
    const std::string lc = util::lower(util::trim(raw));
    if (lc.empty() || lc == "none" || lc == "off" || lc == "unbound")
        return reinterpret_cast<const char*>(u8"Atanmad\u0131");
    if (lc == "space") return reinterpret_cast<const char*>(u8"Bo\u015Fluk");
    if (lc == "mouse1") return reinterpret_cast<const char*>(u8"Sol T\u0131k");
    if (lc == "mouse2") return reinterpret_cast<const char*>(u8"Sa\u011F T\u0131k");
    if (lc == "mouse3") return reinterpret_cast<const char*>(u8"Orta T\u0131k");
    if (lc == "mouse4") return "Fare 4";
    if (lc == "mouse5") return "Fare 5";
    if (lc == "left") return reinterpret_cast<const char*>(u8"\u2190 Sol");
    if (lc == "right") return reinterpret_cast<const char*>(u8"\u2192 Sa\u011F");
    if (lc == "up") return reinterpret_cast<const char*>(u8"\u2191 Yukar\u0131");
    if (lc == "down") return reinterpret_cast<const char*>(u8"\u2193 A\u015Fa\u011F\u0131");
    if (lc == "backspace") return "Geri";
    return util::trim(raw);
}

std::vector<std::string> wrapLines(const std::string& text, float maxW, float sz, int maxLines) {
    std::vector<std::string> lines;
    std::istringstream iss(text);
    std::string word, cur;
    while (iss >> word) {
        std::string cand = cur.empty() ? word : (cur + " " + word);
        if (!cur.empty() && ui::textWidth(cand, sz) > maxW) {
            lines.push_back(cur);
            if (int(lines.size()) >= maxLines) return lines;
            cur = word;
        } else {
            cur = std::move(cand);
        }
    }
    if (!cur.empty() && int(lines.size()) < maxLines) lines.push_back(cur);
    return lines;
}

uint32_t lerpRgba(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int sh = 0; sh <= 24; sh += 8) {
        const float ca = float((a >> sh) & 0xFFu);
        const float cb = float((b >> sh) & 0xFFu);
        out |= uint32_t(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

struct F10Tex {
    int panel = -2, header = -2, sidebar = -2, footer = -2, descCard = -2, secBar = -2;
    int rowIdle = -2, rowSel = -2, tabAct = -2, tabIdle = -2, subAct = -2, subIdle = -2;
    int togOn = -2, togOff = -2, pill = -2, pillSel = -2, segOn = -2, segOff = -2;
    int cap = -2, capSel = -2, scrTrack = -2, scrThumb = -2, badge = -2, kzBadge = -2;
    void loadAll() {
        if (panel != -2) return;
        auto load = [](const wchar_t* name) -> int {
            const std::wstring w = util::dataDir() + L"ui\\" + name;
            return util::fileExists(w) ? createTexture(util::toUtf8(w).c_str()) : -1;
        };
        panel    = load(L"f10_panel.png");
        header   = load(L"f10_header.png");
        sidebar  = load(L"f10_sidebar.png");
        footer   = load(L"f10_footer.png");
        descCard = load(L"f10_desc_card.png");
        secBar   = load(L"f10_sec_bar.png");
        rowIdle  = load(L"f10_row_idle.png");
        rowSel   = load(L"f10_row_sel.png");
        tabAct   = load(L"f10_tab_act.png");
        tabIdle  = load(L"f10_tab_idle.png");
        subAct   = load(L"f10_subtab_act.png");
        subIdle  = load(L"f10_subtab_idle.png");
        togOn    = load(L"f10_toggle_on.png");
        togOff   = load(L"f10_toggle_off.png");
        pill     = load(L"f10_pill.png");
        pillSel  = load(L"f10_pill_sel.png");
        segOn    = load(L"f10_seg_on.png");
        segOff   = load(L"f10_seg_off.png");
        cap      = load(L"f10_keycap.png");
        capSel   = load(L"f10_keycap_sel.png");
        scrTrack = load(L"f10_scroll_track.png");
        scrThumb = load(L"f10_scroll_thumb.png");
        badge    = load(L"f10_badge.png");
        kzBadge  = load(L"f10_kz_badge.png");
    }
};
F10Tex g_f10Tex;

void drawToggleSwitch(float px, float py, float ph, bool on, bool sel, float px1, float py1) {
    const float swW = 0.044f, swH = ph * 0.66f;
    const float swX = px, swY = py + (ph - swH) * 0.5f;
    const int tex = on ? g_f10Tex.togOn : g_f10Tex.togOff;
    if (tex >= 0) {
        drawImage(tex, swX, swY, swW, swH, sel ? 1.0f : 0.92f);
        return;
    }
    const uint32_t trackCol = on ? (sel ? 0xFF3CACEEu : 0xD62A8FD8u) : (sel ? 0x202532F0u : 0x161A24EEu);
    const uint32_t borderCol = on ? 0xFF3CACFFu : (sel ? 0xFFFFFF48u : 0xFFFFFF22u);
    drawRect(swX, swY, swW, swH, trackCol);
    drawRect(swX, swY, swW, py1, borderCol);
    drawRect(swX, swY + swH - py1, swW, py1, borderCol);
    drawRect(swX, swY, px1, swH, borderCol);
    drawRect(swX + swW - px1, swY, px1, swH, borderCol);

    const float knobW = swH * 0.78f, knobH = swH - py1 * 4.0f;
    const float knobX = on ? (swX + swW - knobW - px1 * 3.0f) : (swX + px1 * 3.0f);
    const float knobY = swY + py1 * 2.0f;
    drawRect(knobX, knobY, knobW, knobH, on ? 0xFFFFFFFFu : 0xA8B2C6FFu);
}

void ctlDrawOverlay(double now) {
    g_f10Tex.loadAll();
    const float dt = (g_ctlLastTick > 0.0) ? float(std::min(0.05, std::max(0.001, now - g_ctlLastTick))) : 0.016f;
    g_ctlLastTick = now;

    const float x = 0.095f, y = 0.060f, w = 0.810f, h = 0.880f;
    const float px1 = ui::PX(1.0f), py1 = ui::PY(1.0f);

    // 1. Arka plan perde + derin golge + Vice City Neon panel
    drawRect(0.0f, 0.0f, 1.0f, 1.0f, 0x040509CCu);
    drawRect(x - ui::PX(6.0f), y + ui::PY(8.0f), w + ui::PX(12.0f), h + ui::PY(14.0f), 0x00000084u);
    if (g_f10Tex.panel >= 0) {
        drawImage(g_f10Tex.panel, x, y, w, h, 0.98f);
    } else {
        drawRect(x - ui::PX(2.0f), y + ui::PY(3.0f), w + ui::PX(4.0f), h + ui::PY(5.0f), 0x0000009Eu);
        drawRect(x, y, w, h, 0x100B1CF4u);
        drawRect(x, y, w, py1 * 2.5f, 0xFF3CACCCu);
        drawRect(x, y, px1, h, 0xFFFFFF1Eu);
        drawRect(x + w - px1, y, px1, h, 0xFFFFFF1Eu);
        drawRect(x, y + h - py1, w, py1, 0xFFFFFF22u);
    }

    auto txtSh = [&](const char* s, float tx, float cy, float sz, uint32_t col, int align, bool shadow) {
        const float ty = cy - sz * (0.74f - ui::settings.textNudge);
        if (shadow) drawText(s, tx + px1, ty + py1, sz, 0x000000C8u, align);
        drawText(s, tx, ty, sz, col, align);
    };
    auto txt = [&](const char* s, float tx, float cy, float sz, uint32_t col, int align) {
        txtSh(s, tx, cy, sz, col, align, true);
    };

    const float pad = 0.018f;
    const float headerH = 0.072f;
    if (g_f10Tex.header >= 0) {
        drawImage(g_f10Tex.header, x, y, w, headerH, 0.99f);
    } else {
        drawRect(x, y + py1 * 3.0f, w, headerH - py1 * 3.0f, 0x160F26EAu);
        drawRect(x, y + headerH, w, py1, 0xFFFFFF1Cu);
    }

    // Sol ust KZ rozeti + baslik
    const float badgeX = x + pad, badgeY = y + 0.017f, badgeW = 0.032f, badgeH = 0.038f;
    if (g_f10Tex.kzBadge >= 0) {
        drawImage(g_f10Tex.kzBadge, badgeX, badgeY, badgeW, badgeH, 0.98f);
    } else {
        drawRect(badgeX, badgeY, badgeW, badgeH, 0x221638F0u);
        drawRect(badgeX, badgeY, badgeW, py1 * 1.5f, 0xFF3CACE0u);
        drawRect(badgeX, badgeY + badgeH - py1 * 1.5f, badgeW, py1 * 1.5f, 0xFF56B890u);
    }
    txt("KZ", badgeX + badgeW * 0.5f, badgeY + badgeH * 0.5f, 0.0156f, 0xFF3CACFFu, 1);

    const float hdrTxtX = badgeX + badgeW + 0.012f;
    txt(reinterpret_cast<const char*>(u8"KOZMOS  \u2022  OYUN \u0130\u00C7\u0130 AYARLAR"),
        hdrTxtX, y + 0.025f, 0.0205f, 0xF4F6FAFFu, 0);
    txt(reinterpret_cast<const char*>(u8"Grand Theft Auto VI PC  \u2022  Canl\u0131 Grafik, Ekran, Tu\u015F & Ses Yap\u0131land\u0131rmas\u0131"),
        hdrTxtX, y + 0.050f, 0.0128f, 0x9BA3B4FFu, 0);

    // Sag ust rozet: CANLI SENKRON + Kontrollerde Profil rozeti
    const float syncW = 0.135f, syncH = 0.030f;
    const float syncX = x + w - pad - syncW, syncY = y + 0.021f;
    if (g_f10Tex.badge >= 0) {
        drawImage(g_f10Tex.badge, syncX, syncY, syncW, syncH, 0.96f);
    } else {
        drawRect(syncX, syncY, syncW, syncH, 0x0A2E3440u);
        drawRect(syncX, syncY, syncW, py1, 0x00F5D4A0u);
        drawRect(syncX, syncY + syncH - py1, syncW, py1, 0x00F5D470u);
    }
    drawRect(syncX + 0.011f, syncY + syncH * 0.5f - 0.0030f, 0.0045f, 0.0065f, 0x00F5D4FFu);
    txt(reinterpret_cast<const char*>(u8"CANLI SENKRON"),
        syncX + 0.022f, syncY + syncH * 0.5f, 0.0122f, 0x66FBE8FFu, 0);

    if (g_menuPage == 2) {
        const float pw = 0.195f, ph = 0.030f, px = syncX - pw - 0.008f, py = syncY;
        const std::string profLbl = std::string(reinterpret_cast<const char*>(u8"[Tab] Profil: ")) +
            (g_ctlProfile == "gta5-klasik"
                ? reinterpret_cast<const char*>(u8"GTA V Klasik")
                : reinterpret_cast<const char*>(u8"Kozmos \u00D6zel"));
        if (g_f10Tex.pillSel >= 0) {
            drawImage(g_f10Tex.pillSel, px, py, pw, ph, 0.96f);
        } else {
            drawRect(px, py, pw, ph, 0x1E1534F0u);
            drawRect(px, py, pw, py1, 0xFF56B8C0u);
            drawRect(px, py + ph - py1, pw, py1, 0xFF56B880u);
        }
        txt(profLbl.c_str(), px + pw * 0.5f, py + ph * 0.5f, 0.0126f, 0xFF99D6FFu, 1);
    }

    // 2. Sol Kenar Cubugu (Sidebar) ve Sag Calisma Alani
    const float bodyY = y + headerH;
    const float footH = 0.044f;
    const float footY = y + h - footH;
    const float bodyH = footY - bodyY;
    const float sideW = 0.175f;
    const float workX = x + sideW;
    const float workW = w - sideW;

    if (g_f10Tex.sidebar >= 0) {
        drawImage(g_f10Tex.sidebar, x, bodyY, sideW, bodyH, 0.97f);
    } else {
        drawRect(x, bodyY, sideW, bodyH, 0x130C22ECu);
        drawRect(workX - px1, bodyY, px1, bodyH, 0xFFFFFF18u);
    }
    if (g_f10Tex.footer >= 0) {
        drawImage(g_f10Tex.footer, x, footY, w, footH, 0.98f);
    } else {
        drawRect(x, footY, w, py1, 0xFFFFFF1Cu);
        drawRect(x, footY + py1, w, footH - py1, 0x0E0919F2u);
    }

    static const char* const kPageNames[4] = {
        reinterpret_cast<const char*>(u8"GRAF\u0130K"),
        reinterpret_cast<const char*>(u8"EKRAN"),
        reinterpret_cast<const char*>(u8"KONTROLLER"),
        reinterpret_cast<const char*>(u8"OYUN & SES")
    };
    static const char* const kPageSubs[4] = {
        reinterpret_cast<const char*>(u8"DLSS, FG, Kalite"),
        reinterpret_cast<const char*>(u8"Mod, FPS, Efektler"),
        reinterpret_cast<const char*>(u8"Tu\u015Flar & Fare"),
        reinterpret_cast<const char*>(u8"Dublaj, Altyaz\u0131")
    };

    const float sbPad = 0.012f;
    const float sbCardW = sideW - sbPad * 2.0f;
    const float sbCardH = 0.068f, sbGap = 0.008f;
    float sbCurY = bodyY + 0.016f;
    for (int p = 0; p < 4; ++p) {
        const bool active = (p == g_menuPage);
        const int tabTex = active ? g_f10Tex.tabAct : g_f10Tex.tabIdle;
        if (tabTex >= 0) {
            drawImage(tabTex, x + sbPad, sbCurY, sbCardW, sbCardH, active ? 0.99f : 0.90f);
        } else {
            drawRect(x + sbPad, sbCurY, sbCardW, sbCardH, active ? 0xECEFF4F8u : 0x1B132ED8u);
            if (active) {
                drawRect(x + sbPad, sbCurY, 0.0036f, sbCardH, 0xFF3CACFFu);
                drawRect(x + sbPad, sbCurY, sbCardW, py1, 0xFFFFFF88u);
            } else {
                drawRect(x + sbPad, sbCurY + sbCardH - py1, sbCardW, py1, 0xFFFFFF10u);
            }
        }
        txtSh(kPageNames[p], x + sbPad + 0.015f, sbCurY + 0.023f, 0.0148f,
              active ? 0x0B0D14FFu : 0xD8DEE9FFu, 0, !active);
        txtSh(kPageSubs[p], x + sbPad + 0.015f, sbCurY + 0.047f, 0.0118f,
              active ? 0x384050FFu : 0x768096FFu, 0, !active);
        sbCurY += sbCardH + sbGap;
    }

    // Sol alt kisayol rehberi
    const float legY = footY - 0.135f;
    drawRect(x + sbPad, legY - 0.008f, sbCardW, py1, 0xFFFFFF16u);
    txt(reinterpret_cast<const char*>(u8"KISAYOLLAR"), x + sbPad + 0.004f, legY + 0.008f, 0.0112f, 0x757F94FFu, 0);
    static const char* const kLeg[5][2] = {
        {"F4",  reinterpret_cast<const char*>(u8"Mod Men\u00FCs\u00FC")},
        {"F10", reinterpret_cast<const char*>(u8"Kozmos Ayarlar")},
        {"F2",  reinterpret_cast<const char*>(u8"Co-op (Beta)")},
        {"Home",reinterpret_cast<const char*>(u8"Kozmos M\u00FCzik")},
        {"F12", reinterpret_cast<const char*>(u8"\u00C7ekirdek Panel")},
    };
    for (int li = 0; li < 5; ++li) {
        const float ly = legY + 0.028f + float(li) * 0.020f;
        txt(kLeg[li][0], x + sbPad + 0.004f, ly, 0.0114f, 0xFF56B8E8u, 0);
        txt(kLeg[li][1], x + sbPad + 0.042f, ly, 0.0114f, 0xA6AFC2FFu, 0);
    }

    const float wp = 0.020f;
    const float innerW = workW - wp * 2.0f;

    // 3. Sayfa Icerigi: GRAFIK (0), EKRAN (1), OYUN & SES (3)
    if (g_menuPage != 2) {
        const std::vector<int> idxs = setPageIndices(g_menuPage);
        int& sel = g_setSel[g_menuPage];
        int& scroll = g_setScroll[g_menuPage];
        setEnsureValidSel(idxs, sel);

        constexpr int kMaxVis = 9;
        if (sel < scroll) scroll = sel;
        if (sel >= scroll + kMaxVis) scroll = sel - kMaxVis + 1;
        // Baslik satiri ustte kalmissa birlikte goster
        if (scroll > 0 && sel == scroll && g_setOpts[idxs[scroll - 1]].isHeader) scroll -= 1;
        const int maxSc = std::max(0, int(idxs.size()) - kMaxVis);
        if (scroll < 0) scroll = 0;
        if (scroll > maxSc) scroll = maxSc;

        // Secim animasyonu (lerp)
        const float targetVis = float(sel - scroll);
        if (!g_selAnimInit[g_menuPage]) {
            g_selAnimVis[g_menuPage] = targetVis;
            g_selAnimInit[g_menuPage] = true;
        } else {
            g_selAnimVis[g_menuPage] += (targetVis - g_selAnimVis[g_menuPage]) * (1.0f - std::exp(-dt * 22.0f));
            if (std::fabs(targetVis - g_selAnimVis[g_menuPage]) < 0.004f) g_selAnimVis[g_menuPage] = targetVis;
        }

        const float listY = bodyY + 0.016f;
        const float rowH = 0.053f, rowGap = 0.0065f;
        const float trackReserve = (int(idxs.size()) > kMaxVis) ? 0.012f : 0.0f;
        const float listW = innerW - trackReserve;

        // Hareketli secim vurgusu arka planda (Pearl Ivory)
        const float animY = listY + g_selAnimVis[g_menuPage] * (rowH + rowGap);
        if (!idxs.empty() && g_selAnimVis[g_menuPage] >= -0.2f && g_selAnimVis[g_menuPage] <= float(kMaxVis - 1) + 0.2f) {
            if (g_f10Tex.rowSel >= 0) {
                drawImage(g_f10Tex.rowSel, workX + wp, animY, listW, rowH, 0.99f);
            } else {
                drawRect(workX + wp, animY, listW, rowH, 0xECEFF4F8u);
                drawRect(workX + wp, animY, 0.0038f, rowH, 0xFF3CACFFu);
                drawRect(workX + wp, animY, listW, py1, 0xFFFFFF88u);
            }
        }

        const int endIdx = std::min(int(idxs.size()), scroll + kMaxVis);
        for (int vis = 0, i = scroll; i < endIdx; ++i, ++vis) {
            const RStarOpt& o = g_setOpts[idxs[i]];
            const float ry = listY + float(vis) * (rowH + rowGap);

            if (o.isHeader) {
                if (g_f10Tex.secBar >= 0) {
                    drawImage(g_f10Tex.secBar, workX + wp, ry + 0.005f, listW, rowH - 0.010f, 0.95f);
                } else {
                    drawRect(workX + wp + 0.002f, ry + rowH * 0.56f, 0.009f, py1 * 2.5f, 0xFF3CACEEu);
                }
                txt(o.label, workX + wp + 0.018f, ry + rowH * 0.52f, 0.0124f, 0xFF56B8F0u, 0);
                if (g_f10Tex.secBar < 0) {
                    const float tw = ui::textWidth(o.label, 0.0122f);
                    const float lx = workX + wp + 0.024f + tw;
                    if (lx < workX + wp + listW - 0.01f)
                        drawRect(lx, ry + rowH * 0.56f, workX + wp + listW - lx, py1, 0xFFFFFF18u);
                }
                continue;
            }

            const bool isSel = (i == sel);
            if (!isSel) {
                if (g_f10Tex.rowIdle >= 0) {
                    drawImage(g_f10Tex.rowIdle, workX + wp, ry, listW, rowH, 0.92f);
                } else {
                    drawRect(workX + wp, ry, listW, rowH, 0x1B132EA8u);
                    drawRect(workX + wp, ry + rowH - py1, listW, py1, 0xFFFFFF10u);
                }
            }

            // Canli / Yeniden Baslatma durum noktasi
            const uint32_t dotCol = isSel
                ? (o.liveImmediate ? 0x009E88FFu : 0xC71F7EFFu)
                : (o.liveImmediate ? 0x00F5D4FFu : 0xFF3CACFFu);
            drawRect(workX + wp + 0.012f, ry + rowH * 0.5f - 0.0025f, 0.0040f, 0.0055f, dotCol);

            txtSh(ui::fitText(o.label, listW * 0.54f, 0.0156f).c_str(),
                  workX + wp + 0.024f, ry + rowH * 0.5f, 0.0156f,
                  isSel ? 0x0B0D14FFu : 0xD8DEE9FFu, 0, !isSel);

            if (o.isToggle) {
                const bool isOn = (o.cur == "1" || util::lower(o.cur) == "on");
                const float swAreaX = workX + wp + listW - 0.056f;
                const char* stTxt = setDisplayVal(o).c_str();
                const uint32_t stCol = isSel
                    ? (isOn ? 0x0B0D14FFu : 0x454D5EFFu)
                    : (isOn ? 0xFF3CACFFu : 0x8E97ABFFu);
                txtSh(stTxt, swAreaX - 0.010f, ry + rowH * 0.5f, 0.0140f, stCol, 2, !isSel);
                drawToggleSwitch(swAreaX, ry, rowH, isOn, isSel, px1, py1);
            } else {
                const float pillW = 0.228f, pillH = rowH - 0.013f;
                const float pillX = workX + wp + listW - 0.008f - pillW;
                const float pillY = ry + 0.0065f;
                const int pTex = isSel ? g_f10Tex.pillSel : g_f10Tex.pill;
                if (pTex >= 0) {
                    drawImage(pTex, pillX, pillY, pillW, pillH, isSel ? 0.99f : 0.92f);
                } else {
                    drawRect(pillX, pillY, pillW, pillH, isSel ? 0x211738F8u : 0x171028E0u);
                    drawRect(pillX, pillY, pillW, py1, isSel ? 0xFF56B8C8u : 0xFFFFFF22u);
                    drawRect(pillX, pillY + pillH - py1, pillW, py1, isSel ? 0xFF56B880u : 0xFFFFFF14u);
                }

                if (isSel) {
                    txt("<", pillX + 0.014f, pillY + pillH * 0.5f - 0.0015f, 0.0145f, 0xFF3CACFFu, 1);
                    txt(">", pillX + pillW - 0.014f, pillY + pillH * 0.5f - 0.0015f, 0.0145f, 0xFF3CACFFu, 1);
                }
                const std::string valTxt = ui::fitText(setDisplayVal(o), pillW - 0.048f, 0.0142f);
                txt(valTxt.c_str(), pillX + pillW * 0.5f, pillY + pillH * 0.5f - 0.0015f,
                    0.0142f, isSel ? 0xF5F7FAFFu : 0xBCC5D8FFu, 1);

                const int nVals = int(o.vals.size());
                if (nVals > 1 && nVals <= 9) {
                    const float segGap = 0.0030f;
                    const float barW = (pillW - 0.046f - segGap * float(nVals - 1)) / float(nVals);
                    const float segH = std::max(0.0036f, py1 * 3.0f);
                    const float segY = pillY + pillH - segH - py1 * 0.6f;
                    int curI = 0;
                    const std::string lcCur = util::lower(o.cur);
                    for (int vi = 0; vi < nVals; ++vi)
                        if (util::lower(o.vals[vi]) == lcCur) { curI = vi; break; }
                    for (int vi = 0; vi < nVals; ++vi) {
                        const float sx = pillX + 0.023f + float(vi) * (barW + segGap);
                        const bool curSeg = (vi == curI);
                        const int sTex = curSeg ? g_f10Tex.segOn : g_f10Tex.segOff;
                        if (sTex >= 0) {
                            drawImage(sTex, sx, segY, barW, segH, curSeg ? (isSel ? 1.0f : 0.88f) : 0.80f);
                        } else {
                            drawRect(sx, segY, barW, segH,
                                     curSeg ? (isSel ? 0xFF3CACFFu : 0xFF56B88Cu) : 0xFFFFFF20u);
                        }
                    }
                }
            }
        }

        // Kaydirma cubugu
        if (int(idxs.size()) > kMaxVis) {
            const float sbX = workX + wp + innerW - 0.007f;
            const float sbW = 0.0065f;
            const float sbH = float(kMaxVis) * (rowH + rowGap) - rowGap;
            if (g_f10Tex.scrTrack >= 0) drawImage(g_f10Tex.scrTrack, sbX, listY, sbW, sbH, 0.90f);
            else drawRect(sbX, listY, sbW, sbH, 0xFFFFFF14u);
            const float thumbH = std::max(0.036f, sbH * (float(kMaxVis) / float(idxs.size())));
            const float thumbY = listY + (sbH - thumbH) * (float(scroll) / float(std::max(1, maxSc)));
            if (g_f10Tex.scrThumb >= 0) drawImage(g_f10Tex.scrThumb, sbX, thumbY, sbW, thumbH, 0.98f);
            else drawRect(sbX, thumbY, sbW, thumbH, 0xFF3CACCCu);
        }

        // Alt Aciklama Kutusu
        const float descH = 0.088f, descY = footY - descH - 0.012f;
        if (g_f10Tex.descCard >= 0) {
            drawImage(g_f10Tex.descCard, workX + wp, descY, innerW, descH, 0.97f);
        } else {
            drawRect(workX + wp, descY, innerW, descH, 0x171028EBu);
            drawRect(workX + wp, descY, 0.0036f, descH, 0xFF3CACEEu);
            drawRect(workX + wp, descY, innerW, py1, 0xFFFFFF1Au);
        }
        if (!idxs.empty() && !g_setOpts[idxs[sel]].isHeader) {
            const RStarOpt& curO = g_setOpts[idxs[sel]];
            const char* liveBadge = curO.liveImmediate
                ? reinterpret_cast<const char*>(u8"ANINDA UYGULANIR")
                : reinterpret_cast<const char*>(u8"YEN\u0130DEN BA\u015ELATMADA");
            const uint32_t bCol = curO.liveImmediate ? 0x00F5D4FFu : 0xFF3CACFFu;
            const uint32_t bBg  = curO.liveImmediate ? 0x0A2E3440u : 0x3A143240u;
            txt(curO.label, workX + wp + 0.016f, descY + 0.020f, 0.0146f, 0xF4F6FAFFu, 0);

            const float bw = ui::textWidth(liveBadge, 0.0118f) + 0.022f, bh = 0.024f;
            const float bx = workX + wp + innerW - 0.012f - bw, by = descY + 0.009f;
            const int bTex = curO.liveImmediate ? g_f10Tex.badge : g_f10Tex.kzBadge;
            if (bTex >= 0) {
                drawImage(bTex, bx, by, bw, bh, 0.95f);
            } else {
                drawRect(bx, by, bw, bh, bBg);
                drawRect(bx, by, bw, py1, bCol);
            }
            txt(liveBadge, bx + bw * 0.5f, by + bh * 0.5f, 0.0116f, bCol, 1);

            const auto lines = wrapLines(curO.desc, innerW - 0.032f, 0.0132f, 2);
            for (size_t li = 0; li < lines.size(); ++li) {
                txt(lines[li].c_str(), workX + wp + 0.016f,
                    descY + 0.046f + float(li) * 0.021f, 0.0132f, 0xCFD5E4FFu, 0);
            }
        }

        txt(reinterpret_cast<const char*>(
                u8"Q / E: Sekme   \u2191 / \u2193: Ayar Se\u00E7   \u2190 / \u2192 veya Enter: De\u011Fi\u015Ftir & Canl\u0131 Kaydet   Esc / F10: Kapat"),
            x + w * 0.5f, footY + footH * 0.5f, 0.0128f, 0xA0A8BAFFu, 1);
        return;
    }

    // 4. Sayfa 2: KONTROLLER (7 Alt Kategori + Tactile PBT Keycaps)
    const float tabY = bodyY + 0.014f, tabH = 0.036f, tabGap = 0.005f;
    const float oneTabW = (innerW - tabGap * 6.0f) / 7.0f;
    for (int i = 0; i < 7; ++i) {
        const float tx = workX + wp + float(i) * (oneTabW + tabGap);
        const bool active = (i == g_ctlCat);
        const int cTex = active ? g_f10Tex.subAct : g_f10Tex.subIdle;
        if (cTex >= 0) {
            drawImage(cTex, tx, tabY, oneTabW, tabH, active ? 0.99f : 0.88f);
        } else {
            drawRect(tx, tabY, oneTabW, tabH, active ? 0xECEFF4F8u : 0x1B132ED8u);
            drawRect(tx, tabY + tabH - py1 * (active ? 2.5f : 1.0f), oneTabW, py1 * (active ? 2.5f : 1.0f),
                     active ? 0xFF3CACFFu : 0xFFFFFF18u);
        }
        txtSh(ui::fitText(kCtlTabNames[i], oneTabW - 0.008f, 0.0130f).c_str(),
              tx + oneTabW * 0.5f, tabY + tabH * 0.5f, 0.0130f,
              active ? 0x0B0D14FFu : 0x9CA5B8FFu, 1, !active);
    }

    const float catY = tabY + tabH + 0.010f;
    const float catH = 0.028f;
    if (g_f10Tex.secBar >= 0) {
        drawImage(g_f10Tex.secBar, workX + wp, catY, innerW, catH, 0.94f);
    }
    txt(kCtlCatTitles[g_ctlCat], workX + wp + 0.012f, catY + catH * 0.5f, 0.0138f, 0xFF3CACFFu, 0);
    if (g_ctlCat == 4 || g_ctlCat == 6) {
        txt(reinterpret_cast<const char*>(u8"Radyo: Yukar\u0131/A\u015Fa\u011F\u0131/Sa\u011Fa/Sola kayd\u0131r"),
            workX + wp + innerW - 0.012f, catY + catH * 0.5f, 0.0118f, 0x9CA5BAFFu, 2);
    }

    const std::vector<int> idxs = ctlCatIndices(g_ctlCat);
    if (g_ctlRow < 0) g_ctlRow = 0;
    if (!idxs.empty() && g_ctlRow >= int(idxs.size())) g_ctlRow = int(idxs.size()) - 1;

    constexpr int kCtlMaxVis = 7;
    int ctlScroll = 0;
    if (g_ctlRow >= kCtlMaxVis) ctlScroll = g_ctlRow - kCtlMaxVis + 1;
    const int ctlEnd = std::min(int(idxs.size()), ctlScroll + kCtlMaxVis);

    const float listY = catY + 0.034f, rowH = 0.053f, rowGap = 0.0065f;
    const float listW = (int(idxs.size()) > kCtlMaxVis) ? (innerW - 0.012f) : innerW;

    const float targetCtlVis = float(g_ctlRow - ctlScroll);
    if (!g_selAnimInit[2]) {
        g_selAnimVis[2] = targetCtlVis;
        g_selAnimInit[2] = true;
    } else {
        g_selAnimVis[2] += (targetCtlVis - g_selAnimVis[2]) * (1.0f - std::exp(-dt * 22.0f));
        if (std::fabs(targetCtlVis - g_selAnimVis[2]) < 0.004f) g_selAnimVis[2] = targetCtlVis;
    }

    if (!idxs.empty() && !g_ctlCapturing) {
        const float animY = listY + g_selAnimVis[2] * (rowH + rowGap);
        if (g_f10Tex.rowSel >= 0) {
            drawImage(g_f10Tex.rowSel, workX + wp, animY, listW, rowH, 0.99f);
        } else {
            drawRect(workX + wp, animY, listW, rowH, 0xECEFF4F8u);
            drawRect(workX + wp, animY, 0.0038f, rowH, 0xFF3CACFFu);
            drawRect(workX + wp, animY, listW, py1, 0xFFFFFF88u);
        }
    }

    for (int vis = 0, r = ctlScroll; r < ctlEnd; ++r, ++vis) {
        const CtlEntry& b = g_ctlBinds[idxs[r]];
        const float ry = listY + float(vis) * (rowH + rowGap);
        const bool sel = (r == g_ctlRow);
        const bool cap = (sel && g_ctlCapturing);
        if (cap) {
            drawRect(workX + wp, ry, listW, rowH, 0x2A1842E8u);
            drawRect(workX + wp, ry, 0.0038f, rowH, 0xFF3CACFFu);
        } else if (!sel) {
            if (g_f10Tex.rowIdle >= 0) {
                drawImage(g_f10Tex.rowIdle, workX + wp, ry, listW, rowH, 0.92f);
            } else {
                drawRect(workX + wp, ry, listW, rowH, 0x1B132EA8u);
                drawRect(workX + wp, ry + rowH - py1, listW, py1, 0xFFFFFF10u);
            }
        }

        const bool darkInkRow = (sel && !cap);
        txtSh(b.label, workX + wp + 0.014f, ry + rowH * 0.5f, 0.0154f,
              darkInkRow ? 0x0B0D14FFu : 0xD8DEE9FFu, 0, !darkInkRow);

        if (cap) {
            const char* capTxt = reinterpret_cast<const char*>(u8"Tu\u015Fa bas (Klavye / Fare)...");
            const float pillW = 0.220f, pillH = rowH - 0.013f;
            const float pillX = workX + wp + listW - 0.008f - pillW, pillY = ry + 0.0065f;
            drawRect(pillX, pillY, pillW, pillH, 0x2A1228EEu);
            drawRect(pillX, pillY, pillW, py1, 0xFF3CACEEu);
            drawRect(pillX, pillY + pillH - py1, pillW, py1, 0xFF3CACAAu);
            txt(capTxt, pillX + pillW * 0.5f, pillY + pillH * 0.5f, 0.0138f, 0xFF77C8FFu, 1);
        } else if (!b.tuneVals.empty()) {
            const bool isBinary = (b.tuneVals.size() == 2 &&
                ((b.tuneVals[0] == "0" && b.tuneVals[1] == "1") ||
                 (util::lower(b.tuneVals[0]) == "off" && util::lower(b.tuneVals[1]) == "on")));
            if (isBinary) {
                const bool isOn = (b.cur == "1" || util::lower(b.cur) == "on");
                const float swAreaX = workX + wp + listW - 0.056f;
                const uint32_t stCol = darkInkRow
                    ? (isOn ? 0x0B0D14FFu : 0x454D5EFFu)
                    : (isOn ? 0xFF3CACFFu : 0x8E97ABFFu);
                txtSh(ctlEntryDisp(b).c_str(), swAreaX - 0.010f, ry + rowH * 0.5f, 0.0138f,
                      stCol, 2, !darkInkRow);
                drawToggleSwitch(swAreaX, ry, rowH, isOn, sel, px1, py1);
            } else {
                const float pillW = 0.208f, pillH = rowH - 0.013f;
                const float pillX = workX + wp + listW - 0.008f - pillW, pillY = ry + 0.0065f;
                const int pTex = sel ? g_f10Tex.pillSel : g_f10Tex.pill;
                if (pTex >= 0) {
                    drawImage(pTex, pillX, pillY, pillW, pillH, sel ? 0.99f : 0.92f);
                } else {
                    drawRect(pillX, pillY, pillW, pillH, sel ? 0x211738F8u : 0x171028E0u);
                    drawRect(pillX, pillY, pillW, py1, sel ? 0xFF56B8C8u : 0xFFFFFF22u);
                    drawRect(pillX, pillY + pillH - py1, pillW, py1, sel ? 0xFF56B880u : 0xFFFFFF14u);
                }
                if (sel) {
                    txt("<", pillX + 0.013f, pillY + pillH * 0.5f, 0.0140f, 0xFF3CACFFu, 1);
                    txt(">", pillX + pillW - 0.013f, pillY + pillH * 0.5f, 0.0140f, 0xFF3CACFFu, 1);
                }
                txt(ui::fitText(ctlEntryDisp(b), pillW - 0.044f, 0.0138f).c_str(),
                    pillX + pillW * 0.5f, pillY + pillH * 0.5f, 0.0138f, sel ? 0xF5F7FAFFu : 0xBCC5D8FFu, 1);
            }
        } else {
            // Sculpted PBT Keycap Pills
            std::vector<std::string> caps;
            for (const std::string& tok : util::split(b.cur, ',')) {
                const std::string t = formatKeycapToken(tok);
                if (!t.empty()) caps.push_back(t);
            }
            if (caps.empty()) caps.push_back(formatKeycapToken("none"));

            float rightCursor = workX + wp + listW - 0.008f;
            const float capH = rowH - 0.014f;
            const float capY = ry + 0.007f;
            const bool isUnbound = (util::lower(b.cur) == "none" || b.cur.empty());
            for (int ci = int(caps.size()) - 1; ci >= 0; --ci) {
                const std::string& label = caps[size_t(ci)];
                const float cw = std::max(0.052f, std::min(0.145f, ui::textWidth(label, 0.0134f) + 0.024f));
                const float cx = rightCursor - cw;
                const int capTex = sel ? g_f10Tex.capSel : g_f10Tex.cap;
                if (capTex >= 0) {
                    drawImage(capTex, cx, capY, cw, capH, isUnbound ? 0.65f : (sel ? 0.99f : 0.94f));
                } else {
                    const uint32_t capBg = isUnbound ? 0x10131CB0u : (sel ? 0x1C2029F5u : 0x151922ECu);
                    const uint32_t capTop = isUnbound ? 0xFFFFFF18u : (sel ? 0xFF56B8C8u : 0xFFFFFF38u);
                    const uint32_t capBot = isUnbound ? 0x00000080u : 0x04060CE8u;
                    drawRect(cx, capY, cw, capH, capBg);
                    drawRect(cx, capY, cw, py1, capTop);
                    drawRect(cx, capY + capH - py1 * 2.0f, cw, py1 * 2.0f, capBot);
                    drawRect(cx, capY, px1, capH, isUnbound ? 0xFFFFFF14u : (sel ? 0xFF56B860u : 0xFFFFFF20u));
                    drawRect(cx + cw - px1, capY, px1, capH, isUnbound ? 0xFFFFFF14u : (sel ? 0xFF56B860u : 0xFFFFFF20u));
                }
                txt(ui::fitText(label, cw - 0.010f, 0.0134f).c_str(),
                    cx + cw * 0.5f, capY + capH * 0.5f - py1 * 0.5f,
                    0.0134f, isUnbound ? 0x8E96AAFFu : (sel ? 0xFF77C8FFu : 0xEDF0F7FFu), 1);
                rightCursor = cx - 0.006f;
            }
        }
    }

    if (int(idxs.size()) > kCtlMaxVis) {
        const float sbX = workX + wp + innerW - 0.007f;
        const float sbW = 0.0065f;
        const float sbH = float(kCtlMaxVis) * (rowH + rowGap) - rowGap;
        if (g_f10Tex.scrTrack >= 0) drawImage(g_f10Tex.scrTrack, sbX, listY, sbW, sbH, 0.90f);
        else drawRect(sbX, listY, sbW, sbH, 0xFFFFFF14u);
        const float thumbH = std::max(0.036f, sbH * (float(kCtlMaxVis) / float(idxs.size())));
        const float thumbY = listY + (sbH - thumbH) * (float(ctlScroll) / float(std::max(1, int(idxs.size()) - kCtlMaxVis)));
        if (g_f10Tex.scrThumb >= 0) drawImage(g_f10Tex.scrThumb, sbX, thumbY, sbW, thumbH, 0.98f);
        else drawRect(sbX, thumbY, sbW, thumbH, 0xFF3CACCCu);
    }

    // Alt Kontrol Aciklama Karti
    const float ctlDescH = 0.088f, ctlDescY = footY - ctlDescH - 0.012f;
    if (g_f10Tex.descCard >= 0) {
        drawImage(g_f10Tex.descCard, workX + wp, ctlDescY, innerW, ctlDescH, 0.97f);
    } else {
        drawRect(workX + wp, ctlDescY, innerW, ctlDescH, 0x171028EBu);
        drawRect(workX + wp, ctlDescY, 0.0036f, ctlDescH, 0xFF3CACEEu);
        drawRect(workX + wp, ctlDescY, innerW, py1, 0xFFFFFF1Au);
    }
    if (!idxs.empty() && g_ctlRow >= 0 && g_ctlRow < int(idxs.size())) {
        const CtlEntry& curB = g_ctlBinds[idxs[g_ctlRow]];
        txt(curB.label, workX + wp + 0.016f, ctlDescY + 0.020f, 0.0146f, 0xF4F6FAFFu, 0);
        const char* ctlBadge = curB.tuneVals.empty()
            ? reinterpret_cast<const char*>(u8"ANINDA TU\u015E ATAMA")
            : reinterpret_cast<const char*>(u8"CANLI KONTROL AYARI");
        const float cbw = ui::textWidth(ctlBadge, 0.0114f) + 0.022f, cbh = 0.024f;
        const float cbx = workX + wp + innerW - 0.012f - cbw, cby = ctlDescY + 0.009f;
        if (g_f10Tex.badge >= 0) drawImage(g_f10Tex.badge, cbx, cby, cbw, cbh, 0.95f);
        else drawRect(cbx, cby, cbw, cbh, 0x0A2E3440u);
        txt(ctlBadge, cbx + cbw * 0.5f, cby + cbh * 0.5f, 0.0114f, 0x00F5D4FFu, 1);

        const std::string descText = (curB.desc && curB.desc[0])
            ? std::string(curB.desc)
            : (std::string(reinterpret_cast<const char*>(u8"Anahtar: ")) + curB.iniKey);
        const auto dlines = wrapLines(descText.c_str(), innerW - 0.032f, 0.0132f, 2);
        for (size_t li = 0; li < dlines.size(); ++li) {
            txt(dlines[li].c_str(), workX + wp + 0.016f,
                ctlDescY + 0.046f + float(li) * 0.021f, 0.0132f, 0xCFD5E4FFu, 0);
        }
    }

    txt(g_ctlCat == 6
        ? reinterpret_cast<const char*>(
            u8"Q/E: Sekme   \u2190/\u2192: Kategori   \u2191/\u2193: Se\u00E7   Enter: De\u011Fi\u015Ftir   Tab: Profil   Home: S\u0131f\u0131rla   Esc/F10: Kapat")
        : reinterpret_cast<const char*>(
            u8"Q/E: Sekme   \u2190/\u2192: Kategori   \u2191/\u2193: Se\u00E7   Enter: Tu\u015F Ata   Del: Temizle   Tab: Profil   Home: S\u0131f\u0131rla   Esc/F10: Kapat"),
        x + w * 0.5f, footY + footH * 0.5f, 0.0124f, 0xA0A8BAFFu, 1);
}
}  // namespace

std::string colourName(int r, int g, int b) {
    float L, A, B;
    lab(r, g, b, &L, &A, &B);
    const auto& v = labs();
    size_t best = 0;
    float bd = 1e30f;
    for (size_t i = 0; i < v.size(); ++i) {
        const float d = (v[i].L - L) * (v[i].L - L) + (v[i].A - A) * (v[i].A - A) + (v[i].B - B) * (v[i].B - B);
        if (d < bd) bd = d, best = i;
    }
    return kColours[best].name;
}
bool turkish() { return i18n::language() == "tr-TR"; }

int buildLanguages() {
    if (g_langM >= 0) return g_langM;
    g_langM = ui::create("Diller / Languages");
    ui::get(g_langM).remember = false;
    ui::get(g_langM).rebuild = [](ui::Menu& m) {
        const std::vector<std::string> names = i18n::languages();
        const std::string active = i18n::language();
        for (int i = 0; i < int(names.size()); ++i) {
            const std::string code = i18n::languageCode(i);
            m.action(names[size_t(i)], code + "  |  Menü dili. Seçilen dil kaydedilir ve oyunu yeniden "
                     "başlattığında uygulanır (Kozmos'ta Insert ile yeniden yükleme kapalı).  |  "
                     "Menu language: saved, used from the next game start.", [code] {
                ui::settings.language = code;
                settingsm::save();
                util::notify("Dil kaydedildi: %s. Oyunu yeniden başlatınca uygulanır. / Saved: restart the game.", code.c_str());
                ui::refresh();
            }).val([code, active] {
                if (code == active) return std::string("✔ Aktif / Active");
                if (code == ui::settings.language) return std::string("Yeniden başlatınca / On restart");
                return std::string();
            });
        }
    };
    return g_langM;
}

int buildExtras() {
    if (g_extraM >= 0) return g_extraM;
    g_extraM = ui::create("Kozmos Ekstra");
    ui::get(g_extraM)
        .toggle("Emniyet Kemeri", &g_seatbelt, "Motosiklet ya da arabadan düşürmezsin: çarpışmada "
                "ve düşüşte araçta kalırsın.", [] {
            if (!g_seatbelt && g_beltApplied) {
                PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(game::me(), 0);
                g_beltApplied = false;
            }
        })
        .toggle("Motoru Açık Bırak", &g_engineOn, "Araçtan inince motor çalış"
                "maya devam eder (GTA V'deki gibi kapıyı açık bırakıp inmek).")
        .action("Kapıları Kilitle", "Bindiğin ya da son indiğin aracın kapılarını kilitler.",
                [] { doorLocks(true); })
        .action("Kapı Kilidini Aç", "Bindiğin ya da son indiğin aracın kilidini açar.",
                [] { doorLocks(false); })
        .toggle("Gökkuşağı Boya", &g_rainbow, "Aracın ana rengi renk çarkında "
                "sürekli döner (oyunun kendi boyalarıyla). Kapatınca son renk kalır; eski boya için "
                "Modifiye Dükkânı > Orijinale Dön.")
        .list("Gökkuşağı Hızı", &g_rainbowSpeed,
              {"Yavaş", "Normal", "Hızlı"}, "Renk ne sıklıkla değişsin.")
        .action("Rastgele Boya", "Ana ve ikinci renge oyunun ~4.000 boyasından rastgele birer tane.", [] { paintRandom(true); })
        .action("Yakındaki Aracın Boyasını Kopyala", "40 m içindeki en yakın aracın ana ve ikinci "
                "rengini kendi aracına alır. Beğendiğin bir rengi sokakta görünce yanına park et.",
                [] { copyNearestPaint(); })
        .info("Kozmos Men\u00FC", "Kozmos GTA VI PC oyun i\u00E7i mod men\u00FCs\u00FC, T\u00FCrk\u00E7e aray\u00FCz ve \u00F6zel ara\u00E7 ara\u00E7lar\u0131.",
              [] { return std::string(KOZMOS_PATCH_STRING); });
    return g_extraM;
}

void showStartupBanner(const std::string& menuKey, const std::string& padCombo) {
    g_bannerKey = menuKey.empty() ? "F4" : menuKey;
    g_bannerPad = padCombo;
    g_bannerLang = resolveBannerLang();
    g_bannerPending = true;
    g_bannerActive = false;
}

bool controlsOpen() { return g_ctlOpen; }

void openControls() {
    // Old KozmosMenu F10 overlay disabled so only VODKA's native F10 overlay opens.
    g_ctlOpen = false;
    g_ctlCapturing = false;
}

void closeControls(double now) {
    g_ctlOpen = false;
    g_ctlCapturing = false;
    g_holdNavDir = 0;
    g_ctlClosedUntil = (now > 0.0 ? now : util::now()) + 0.45;
}

bool controlsRecentlyClosed(double now) {
    return now < g_ctlClosedUntil;
}

static void stepSelection(int dir) {
    if (g_menuPage != 2) {
        const std::vector<int> sidxs = setPageIndices(g_menuPage);
        if (!sidxs.empty()) g_setSel[g_menuPage] = setNextSelectable(sidxs, g_setSel[g_menuPage], dir);
    } else {
        const std::vector<int> idxs = ctlCatIndices(g_ctlCat);
        if (!idxs.empty()) g_ctlRow = (g_ctlRow + dir + int(idxs.size())) % int(idxs.size());
    }
}

bool controlsOnKey(DWORD key, BOOL wasDown, BOOL isUp) {
    (void)key;
    (void)wasDown;
    (void)isUp;
    return false;
    if (!g_ctlOpen) {
        if (!isUp && !wasDown && key == VK_F10 && !ui::isOpen() && !ui::textInputActive() && !ui::capturingKey()) {
            openControls();
            return true;
        }
        return false;
    }
    if (isUp) {
        if (key == VK_UP || key == 'W' || key == VK_DOWN || key == 'S') g_holdNavDir = 0;
        return true;
    }
    if (wasDown) return true;
    const std::vector<int> idxs = ctlCatIndices(g_ctlCat);
    if (g_ctlCapturing) {
        if (key == VK_ESCAPE) {
            g_ctlCapturing = false;
            return true;
        }
        const std::string kn = vkToVodkaName(key);
        if (!kn.empty() && !idxs.empty() && g_ctlRow >= 0 && g_ctlRow < int(idxs.size())) {
            auto& b = g_ctlBinds[idxs[g_ctlRow]];
            b.cur = kn;
            g_ctlCapturing = false;
            ctlSaveKeyLive(b.iniKey, kn);
            util::toast("%s: %s", b.label, kn.c_str());
        }
        return true;
    }
    if (key == VK_ESCAPE || key == VK_F10 || key == VK_BACK) {
        closeControls(util::now());
        return true;
    }
    if (key == 'Q' || key == VK_OEM_4) {
        g_menuPage = (g_menuPage + 3) % 4;
        g_holdNavDir = 0;
        return true;
    }
    if (key == 'E' || key == VK_OEM_6) {
        g_menuPage = (g_menuPage + 1) % 4;
        g_holdNavDir = 0;
        return true;
    }
    if (g_menuPage != 2) {
        const std::vector<int> sidxs = setPageIndices(g_menuPage);
        int& sel = g_setSel[g_menuPage];
        setEnsureValidSel(sidxs, sel);
        if ((key == VK_UP || key == 'W') && !sidxs.empty()) {
            stepSelection(-1);
            g_holdNavDir = -1;
            g_holdNavSince = util::now();
            g_holdNavNext = g_holdNavSince + 0.32;
            return true;
        }
        if ((key == VK_DOWN || key == 'S') && !sidxs.empty()) {
            stepSelection(+1);
            g_holdNavDir = +1;
            g_holdNavSince = util::now();
            g_holdNavNext = g_holdNavSince + 0.32;
            return true;
        }
        if ((key == VK_LEFT || key == 'A') && !sidxs.empty()) {
            setCycleOpt(g_setOpts[sidxs[sel]], -1);
            return true;
        }
        if ((key == VK_RIGHT || key == 'D' || key == VK_RETURN) && !sidxs.empty()) {
            setCycleOpt(g_setOpts[sidxs[sel]], +1);
            return true;
        }
        return true;
    }
    if (key == VK_LEFT) {
        g_ctlCat = (g_ctlCat + 6) % 7;
        g_ctlRow = 0;
        g_selAnimInit[2] = false;
        return true;
    }
    if (key == VK_RIGHT) {
        g_ctlCat = (g_ctlCat + 1) % 7;
        g_ctlRow = 0;
        g_selAnimInit[2] = false;
        return true;
    }
    if (key == VK_UP && !idxs.empty()) {
        stepSelection(-1);
        g_holdNavDir = -1;
        g_holdNavSince = util::now();
        g_holdNavNext = g_holdNavSince + 0.32;
        return true;
    }
    if (key == VK_DOWN && !idxs.empty()) {
        stepSelection(+1);
        g_holdNavDir = +1;
        g_holdNavSince = util::now();
        g_holdNavNext = g_holdNavSince + 0.32;
        return true;
    }
    if (key == VK_RETURN && !idxs.empty()) {
        auto& b = g_ctlBinds[idxs[g_ctlRow]];
        if (!b.tuneVals.empty()) {
            int ti = 0;
            const std::string lc = util::lower(b.cur);
            for (size_t i = 0; i < b.tuneVals.size(); ++i)
                if (util::lower(b.tuneVals[i]) == lc) { ti = int(i); break; }
            ti = (ti + 1) % int(b.tuneVals.size());
            b.cur = b.tuneVals[ti];
            ctlSaveKeyLive(b.iniKey, b.cur);
            util::toast("%s: %s", b.label, ctlEntryDisp(b).c_str());
        } else {
            ctlStartCapture();
        }
        return true;
    }
    if (key == VK_DELETE && !idxs.empty()) {
        auto& b = g_ctlBinds[idxs[g_ctlRow]];
        if (!b.tuneVals.empty()) return true;
        b.cur = "none";
        ctlSaveKeyLive(b.iniKey, "none");
        util::toast("%s: none", b.label);
        return true;
    }
    if (key == VK_TAB) {
        ctlApplyProfileLive(g_ctlProfile == "gta5-klasik" ? "kozmos-ozel" : "gta5-klasik", false);
        util::toast("Profil: %s", g_ctlProfile == "gta5-klasik" ? "GTA V Klasik" : "Kozmos Ozel");
        return true;
    }
    if (key == VK_HOME) {
        ctlApplyProfileLive(g_ctlProfile, true);
        util::toast("Varsayilan tuslara sifirlandi");
        return true;
    }
    return true;
}

void controlsTick(double now) {
    if (!g_ctlOpen) return;
    if (!g_ctlCapturing && g_holdNavDir != 0) {
        const bool stillHeld = (g_holdNavDir < 0)
            ? ((GetAsyncKeyState(VK_UP) & 0x8000) || (g_menuPage != 2 && (GetAsyncKeyState('W') & 0x8000)))
            : ((GetAsyncKeyState(VK_DOWN) & 0x8000) || (g_menuPage != 2 && (GetAsyncKeyState('S') & 0x8000)));
        if (!stillHeld) {
            g_holdNavDir = 0;
        } else if (now >= g_holdNavNext) {
            stepSelection(g_holdNavDir);
            g_holdNavNext = now + 0.075;
        }
    }
    if (g_ctlCapturing && (now - g_ctlCaptureSince) >= 0.12) {
        static const int kMouseVks[5] = {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
        static const char* const kMouseNames[5] = {"Mouse1", "Mouse2", "Mouse3", "Mouse4", "Mouse5"};
        for (int i = 0; i < 5; ++i) {
            const bool down = (GetAsyncKeyState(kMouseVks[i]) & 0x8000) != 0;
            const bool edge = down && !g_ctlMousePrev[i];
            g_ctlMousePrev[i] = down;
            if (edge) {
                const std::vector<int> idxs = ctlCatIndices(g_ctlCat);
                if (!idxs.empty() && g_ctlRow >= 0 && g_ctlRow < int(idxs.size())) {
                    auto& b = g_ctlBinds[idxs[g_ctlRow]];
                    b.cur = kMouseNames[i];
                    g_ctlCapturing = false;
                    ctlSaveKeyLive(b.iniKey, kMouseNames[i]);
                    util::toast("%s: %s", b.label, kMouseNames[i]);
                }
                break;
            }
        }
    }
    ctlDrawOverlay(now);
}

void tick(double now) {
    drawBanner(now);
    const Ped me = game::me();
    const Vehicle v = game::vehicle();
    // Emniyet kemeri: saniyede bir (oyun bazen sifirliyor)
    if (g_seatbelt && now >= g_nextBelt) {
        g_nextBelt = now + 1.0;
        PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(me, 1);
        g_beltApplied = true;
    }
    // Motoru acik birak: indikten sonra 1.5 sn boyunca motoru acik tut
    if (game::exists(v)) { g_lastVeh = v; g_leftAt = -1; }
    else if (game::exists(g_lastVeh)) {
        if (g_leftAt < 0) g_leftAt = now;
        if (g_engineOn && now - g_leftAt < 1.5) VEHICLE::SET_VEHICLE_ENGINE_ON(g_lastVeh, TRUE, TRUE, FALSE);
    }
    // Gokkusagi boya
    if (g_rainbow && game::exists(v) && game::driverSeat() && now >= g_nextRainbow) {
        static const double kEvery[] = {1.2, 0.7, 0.4};
        g_nextRainbow = now + kEvery[std::max(0, std::min(2, g_rainbowSpeed))];
        g_hue = std::fmod(g_hue + 24.f, 360.f);
        int r, g, b;
        hsv(g_hue, 0.9f, 0.95f, &r, &g, &b);
        if (const vmods::PaintItem* p = vmods::nearestPaint(kSlotPrimary, r, g, b)) {
            if (vshop::readSlot(v, kSlotPrimary) != int64_t(p->item)) vshop::fit(v, kSlotPrimary, p->item, false);
        } else {
            g_rainbow = false;
            util::notify("%s", "Gökkuşağı Boya: oyunun boya listesi okunamadı");
        }
    }
}

void off() {
    if (g_beltApplied) { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(game::me(), 0); g_beltApplied = false; }
    g_seatbelt = g_engineOn = g_rainbow = false;
}

}  // namespace kozmos
