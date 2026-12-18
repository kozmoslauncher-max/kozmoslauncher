// KozmosPkg.h - Kozmos guncelleme paketi (GitHub gerekmez: paket Discord'dan indirilir, launcher'da secilir)
//
// Paket: .zip; kokunde kozmos-paket.ini bulunur:
//   [paket]
//   surum=1.0.1
//   ad=Kozmos 1.0.1
//   [dosyalar]
//   Kozmos.exe=<sha256>
//   mods/KozmosMenu.asi=<sha256>
//   ...
// Kurulum: once her dosya SHA-256 ile dogrulanir (eksik/fazla/yanlis dosya varsa hicbir sey yazilmaz), sonra
// degisecek dosyalar kozmos\yedek\guncelleme-<zaman>\ altina yedeklenir ve yeni dosyalar yerine konur.
// GERI AL son kurulumu birebir geri dondurur (yeni eklenen dosyalar silinir, eskiler geri kopyalanir).
//
// Yalnizca Kozmos'a ait dosyalar guncellenir. Asla yazilmaz: data\ (kayitlar), cache*, *.rpf, oyun dosyalari,
// KozmosCoop.ini, KozmosRpfMods.ini/.dll, vodka\bindings.ini, tr_yama.ini, kozmos\bindings (kullanicinin tus duzeni).
// Tam Turkce dublaj arsivi olan PC'de KozmosDubDemo.asi kurulmaz. Kapatilmis (.asi.off) eklenti kapali kalir.
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include "miniz.h"
#include "KozmosClean.h"

namespace kzpk {

using ProgressFn = void(*)(int pct, const wchar_t* phase, void* ctx);

struct Result {
    std::wstring version;
    int written = 0, skipped = 0;
    bool exeReplaced = false;
    int code = 0;  // 0 tamam; 1 acilamadi; 2 manifest yok/bozuk; 3 dogrulama hatasi; 4 izin verilmeyen dosya;
                   // 5 yazma hatasi; 6 oyun acik; 7 geri alinacak kurulum yok
    std::string detail;  // hatali dosya adi vb.
};

inline std::wstring W(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
inline std::string Low(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}
inline bool FileExists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
inline void MkDirs(const std::wstring& p) {
    for (size_t i = 3; i < p.size(); ++i)
        if (p[i] == L'\\') CreateDirectoryW(p.substr(0, i).c_str(), nullptr);
    CreateDirectoryW(p.c_str(), nullptr);
}
inline std::wstring Parent(const std::wstring& p) {
    size_t k = p.find_last_of(L'\\');
    return k == std::wstring::npos ? L"" : p.substr(0, k);
}
inline bool ReadFileAll(const std::wstring& p, std::string& out) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart > (1ll << 31)) { CloseHandle(h); return false; }
    out.resize((size_t)sz.QuadPart);
    DWORD got = 0;
    size_t off = 0;
    bool ok = true;
    while (off < out.size()) {
        DWORD want = (DWORD)std::min<size_t>(out.size() - off, 64u << 20);
        if (!ReadFile(h, &out[off], want, &got, nullptr) || got == 0) { ok = false; break; }
        off += got;
    }
    CloseHandle(h);
    return ok;
}
inline bool WriteFileAll(const std::wstring& p, const void* d, size_t n) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const char* c = static_cast<const char*>(d);
    size_t off = 0;
    bool ok = true;
    while (off < n) {
        DWORD put = 0, want = (DWORD)std::min<size_t>(n - off, 64u << 20);
        if (!WriteFile(h, c + off, want, &put, nullptr) || put == 0) { ok = false; break; }
        off += put;
    }
    CloseHandle(h);
    return ok;
}

// ---------------------------------------------------------------- SHA-256 (Windows CNG)
inline std::string Sha256(const void* data, size_t n) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hh = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return hex;
    if (BCryptCreateHash(alg, &hh, nullptr, 0, nullptr, 0, 0) == 0) {
        const unsigned char* p = static_cast<const unsigned char*>(data);
        size_t off = 0;
        bool ok = true;
        while (off < n) {
            ULONG chunk = (ULONG)std::min<size_t>(n - off, 1u << 30);
            if (BCryptHashData(hh, const_cast<PUCHAR>(p + off), chunk, 0) != 0) { ok = false; break; }
            off += chunk;
        }
        unsigned char out[32];
        if (ok && BCryptFinishHash(hh, out, 32, 0) == 0) {
            static const char* hx = "0123456789abcdef";
            for (unsigned char b : out) { hex += hx[b >> 4]; hex += hx[b & 15]; }
        }
        BCryptDestroyHash(hh);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return hex;
}

// ---------------------------------------------------------------- yol kurallari
// Paket icindeki yolu duzeltir: '/' -> '\\'. Mutlak yol, surucu, '..' ve bos parca reddedilir.
inline bool NormRel(std::string in, std::string& out) {
    std::replace(in.begin(), in.end(), '/', '\\');
    while (!in.empty() && in[0] == '\\') return false;
    if (in.empty() || in.find(':') != std::string::npos) return false;
    size_t a = 0;
    while (a <= in.size()) {
        size_t b = in.find('\\', a);
        if (b == std::string::npos) b = in.size();
        std::string part = in.substr(a, b - a);
        if (part.empty() || part == "." || part == "..") return false;
        if (part.back() == '.' || part.back() == ' ') return false;
        a = b + 1;
    }
    out = in;
    return true;
}
inline bool StartsWith(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }
inline bool EndsWith(const std::string& s, const char* e) {
    size_t k = strlen(e);
    return s.size() >= k && s.compare(s.size() - k, k, e) == 0;
}
// low: kucuk harfli, '\\' ayracli yol
inline bool Allowed(const std::string& low) {
    // kesin yasaklar
    if (EndsWith(low, ".rpf") || low.find("game_scarlett_master") != std::string::npos) return false;
    if (StartsWith(low, "data\\") || StartsWith(low, "cache")) return false;
    if (EndsWith(low, "kozmoscoop.ini") || low.find("kozmosrpfmods") != std::string::npos) return false;
    if (EndsWith(low, "bindings.ini") || StartsWith(low, "kozmos\\bindings\\")) return false;
    if (EndsWith(low, "tr_yama.ini") || StartsWith(low, "kozmos\\state\\") || StartsWith(low, "kozmos\\yedek\\")) return false;
    if (EndsWith(low, "kozmos.ini") || EndsWith(low, "updater.ini")) return false;
    if (StartsWith(low, "mods\\kozmosspotify\\assets\\user\\") || StartsWith(low, "mods\\kozmosspotify\\assets\\custommusic\\")) return false;
    // izinli dosyalar
    static const char* exact[] = {"kozmos.exe", "mods\\kozmosmenu.asi", "mods\\kozmoscoop.asi", "mods\\kozmoskeys.asi",
                                  "mods\\kozmosdubdemo.asi", "mods\\kozmosspotify.asi", "mods\\florinida fr.dll",
                                  "mods\\florinidahud.renderer", "mods\\florinida fr-station.ini", "mods\\florinida fr-streets.ini",
                                  "kozmos\\kozmosupdater.exe",
                                  "ucuncu-taraf-lisanslar.txt", "kozmos-gta6.ico", "mods\\benioku.txt",
                                  // Kozmos Cekirdek (Kozmos'un kendi derledigi cekirdek)
                                  "vodka\\vodka.exe", "vodka\\kozmos-cekirdek.txt", "vodka\\version.txt",
                                  "vodka\\license", "vodka\\launch-vodka.ps1"};
    for (auto e : exact) if (low == e) return true;
    static const char* dirs[] = {"kozmos\\dublaj\\", "kozmos\\dublaj_demo\\", "kozmos\\hazir-hikayeler\\", "kozmos\\tr\\",
                                 "kozmos\\tools\\", "kozmos\\licenses\\", "vodka\\tr_yama\\", "vodka\\shader-replace\\",
                                 "vodka\\scripts\\", "vodka\\licenses\\"};
    for (auto d : dirs) if (StartsWith(low, d)) return true;
    if (StartsWith(low, "mods\\kozmosmenu\\")) {
        // menunun kendi yazdigi kullanici dosyalari (settings.ini, kayitli araclar...) korunur
        std::string rest = low.substr(16);
        if (rest.find('\\') == std::string::npos && EndsWith(rest, ".ini")) return false;
        return true;
    }
    if (StartsWith(low, "mods\\kozmosspotify\\")) {
        std::string rest = low.substr(19);
        if (rest.find('\\') == std::string::npos && EndsWith(rest, ".ini")) return false;
        return true;
    }
    if (StartsWith(low, "mods\\ekstra\\")) {
        if (EndsWith(low, ".ini")) return false;
        return true;
    }
    // Gelecek ekstra modlar (yalnizca mods\ altindaki .asi eklentileri; kozmosrpfmods yukarida engelli)
    if (StartsWith(low, "mods\\") && low.find('\\', 5) == std::string::npos && EndsWith(low, ".asi")) {
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- manifest
struct Manifest {
    std::string version, name;
    std::map<std::string, std::string> files;  // kucuk harfli rel -> sha256
    std::map<std::string, std::string> orig;   // kucuk harfli rel -> paketteki yazilis
};
inline bool ParseManifest(const std::string& t, Manifest& m) {
    std::string sec;
    size_t a = 0;
    while (a < t.size()) {
        size_t b = t.find('\n', a);
        if (b == std::string::npos) b = t.size();
        std::string l = t.substr(a, b - a);
        a = b + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
        size_t s0 = 0;
        while (s0 < l.size() && (l[s0] == ' ' || l[s0] == '\t')) ++s0;
        l = l.substr(s0);
        if (l.size() >= 3 && (unsigned char)l[0] == 0xEF) l = l.substr(3);
        if (l.empty() || l[0] == ';' || l[0] == '#') continue;
        if (l[0] == '[') { sec = Low(l); continue; }
        size_t eq = l.find('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        while (!k.empty() && k.back() == ' ') k.pop_back();
        while (!v.empty() && v[0] == ' ') v.erase(0, 1);
        if (sec == "[paket]") {
            if (Low(k) == "surum") m.version = v;
            else if (Low(k) == "ad") m.name = v;
        } else if (sec == "[dosyalar]") {
            std::string rel;
            if (!NormRel(k, rel)) return false;
            std::string h = Low(v);
            if (h.size() != 64) return false;
            m.files[Low(rel)] = h;
            m.orig[Low(rel)] = rel;
        }
    }
    if (m.version.empty() || m.version.size() > 32 || m.files.empty()) return false;
    for (char c : m.version)
        if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_')) return false;
    return true;
}

inline std::wstring Stamp() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t b[32];
    swprintf(b, 32, L"%04u%02u%02u-%02u%02u%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}
inline std::wstring VersionFile(const std::wstring& base) { return base + L"\\kozmos\\state\\kozmos-surum.txt"; }
inline std::wstring LastFile(const std::wstring& base) { return base + L"\\kozmos\\state\\paket-son.txt"; }
inline std::string ReadSmallA(const std::wstring& p) {
    std::string s;
    if (!ReadFileAll(p, s)) return "";
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF) s = s.substr(3);
    return s;
}
inline std::wstring InstalledVersion(const std::wstring& base, const wchar_t* fallback) {
    std::string v = ReadSmallA(VersionFile(base));
    return v.empty() ? std::wstring(fallback) : W(v);
}

// Kozmos.exe calisirken uzerine yazilamaz: once .old olarak adlandirilir (Windows buna izin verir).
inline bool PlaceFile(const std::wstring& tmp, const std::wstring& target, bool isSelfExe) {
    if (isSelfExe && FileExists(target)) {
        std::wstring old = target + L".old";
        DeleteFileW(old.c_str());
        if (!MoveFileExW(target.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) return false;
        if (!MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            MoveFileExW(old.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING);
            return false;
        }
        return true;
    }
    return MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

// kozmos\yedek\guncelleme-* klasorlerinden en yeni 'keep' tanesi kalir
inline void DeleteTreeW(const std::wstring& d) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((d + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..")) continue;
            std::wstring a = d + L"\\" + fd.cFileName;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) DeleteTreeW(a);
            else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryW(a.c_str());
            else { SetFileAttributesW(a.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(a.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(d.c_str());
}
inline void PruneBackups(const std::wstring& base, size_t keep) {
    std::wstring root = base + L"\\kozmos\\yedek";
    std::vector<std::wstring> v;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((root + L"\\guncelleme-*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) v.push_back(fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(v.begin(), v.end(), [](const std::wstring& a, const std::wstring& b) { return a > b; });
    std::string last = ReadSmallA(LastFile(base));
    for (size_t i = keep; i < v.size(); ++i)
        if (W(last) != v[i]) DeleteTreeW(root + L"\\" + v[i]);
}

struct Planned {
    std::string relLow;   // paketteki yol
    std::string writeRel; // diske yazilacak yol (.asi.off olabilir)
    mz_uint index = 0;
};

inline Result Install(const std::wstring& base, const std::wstring& zipPath, bool fullDubArchive, bool gameRunning,
                      ProgressFn cb = nullptr, void* cbCtx = nullptr) {
    Result r;
    if (gameRunning) { r.code = 6; return r; }
    if (cb) cb(78, L"Paket a\x00E7\x0131l\x0131yor...", cbCtx);
    std::string data;
    if (!ReadFileAll(zipPath, data)) { r.code = 1; return r; }
    mz_zip_archive za{};
    if (!mz_zip_reader_init_mem(&za, data.data(), data.size(), 0)) { r.code = 1; return r; }
    struct Closer { mz_zip_archive* z; ~Closer() { mz_zip_reader_end(z); } } closer{&za};

    // 1) manifest
    Manifest m;
    int mi = mz_zip_reader_locate_file(&za, "kozmos-paket.ini", nullptr, 0);
    if (mi < 0) { r.code = 2; return r; }
    {
        size_t sz = 0;
        void* p = mz_zip_reader_extract_to_heap(&za, (mz_uint)mi, &sz, 0);
        if (!p) { r.code = 2; return r; }
        std::string t(static_cast<char*>(p), sz);
        mz_free(p);
        if (!ParseManifest(t, m)) { r.code = 2; return r; }
    }
    r.version = W(m.version);

    // 2) dogrulama: paketteki her dosya manifestte olmali, izinli olmali ve SHA-256 tutmali
    if (cb) cb(79, L"Dosyalar do\x011Frulan\x0131yor...", cbCtx);
    std::vector<Planned> plan;
    std::map<std::string, bool> seen;
    mz_uint n = mz_zip_reader_get_num_files(&za);
    for (mz_uint i = 0; i < n; ++i) {
        if (cb && n > 0 && (i == 0 || (i % 40) == 0 || i + 1 == n)) {
            int pct = 79 + static_cast<int>(7ULL * (i + 1) / n);
            cb(pct, L"Dosyalar do\x011Frulan\x0131yor...", cbCtx);
        }
        if (mz_zip_reader_is_file_a_directory(&za, i)) continue;
        mz_zip_archive_file_stat fs;
        if (!mz_zip_reader_file_stat(&za, i, &fs)) { r.code = 3; return r; }
        std::string rel;
        if (!NormRel(fs.m_filename, rel)) { r.code = 4; r.detail = fs.m_filename; return r; }
        std::string low = Low(rel);
        if (low == "kozmos-paket.ini") continue;
        auto it = m.files.find(low);
        if (it == m.files.end()) { r.code = 3; r.detail = rel; return r; }
        if (!Allowed(low)) { r.code = 4; r.detail = rel; return r; }
        size_t sz = 0;
        void* p = mz_zip_reader_extract_to_heap(&za, i, &sz, 0);
        if (!p) { r.code = 3; r.detail = rel; return r; }
        std::string h = Sha256(p, sz);
        mz_free(p);
        if (h != it->second) { r.code = 3; r.detail = rel; return r; }
        seen[low] = true;
        Planned pl;
        pl.relLow = low;
        pl.writeRel = m.orig[low];
        pl.index = i;
        plan.push_back(pl);
    }
    for (auto& kv : m.files)
        if (!seen.count(kv.first)) { r.code = 3; r.detail = m.orig[kv.first]; return r; }

    // 3) yazilacaklar: dublaj arsivi olan PC'de demo eklentisi atlanir; kapali eklenti kapali kalir
    std::vector<Planned> todo;
    for (auto& pl : plan) {
        if (fullDubArchive && pl.relLow == "mods\\kozmosdubdemo.asi") { r.skipped++; continue; }
        if (EndsWith(pl.relLow, ".asi") || pl.relLow == "mods\\florinida fr.dll") {
            std::wstring on = base + L"\\" + W(pl.writeRel), off = on + L".off";
            if (!FileExists(on) && FileExists(off)) pl.writeRel += ".off";
        }
        todo.push_back(pl);
    }

    // 4) yedek + yaz
    if (cb) cb(87, L"Yedekleniyor ve eski dosyalar temizleniyor...", cbCtx);
    std::wstring bdirName = L"guncelleme-" + Stamp();
    std::wstring bdir = base + L"\\kozmos\\yedek\\" + bdirName;
    MkDirs(bdir);
    std::string yedek = "[yedek]\r\nonceki_surum=" + ReadSmallA(VersionFile(base)) + "\r\nsurum=" + m.version + "\r\n[dosyalar]\r\n";
    for (auto& pl : todo) {
        std::wstring target = base + L"\\" + W(pl.writeRel);
        bool existed = FileExists(target);
        if (existed) {
            std::wstring bk = bdir + L"\\" + W(pl.writeRel);
            MkDirs(Parent(bk));
            if (!CopyFileW(target.c_str(), bk.c_str(), FALSE)) { r.code = 5; r.detail = pl.writeRel; return r; }
        }
        yedek += pl.writeRel + "=" + (existed ? "1" : "0") + "\r\n";
    }
    if (!WriteFileAll(bdir + L"\\yedek.ini", yedek.data(), yedek.size())) { r.code = 5; return r; }
    // shader-replace iceriyorsa eski artikalari temizle
    for (auto& pl : todo) {
        if (pl.relLow.compare(0, 21, "vodka\\shader-replace\\") == 0) {
            kzcln::WipeStaleShaders(base);
            break;
        }
    }
    const size_t totalTodo = todo.size();
    for (size_t idx = 0; idx < totalTodo; ++idx) {
        auto& pl = todo[idx];
        if (cb && totalTodo > 0 && (idx == 0 || (idx % 20) == 0 || idx + 1 == totalTodo)) {
            int pct = 88 + static_cast<int>(8ULL * (idx + 1) / totalTodo);
            wchar_t msg[96];
            swprintf_s(msg, L"Dosyalar kuruluyor (%zu / %zu)...", idx + 1, totalTodo);
            cb(pct, msg, cbCtx);
        }
        std::wstring target = base + L"\\" + W(pl.writeRel);
        MkDirs(Parent(target));
        size_t sz = 0;
        void* p = mz_zip_reader_extract_to_heap(&za, pl.index, &sz, 0);
        if (!p) { r.code = 5; r.detail = pl.writeRel; break; }
        std::wstring tmp = target + L".kzyeni";
        bool ok = WriteFileAll(tmp, p, sz);
        mz_free(p);
        bool self = (pl.relLow == "kozmos.exe");
        if (!ok || !PlaceFile(tmp, target, self)) {
            DeleteFileW(tmp.c_str());
            r.code = 5;
            r.detail = pl.writeRel;
            break;
        }
        if (self) r.exeReplaced = true;
        r.written++;
    }
    MkDirs(base + L"\\kozmos\\state");
    std::string last = "\xEF\xBB\xBF" + std::string(bdirName.begin(), bdirName.end());
    WriteFileAll(LastFile(base), last.data(), last.size());
    if (r.code == 0) {
        WriteFileAll(VersionFile(base), m.version.data(), m.version.size());
        PruneBackups(base, 5);
        if (cb) cb(98, L"\x00C7" L"ak\x0131\x015Fmalar temizleniyor ve modlar haz\x0131rlan\x0131yor...", cbCtx);
        kzcln::CleanConflicts(base);
        if (cb) cb(100, L"G\x00FCncelleme tamamland\x0131 \x2714", cbCtx);
    }
    return r;
}

inline Result Rollback(const std::wstring& base, bool gameRunning) {
    Result r;
    if (gameRunning) { r.code = 6; return r; }
    std::string last = ReadSmallA(LastFile(base));
    if (last.empty() || last.find_first_of("\\/:") != std::string::npos) { r.code = 7; return r; }
    std::wstring bdir = base + L"\\kozmos\\yedek\\" + W(last);
    std::string ini;
    if (!ReadFileAll(bdir + L"\\yedek.ini", ini)) { r.code = 7; return r; }
    std::string sec, prevVer;
    size_t a = 0;
    while (a < ini.size()) {
        size_t b = ini.find('\n', a);
        if (b == std::string::npos) b = ini.size();
        std::string l = ini.substr(a, b - a);
        a = b + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.empty()) continue;
        if (l[0] == '[') { sec = Low(l); continue; }
        size_t eq = l.rfind('=');
        if (eq == std::string::npos) continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        if (sec == "[yedek]") { if (k == "onceki_surum") prevVer = v; continue; }
        std::string rel;
        if (sec != "[dosyalar]" || !NormRel(k, rel) || !Allowed(Low(rel.size() > 4 && EndsWith(Low(rel), ".off") ? rel.substr(0, rel.size() - 4) : rel))) continue;
        std::wstring target = base + L"\\" + W(rel);
        bool self = (Low(rel) == "kozmos.exe");
        if (v == "1") {
            std::wstring src = bdir + L"\\" + W(rel);
            std::wstring tmp = target + L".kzyeni";
            if (!CopyFileW(src.c_str(), tmp.c_str(), FALSE) || !PlaceFile(tmp, target, self)) {
                DeleteFileW(tmp.c_str());
                r.code = 5;
                r.detail = rel;
                continue;
            }
            if (self) r.exeReplaced = true;
            r.written++;
        } else if (!self) {
            if (DeleteFileW(target.c_str())) r.written++;
        }
    }
    if (prevVer.empty()) DeleteFileW(VersionFile(base).c_str());
    else WriteFileAll(VersionFile(base), prevVer.data(), prevVer.size());
    DeleteFileW(LastFile(base).c_str());
    r.version = W(prevVer);
    return r;
}

}  // namespace kzpk
