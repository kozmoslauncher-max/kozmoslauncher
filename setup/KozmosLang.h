// Kozmos launcher - dil destegi (Turkce, English, Deutsch, Francais, Espanol, Portugues, Russkiy, Zhongwen).
// Kaynak metinler Turkce; T(L"...") secili dildeki karsiligini verir (yoksa Turkcesini). Ceviriler lang_table.inc.
// Secilen dil kozmos\kozmos.ini [genel] dil= ve Kozmos Menu'nun mods\KozmosMenu\settings.ini language= satirina yazilir.
#pragma once
#include <string>
#include <unordered_map>

namespace kzl {

enum Lang { L_TR = 0, L_EN, L_DE, L_FR, L_ES, L_PT, L_RU, L_ZH, L__COUNT };
// Kozmos Menu'nun dil kodlariyla ayni (ortak)
static const char* const kCodes[L__COUNT] = {"tr-TR", "en-US", "de-DE", "fr-FR", "es-MX", "pt-BR", "ru-RU", "zh-CN"};
static const wchar_t* const kNames[L__COUNT] = {
    L"T\x00FCrk\x00E7" L"e", L"English", L"Deutsch", L"Fran\x00E7" L"ais", L"Espa\x00F1ol", L"Portugu\x00EAs",
    L"\x0420\x0443\x0441\x0441\x043A\x0438\x0439", L"\x7B80\x4F53\x4E2D\x6587"};

struct LangEntry { const char* tr; const char* t[L__COUNT - 1]; };
// Ceviri tablosu: launcher lang_table.inc, setup KZL_TABLE_FILE ile kendi tablosunu verir
#ifdef KZL_TABLE_FILE
#include KZL_TABLE_FILE
#else
#include "lang_table.inc"
#endif

static int g_lang = L_TR;
static std::unordered_map<std::wstring, std::wstring> g_map;

static std::wstring Wide(const char* s) {
    if (!s || !*s) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    std::wstring w(n > 0 ? n - 1 : 0, 0);
    if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}

static void SetLang(int l) {
    if (l < 0 || l >= L__COUNT) l = L_TR;
    g_lang = l;
    g_map.clear();
    if (l == L_TR) return;
    for (const LangEntry& e : kLangTable) g_map[Wide(e.tr)] = Wide(e.t[l - 1]);
}

// Turkce kaynak metnin secili dildeki karsiligi (gosterilen her yerde kullan)
static const wchar_t* T(const wchar_t* tr) {
    if (g_lang == L_TR || !tr) return tr;
    auto it = g_map.find(tr);
    return it == g_map.end() ? tr : it->second.c_str();
}

static int FromCode(const std::string& code) {
    for (int i = 0; i < L__COUNT; ++i)
        if (_stricmp(code.c_str(), kCodes[i]) == 0) return i;
    std::string p = code.substr(0, 2);  // "en", "de-AT" -> ilk iki harf
    for (int i = 0; i < L__COUNT; ++i)
        if (_strnicmp(p.c_str(), kCodes[i], 2) == 0) return i;
    return -1;
}
// Windows'un arayuz dili (ilk acilista, baska bir tercih yoksa)
static int FromSystem() {
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
        case LANG_TURKISH: return L_TR;
        case LANG_ENGLISH: return L_EN;
        case LANG_GERMAN: return L_DE;
        case LANG_FRENCH: return L_FR;
        case LANG_SPANISH: return L_ES;
        case LANG_PORTUGUESE: return L_PT;
        case LANG_RUSSIAN: return L_RU;
        case LANG_CHINESE: return L_ZH;
        default: return L_EN;
    }
}
// Cince icin Segoe UI'da harf yok: YaHei
static const wchar_t* UiFont() { return g_lang == L_ZH ? L"Microsoft YaHei UI" : L"Segoe UI"; }

}  // namespace kzl

using kzl::T;
