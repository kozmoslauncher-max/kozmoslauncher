// KozmosCrash.h - oyun beklenmedik kapaninca "neden kapandi" karti (Kozmos).
// Oyunun cikis kodu ve logs\play.log'un sonu okunur; bilinen nedenler icin Turkce aciklama ve
// yapilacaklar gosterilir. "Raporu kopyala" kisisel yollari silinmis bir rapor panoya koyar
// (Discord'da paylasmak icin), "Logu ac" play.log'u Not Defteri'nde acar.
#pragma once
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <cwctype>

namespace kzc {

struct Report {
    DWORD code = 0;
    std::wstring id;       // gpu, commit, vram, llvm, panic, framegen, amd, mod, access, unknown
    std::wstring cause;
    std::vector<std::wstring> steps;
    std::wstring module;   // cokmenin oldugu modul (varsa)
    std::wstring tail;     // logun son satirlari (rapor icin)
};

inline std::string ReadTail(const std::wstring& path, size_t maxBytes) {
    std::string out;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    LARGE_INTEGER sz{};
    if (GetFileSizeEx(h, &sz)) {
        LONGLONG start = sz.QuadPart > (LONGLONG)maxBytes ? sz.QuadPart - (LONGLONG)maxBytes : 0;
        LARGE_INTEGER pos{}; pos.QuadPart = start;
        SetFilePointerEx(h, pos, nullptr, FILE_BEGIN);
        out.resize((size_t)(sz.QuadPart - start));
        DWORD got = 0;
        if (!out.empty() && ReadFile(h, &out[0], (DWORD)out.size(), &got, nullptr)) out.resize(got);
        else out.clear();
    }
    CloseHandle(h);
    return out;
}

// ANSI renk kodlarini at
inline std::string StripAnsi(const std::string& s) {
    std::string o; o.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == 0x1b && i + 1 < s.size() && s[i + 1] == '[') {
            size_t j = i + 2;
            while (j < s.size() && !(s[j] >= '@' && s[j] <= '~')) ++j;
            i = j;
            continue;
        }
        o += s[i];
    }
    return o;
}

inline std::wstring Utf8W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

inline std::string LowerA(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a'); return s; }

// "larp: unhandled exception 0xc0000005 at nvwgf2umx.dll+0x1234" -> nvwgf2umx.dll
inline std::string FaultModule(const std::string& lower) {
    size_t p = lower.rfind("unhandled exception");
    if (p == std::string::npos) return "";
    size_t at = lower.find(" at ", p);
    size_t nl = lower.find('\n', p);
    if (at == std::string::npos || (nl != std::string::npos && at > nl)) return "";
    size_t b = at + 4, e = b;
    while (e < lower.size() && (isalnum((unsigned char)lower[e]) || lower[e] == '.' || lower[e] == '_' || lower[e] == '-')) ++e;
    std::string m = lower.substr(b, e - b);
    return (m.size() > 4 && m.find('.') != std::string::npos) ? m : "";
}

inline bool Has(const std::string& l, const char* k) { return l.find(k) != std::string::npos; }

// Kisisel yollari sil: C:\Users\<ad>\ -> C:\Users\<kullanici>\ (rapor paylasilirken)
inline std::wstring Anonymize(std::wstring s) {
    for (size_t p = 0; (p = s.find(L"\\Users\\", p)) != std::wstring::npos;) {
        size_t b = p + 7, e = s.find(L'\\', b);
        if (e == std::wstring::npos) break;
        s.replace(b, e - b, L"<kullanici>");
        p = b + 11;
    }
    return s;
}

inline Report Analyze(DWORD code, const std::wstring& logPath) {
    Report r;
    r.code = code;
    std::string raw = StripAnsi(ReadTail(logPath, 256 * 1024));
    std::string l = LowerA(raw);
    // son 40 satir
    {
        size_t pos = raw.size(); int lines = 0;
        while (pos > 0 && lines < 41) { pos = raw.rfind('\n', pos - 1); if (pos == std::string::npos) { pos = 0; break; } ++lines; }
        r.tail = Anonymize(Utf8W(raw.substr(pos)));
    }
    std::string mod = FaultModule(l);
    r.module = Utf8W(mod);
    const DWORD ACCESS = 0xC0000005u;
    auto set = [&](const wchar_t* id, const wchar_t* cause, std::vector<std::wstring> steps) {
        r.id = id; r.cause = T(cause);
        for (auto& s : steps) r.steps.push_back(T(s.c_str()));
    };
    if ((code >= 0x887A0005u && code <= 0x887A0007u) || Has(l, "host gpu failure") || Has(l, "device removed") || Has(l, "dxgi_error_device_removed")) {
        set(L"gpu", L"Ekran kart\u0131 yan\u0131t vermeyi kesti (s\u00FC" L"r\u00FC" L"c\u00FC ya da a\u015F\u0131r\u0131 y\u00FCk).",
            {L"Kare olu\u015Fturmay\u0131 kapat\u0131p bir kez dene.", L"S\u0130STEM > PC Tan\u0131lama'daki \u00F6nerileri uygula.", L"Ekran kart\u0131 s\u00FC" L"r\u00FC" L"c\u00FCs\u00FCn\u00FC g\u00FCncelle."});
    } else if (Has(l, "windows commit limit reached") || Has(l, "os error 1455")) {
        set(L"commit", L"Sanal bellek t\u00FCkendi.",
            {L"Belle\u011Fi \u00E7ok kullanan programlar\u0131 kapat (taray\u0131" L"c\u0131, kay\u0131t programlar\u0131).", L"S\u0130STEM > PC Tan\u0131lama'da sanal belle\u011Fi Windows'a b\u0131rak."});
    } else if (Has(l, "out of video memory") || Has(l, "e_outofmemory")) {
        set(L"vram", L"Ekran kart\u0131 belle\u011Fi yetmedi.",
            {L"Doku detay\u0131n\u0131 bir kademe d\u00FC\u015F\u00FCr.", L"Kare olu\u015Fturmay\u0131 kapat ya da Series S profilini dene."});
    } else if (Has(l, "llvm error: out of memory")) {
        set(L"llvm", L"Shader derleyicisinin belle\u011Fi bitti.",
            {L"Belle\u011Fi \u00E7ok kullanan programlar\u0131 kapat (taray\u0131" L"c\u0131, kay\u0131t programlar\u0131).", L"S\u0130STEM > PC Tan\u0131lama'daki \u00F6nerileri uygula."});
    } else if (code == 101 || Has(l, "panic on thread") || Has(l, "panicked at")) {
        set(L"panic", L"Kozmos \u00C7" L"ekirdek bir i\u00E7 hata ile durdu.",
            {L"Raporu kopyalay\u0131p Discord'da payla\u015F."});
    } else if (code == ACCESS && (mod == "nvwgf2umx.dll" || mod == "sl.interposer.dll" || mod == "mfgunlocker.dll" || mod == "sl.dlss_g.dll")) {
        set(L"framegen", L"\u00C7\u00F6kme ekran kart\u0131 s\u00FC" L"r\u00FC" L"c\u00FCs\u00FCnde ya da kare olu\u015Fturmada.",
            {L"Kare olu\u015Fturmay\u0131 kapat\u0131p bir kez dene.", L"Ekran kart\u0131 s\u00FC" L"r\u00FC" L"c\u00FCs\u00FCn\u00FC g\u00FCncelle."});
    } else if (code == ACCESS && mod == "amdxc64.dll") {
        set(L"amd", L"\u00C7\u00F6kme AMD shader derleyicisinde.",
            {L"Ekran kart\u0131 s\u00FC" L"r\u00FC" L"c\u00FCs\u00FCn\u00FC g\u00FCncelle.", L"Kare olu\u015Fturmay\u0131 kapat ya da Series S profilini dene."});
    } else if (code == ACCESS && (mod.size() > 4 && (mod.compare(mod.size() - 4, 4, ".asi") == 0 || mod == "vicehook.dll" || mod.rfind("kozmos", 0) == 0))) {
        set(L"mod", L"\u00C7\u00F6kme bir eklentide.",
            {L"Launcher > AYARLAR > Modlar'dan bu eklentiyi kapat\u0131p dene."});
    } else if (code == ACCESS) {
        set(L"access", L"Oyun ge\u00E7" L"ersiz belle\u011F" L"e eri\u015Fmeye \u00E7" L"al\u0131\u015Ft\u0131; nedeni belli de\u011Fil.",
            {L"Raporu kopyalay\u0131p Discord'da payla\u015F.", L"S\u0130STEM > PC Tan\u0131lama'daki \u00F6nerileri uygula."});
    } else {
        set(L"unknown", L"Oyun beklenmedik \u015F" L"ekilde kapand\u0131; \u00E7\u0131k\u0131\u015F kodu nedenini s\u00F6ylemiyor.",
            {L"Raporu kopyalay\u0131p Discord'da payla\u015F."});
    }
    return r;
}

inline std::wstring CodeHex(DWORD code) {
    wchar_t b[16]; wsprintfW(b, L"0x%08X", code); return b;
}

inline std::wstring ReportText(const Report& r, const std::wstring& coreVer) {
    std::wstring t = T(L"Kozmos \u00E7\u00F6kme raporu");
    t += L"\r\n" + std::wstring(T(L"Kod: ")) + CodeHex(r.code);
    if (!r.module.empty()) t += L"  (" + r.module + L")";
    t += L"\r\n" + std::wstring(T(L"Neden: ")) + r.cause;
    if (!coreVer.empty()) t += L"\r\n" + std::wstring(T(L"\u00C7" L"ekirdek: ")) + coreVer;
    t += L"\r\n--- play.log ---\r\n";
    for (wchar_t c : r.tail) { if (c == L'\n' && (t.empty() || t.back() != L'\r')) t += L'\r'; t += c; }
    return t;
}

inline bool CopyText(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, bytes);
    bool ok = false;
    if (g) {
        void* p = GlobalLock(g);
        memcpy(p, text.c_str(), bytes);
        GlobalUnlock(g);
        ok = SetClipboardData(CF_UNICODETEXT, g) != nullptr;
        if (!ok) GlobalFree(g);
    }
    CloseClipboard();
    return ok;
}

// Kart: TaskDialog (comctl32 v6, manifest ile); yoksa MessageBox.
inline void ShowDialog(HWND owner, const Report& r, const std::wstring& logPath, const std::wstring& coreVer) {
    std::wstring body = r.cause + L"\n";
    for (auto& s : r.steps) body += L"\n\u2022 " + s;
    std::wstring footer = std::wstring(T(L"Kod: ")) + CodeHex(r.code) + (r.module.empty() ? L"" : L"  \u2022  " + r.module);
    std::wstring title = T(L"Oyun beklenmedik \u015F" L"ekilde kapand\u0131");
    typedef HRESULT(WINAPI * TDI)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);
    HMODULE cc = LoadLibraryW(L"comctl32.dll");
    TDI tdi = cc ? reinterpret_cast<TDI>(GetProcAddress(cc, "TaskDialogIndirect")) : nullptr;
    if (!tdi) {
        std::wstring m = title + L"\n\n" + body + L"\n\n" + footer + L"\n\n" + T(L"Raporu panoya kopyalamak i\u00E7in Evet'e bas.");
        if (MessageBoxW(owner, m.c_str(), L"KOZMOS \u2022 GTA VI", MB_YESNO | MB_ICONWARNING) == IDYES) CopyText(owner, ReportText(r, coreVer));
        return;
    }
    std::wstring bCopy = T(L"Raporu kopyala"), bLog = T(L"Logu a\u00E7"), bClose = T(L"Kapat");
    TASKDIALOG_BUTTON buttons[] = {{100, bCopy.c_str()}, {101, bLog.c_str()}, {IDCANCEL, bClose.c_str()}};
    for (;;) {
        TASKDIALOGCONFIG c{};
        c.cbSize = sizeof(c);
        c.hwndParent = owner;
        c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        c.pszWindowTitle = L"KOZMOS \u2022 GTA VI";
        c.pszMainIcon = TD_WARNING_ICON;
        c.pszMainInstruction = title.c_str();
        c.pszContent = body.c_str();
        c.pszFooter = footer.c_str();
        c.cButtons = 3;
        c.pButtons = buttons;
        c.nDefaultButton = 100;
        int pressed = 0;
        if (FAILED(tdi(&c, &pressed, nullptr, nullptr))) break;
        if (pressed == 100) { CopyText(owner, ReportText(r, coreVer)); continue; }
        if (pressed == 101) { ShellExecuteW(owner, L"open", L"notepad.exe", (L"\"" + logPath + L"\"").c_str(), nullptr, SW_SHOWNORMAL); continue; }
        break;
    }
}

}  // namespace kzc
