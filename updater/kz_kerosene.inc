// ---------------------------------------------------------------- Kozmos Menu (Kerosene) bileseni
//
// Kozmos Menu = Kerosene (ACDevkit, MIT) + Kozmos temasi + tamamlanmis Turkce + Kozmos adlandirmasi.
// Bu bolum, VODKA'daki ayni guvenlik kurallariyla Kerosene'i gunceller:
//   * surum: GitHub releases/latest yonlendirmesi (latest kanal) ya da manifest [kerosene] stable= (stable kanal)
//   * Kerosene-<surum>-larp.zip indirilir, Kerosene-<surum>-SHA256SUMS.txt ile dogrulanir
//   * yalnizca zip'teki mods\ dosyalari yazilir (Kerosene.asi, ViceHook.dll, mods\Kerosene\...)
//   * kullanicinin dosyalari (settings.ini, kayitli kiyafet/arac/yerler, banner.png, temalar) asla ezilmez
//   * KozmosRpfMods / KozmosCoop / KozmosKeys / ViceHook.ini / dublaj asla ellenmez
//   * degisen her dosyanin eski hali kozmos\rollback\kerosene-<eski>\ altina yedeklenir (geri alinabilir)
//   * kurulumdan sonra Kozmos Turkcesi yeniden uygulanir (resmi tr-TR + kozmos\tr\kerosene-tr-ek.ini + Kozmos adi)
//
//   * Kozmos yamali derleme koruması: kurulu Kerosene.asi Kozmos yamali ise (derlemeye gomulu "Kozmos yamasi N"),
//     duz Kerosene paketi onun ustune yazilmaz; Kozmos yamali paket (manifest/updater.ini [kerosene]
//     kozmos_zip_url + kozmos_zip_sha256) beklenir. Zorlamak icin: menu-update --force
//
// Komutlar: KozmosUpdater menu-status | menu-check [--force] | menu-update [--version X] [--zip Z --sums S] [--force]
//           | menu-rollback | menu-tr

struct MenuCtx {
    std::wstring mods, keroDir, trExtra;
    std::string repo = "ACDevkit/Kerosene";
    std::string flavor = "larp";
};

static MenuCtx menuCtx(const Ctx& c) {
    MenuCtx m;
    m.mods = joinp(c.base, L"mods");
    m.keroDir = joinp(m.mods, L"Kerosene");
    m.trExtra = joinp(joinp(c.kozmos, L"tr"), L"kerosene-tr-ek.ini");
    m.repo = c.cfg.get("kerosene", "repo", m.repo);
    m.flavor = c.cfg.get("kerosene", "flavor", m.flavor);
    return m;
}

// Menu dosyalari yalnizca mods\ altina yazilir; Kozmos'un kendi eklentileri ve dublaj baglantisi asla.
static bool menuSafeTarget(const Ctx& c, const MenuCtx& m, const std::wstring& p) {
    std::wstring l = lower(p);
    if (l.find(L"kozmosdublaj") != std::wstring::npos) return false;
    if (isUnder(p, c.kozmos)) return true;
    if (!isUnder(p, m.mods)) return false;
    std::wstring rel = l.substr(fullPath(m.mods).size());
    while (!rel.empty() && rel[0] == L'\\') rel.erase(0, 1);
    for (const wchar_t* deny : {L"kozmosrpfmods", L"kozmoscoop", L"kozmoskeys", L"vicehook.ini"})
        if (rel.compare(0, wcslen(deny), deny) == 0) return false;
    return true;
}

// Kullaniciya ait, guncellemede asla ezilmeyen dosyalar (zip'te varsa bile)
static bool menuUserFile(const std::wstring& relLower) {
    static const wchar_t* keep[] = {L"kerosene\\settings.ini", L"kerosene\\state.ini", L"kerosene\\banner.png",
                                    L"kerosene\\bodyshape.ini", L"kerosene\\outfits.ini", L"kerosene\\restore_point.ini",
                                    L"kerosene\\bookmarks.txt", L"kerosene\\loadouts.txt", L"kerosene\\saved_npcs.ini",
                                    L"kerosene\\saved_character_looks.ini", L"kerosene\\vehicles_saved.ini"};
    for (auto k : keep) if (relLower == k) return true;
    if (relLower.compare(0, 16, L"kerosene\\themes\\") == 0 && relLower != L"kerosene\\themes\\readme.txt") {
        // temalar: zip'tekiler yalnizca yoksa yazilir (kullanici degistirmis olabilir)
        return false;
    }
    if (relLower.compare(0, 17, L"kerosene\\backup\\") == 0 || relLower.compare(0, 17, L"kerosene\\addons\\") == 0) return true;
    return false;
}

// Kozmos yamali Kerosene.asi'yi tanir: derlemeye gomulu "Kozmos yamas\xC4\xB1 N" (src/version.h KOZMOS_PATCH_STRING)
static int kozmosPatchOf(const uint8_t* p, size_t n) {
    static const char mark[] = "Kozmos yamas\xC4\xB1 ";
    const size_t ml = sizeof(mark) - 1;
    for (size_t i = 0; i + ml < n; i++) {
        if (p[i] != 'K' || memcmp(p + i, mark, ml) != 0) continue;
        int v = 0;
        size_t j = i + ml;
        while (j < n && p[j] >= '0' && p[j] <= '9' && v < 100000) v = v * 10 + (p[j++] - '0');
        if (j > i + ml) return v;
    }
    return 0;
}
static int kozmosPatchOfFile(const std::wstring& f) {
    std::vector<uint8_t> d;
    if (!readFile(f, d)) return 0;
    return kozmosPatchOf(d.data(), d.size());
}
static int menuInstalledPatch(const MenuCtx& m) { return kozmosPatchOfFile(joinp(m.mods, L"Kerosene.asi")); }

static std::string menuInstalledVersion(const Ctx& c) {
    Ini st;
    st.load(joinp(c.state, L"kerosene-installed.ini"));
    return normVer(st.get("kerosene", "version"));
}

static bool menuResolveLatest(const Ctx& c, const MenuCtx& m, std::string& ver, std::string& err) {
    HttpResult r = httpGet(W("https://github.com/" + m.repo + "/releases/latest"), false, 1 << 20);
    size_t t = r.location.find("/releases/tag/");
    if ((r.status == 301 || r.status == 302 || r.status == 303 || r.status == 307) && t != std::string::npos) {
        ver = normVer(r.location.substr(t + 14));
        if (validVer(ver)) return true;
    }
    HttpResult a = httpGet(W("https://api.github.com/repos/" + m.repo + "/releases/latest"), true, 4 << 20);
    if (a.status == 200) {
        std::string j(a.body.begin(), a.body.end());
        ver = normVer(jsonStr(j, "tag_name"));
        if (validVer(ver)) return true;
    }
    err = "Kerosene son surumu bulunamadi (" + (r.err.empty() ? "HTTP " + std::to_string(r.status) : r.err) + ")";
    return false;
}

static bool menuResolveTarget(const Ctx& c, const MenuCtx& m, Target& t, std::string& err) {
    if (c.channel == "stable") {
        if (c.manifestUrl.empty()) {
            // manifest yoksa: updater.ini [kerosene] stable= (setup'in onayladigi surum)
            t.ver = normVer(c.cfg.get("kerosene", "stable"));
            t.pinnedZipSha = c.cfg.get("kerosene", "zip_sha256");
            t.kozmosUrl = trim(c.cfg.get("kerosene", "kozmos_zip_url"));
            t.kozmosSha = U8(lower(W(trim(c.cfg.get("kerosene", "kozmos_zip_sha256")))));
            if (validVer(t.ver)) return true;
            err = "stable kanal icin manifest_url ya da [kerosene] stable= yok";
            return false;
        }
        HttpResult r = httpGet(W(c.manifestUrl), true, 1 << 20);
        if (r.status != 200) { err = "manifest indirilemedi (" + (r.err.empty() ? "HTTP " + std::to_string(r.status) : r.err) + ")"; return false; }
        std::wstring tmp = joinp(c.state, L"channel-remote.ini");
        writeFileAtomic(tmp, r.body.data(), r.body.size());
        Ini mi;
        mi.load(tmp);
        t.ver = normVer(mi.get("kerosene", "stable"));
        t.pinnedZipSha = U8(lower(W(mi.get("kerosene", "zip_sha256"))));
        t.kozmosUrl = trim(mi.get("kerosene", "kozmos_zip_url"));
        t.kozmosSha = U8(lower(W(trim(mi.get("kerosene", "kozmos_zip_sha256")))));
        if (!validVer(t.ver)) { err = "manifestte gecerli [kerosene] stable= yok"; return false; }
        return true;
    }
    return menuResolveLatest(c, m, t.ver, err);
}

static void menuWriteStatus(const Ctx& c, const std::string& inst, const std::string& target, const std::string& msg, int avail = -1) {
    Ini s;
    s.set("menu", "installed", inst);
    s.set("menu", "target", target);
    s.set("menu", "channel", c.channel);
    if (avail < 0) avail = (!target.empty() && verCmp(target, inst) > 0) ? 1 : 0;
    s.set("menu", "available", avail ? "1" : "0");
    s.set("menu", "last_check", nowIso());
    s.set("menu", "last_check_unix", std::to_string(nowUnix()));
    s.set("menu", "message", msg);
    writeText(joinp(c.state, L"menu-status.ini"), s.dump());
}

// ---- Kozmos Turkcesi: resmi tr-TR.ini + eksik satirlar + Kozmos adi

static const char* kKozmosTrMark = "# ---- Kozmos Menu (Kozmos GTA VI): Kerosene Turkcesinde eksik kalan satirlar ----";
static const char* kKozmosTrMarkOld = "# ---- Kozmos Menu (KeroKozmos GTA VI): Kerosene Turkcesinde eksik kalan satirlar ----";

static bool startsWith(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

// "Kerosene" urun adini "Kozmos" yapar; klasor/dosya yollari, adresler, emegi gecenler ve oyundaki esya adlari kalir.
static std::string kozmosRebrand(const std::string& key, const std::string& v) {
    if (!startsWith(key, "text.")) return v;
    static const char* skip[] = {"kerosene.gg", "update.bat", "ViceHook.dll", "derlendi", "test edilmemi", "Discord",
                                 "pull request", "github", "issue #", "discussion #", "worldsmith", "Kerosene Tuesday"};
    for (auto s : skip) if (v.find(s) != std::string::npos) return v;
    static const std::pair<const char*, const char*> suf[] = {{"nın", "un"}, {"den", "tan"}, {"in", "un"}, {"de", "ta"},
                                                              {"ı", "u"}, {"i", "u"}, {"e", "a"}};
    std::string o;
    size_t i = 0;
    const std::string K = "Kerosene";
    while (i < v.size()) {
        size_t f = v.find(K, i);
        if (f == std::string::npos) { o += v.substr(i); break; }
        o += v.substr(i, f - i);
        size_t e = f + K.size();
        char nx = e < v.size() ? v[e] : '\0';
        bool word = (nx >= 'a' && nx <= 'z') || (nx >= 'A' && nx <= 'Z') || (nx >= '0' && nx <= '9') || nx == '_';
        if (nx == '\\' || nx == '.' || word) { o += K; i = e; continue; }  // yol, dosya adi ya da baska kelime
        // ek: Kerosene'in / Kerosene’in
        std::string ap;
        if (nx == '\'') ap = "'";
        else if (v.compare(e, 3, "\xE2\x80\x99") == 0) ap = "\xE2\x80\x99";
        if (!ap.empty()) {
            size_t s0 = e + ap.size(), s1 = s0;
            while (s1 < v.size() && ((unsigned char)v[s1] >= 0x80 || (v[s1] >= 'a' && v[s1] <= 'z'))) s1++;
            std::string sf = v.substr(s0, s1 - s0), rep = sf;
            for (auto& p : suf) if (sf == p.first) { rep = p.second; break; }
            o += "Kozmos" + ap + rep;
            i = s1;
        } else {
            o += "Kozmos";
            i = e;
        }
    }
    return o;
}

// Diger diller (de, fr, es, pt, ru, zh): urun adi "Kerosene" -> "Kozmos"; Turkcedeki gibi yollar, adresler, emegi
// gecenler ve oyundaki esya adlari kalir. Ingilizce menude yazilar derlemenin icinden gelir (en-US.ini yalnizca kontrol).
static std::string kozmosRebrandPlain(const std::string& key, const std::string& v) {
    if (!startsWith(key, "text.")) return v;
    static const char* skip[] = {"kerosene.gg", "update.bat", "ViceHook.dll", "Discord", "pull request", "github", "GitHub",
                                 "issue #", "discussion #", "worldsmith", "Kerosene Tuesday", "ACDevkit"};
    for (auto s : skip) if (v.find(s) != std::string::npos) return v;
    std::string o;
    size_t i = 0;
    const std::string K = "Kerosene";
    while (i < v.size()) {
        size_t f = v.find(K, i);
        if (f == std::string::npos) { o += v.substr(i); break; }
        o += v.substr(i, f - i);
        size_t e = f + K.size();
        char nx = e < v.size() ? v[e] : '\0';
        bool word = (nx >= 'a' && nx <= 'z') || (nx >= 'A' && nx <= 'Z') || (nx >= '0' && nx <= '9') || nx == '_';
        char n2 = e + 1 < v.size() ? v[e + 1] : '\0';
        bool word2 = (n2 >= 'a' && n2 <= 'z') || (n2 >= 'A' && n2 <= 'Z') || (n2 >= '0' && n2 <= '9') || n2 == '_';
        if (nx == 's' && !word2) { o += "Kozmos'"; i = e + 1; continue; }  // Almanca iyelik: Kerosenes -> Kozmos'
        o += (nx == '\\' || nx == '.' || word) ? K : std::string("Kozmos");
        i = e;
    }
    return o;
}
static int menuRebrandOthers(const Ctx& c, const MenuCtx& m) {
    std::wstring dir = joinp(m.keroDir, L"locales");
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(dir, L"*.ini").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int files = 0;
    do {
        std::wstring nm = lower(fd.cFileName);
        if (nm == L"tr-tr.ini" || nm == L"en-us.ini") continue;
        std::wstring p = joinp(dir, fd.cFileName);
        std::string src = readText(p);
        if (src.empty()) continue;
        std::string out;
        size_t i = 0;
        while (i < src.size()) {
            size_t e = src.find('\n', i);
            std::string l = src.substr(i, e == std::string::npos ? std::string::npos : e - i);
            size_t eq = l.find('=');
            if (!l.empty() && l[0] != '#' && l[0] != ';' && eq != std::string::npos)
                l = l.substr(0, eq) + "=" + kozmosRebrandPlain(trim(l.substr(0, eq)), l.substr(eq + 1));
            out += l;
            if (e != std::string::npos) out += "\n";
            i = e == std::string::npos ? src.size() : e + 1;
        }
        if (out != src && menuSafeTarget(c, m, p) && writeText(p, out)) files++;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    if (files) logf("Kozmos adi: %d dil dosyasinda guncellendi", files);
    return files;
}

// locales\tr-TR.ini'yi Kozmos Turkcesine getirir. Idempotent: onceki Kozmos bolumu atilip yeniden eklenir.
static int menuApplyTr(const Ctx& c, const MenuCtx& m, bool quietIfSame = false) {
    std::wstring trPath = joinp(joinp(m.keroDir, L"locales"), L"tr-TR.ini");
    std::string src = readText(trPath);
    if (src.empty()) { logf("Kozmos Turkcesi: %s yok", U8(trPath).c_str()); return 2; }
    bool bom = src.size() >= 3 && (uint8_t)src[0] == 0xEF && (uint8_t)src[1] == 0xBB && (uint8_t)src[2] == 0xBF;
    if (bom) src.erase(0, 3);
    std::vector<std::string> ls = lines(src);
    std::vector<std::string> out;
    std::set<std::string> have;
    int rebr = 0;
    for (auto& l0 : ls) {
        std::string l = l0;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l == kKozmosTrMark || l == kKozmosTrMarkOld) break;  // eski Kozmos bolumu: yeniden olusturulacak
        size_t eq = l.find('=');
        if (!l.empty() && l[0] != '#' && l[0] != ';' && eq != std::string::npos) {
            std::string k = trim(l.substr(0, eq)), v = l.substr(eq + 1);
            have.insert(k);
            std::string nv = kozmosRebrand(k, v);
            if (nv != v) rebr++;
            out.push_back(l.substr(0, eq) + "=" + nv);
        } else out.push_back(l);
    }
    while (!out.empty() && trim(out.back()).empty()) out.pop_back();
    int added = 0;
    std::string ek = readText(m.trExtra);
    if (!ek.empty()) {
        if (ek.size() >= 3 && (uint8_t)ek[0] == 0xEF && (uint8_t)ek[1] == 0xBB && (uint8_t)ek[2] == 0xBF) ek.erase(0, 3);
        std::vector<std::string> extra;
        for (auto& l0 : lines(ek)) {
            std::string l = l0;
            if (!l.empty() && l.back() == '\r') l.pop_back();
            size_t eq = l.find('=');
            if (l.empty() || l[0] == '#' || l[0] == ';' || eq == std::string::npos) continue;
            std::string k = trim(l.substr(0, eq));
            if (have.count(k)) continue;  // resmi ceviri artik var: onu kullan
            have.insert(k);
            extra.push_back(k + "=" + kozmosRebrand(k, l.substr(eq + 1)));
            added++;
        }
        if (!extra.empty()) {
            out.push_back("");
            out.push_back(kKozmosTrMark);
            for (auto& e : extra) out.push_back(e);
        }
    }
    std::string res = bom ? "\xEF\xBB\xBF" : "";
    for (auto& l : out) res += l + "\n";
    if (res == (bom ? "\xEF\xBB\xBF" : "") + src && quietIfSame) return 0;
    if (!menuSafeTarget(c, m, trPath) || !writeText(trPath, res)) { logf("Kozmos Turkcesi yazilamadi: %s", U8(trPath).c_str()); return 2; }
    logf("Kozmos Turkcesi: %d eksik satir eklendi, %d satirda Kozmos adi", added, rebr);
    return 0;
}

static int menuPrune(const Ctx& c) {
    std::vector<std::pair<FILETIME, std::wstring>> dirs;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(c.rollback, L"kerosene-*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back({fd.ftCreationTime, fd.cFileName}); } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(dirs.begin(), dirs.end(), [](auto& a, auto& b) { return CompareFileTime(&a.first, &b.first) > 0; });
    int removed = 0;
    for (size_t i = (size_t)c.keepRollbacks; i < dirs.size(); i++) {
        std::wstring d = joinp(c.rollback, dirs[i].second);
        if (safeTarget(c, d) && removeTree(d)) removed++;
    }
    return removed;
}

static int menuUpdate(Ctx& c, std::string wantVer, const std::wstring& zipArg, const std::wstring& sumsArg, bool force = false) {
    MenuCtx m = menuCtx(c);
    std::string which;
    if (gameRunning(which)) { logf("Oyun/VODKA acik (%s). Kapatip tekrar dene.", which.c_str()); return 3; }
    if (!dirExists(m.mods)) mkdirs(m.mods);
    std::string inst = menuInstalledVersion(c);
    int instPatch = menuInstalledPatch(m);
    std::vector<uint8_t> zip, sums;
    std::string pinned, zipName, kzUrl, kzSha;

    if (!zipArg.empty()) {
        if (!readFile(zipArg, zip)) { logf("Zip okunamadi: %s", U8(zipArg).c_str()); return 2; }
        if (!sumsArg.empty() && !readFile(sumsArg, sums)) { logf("SHA dosyasi okunamadi: %s", U8(sumsArg).c_str()); return 2; }
        std::wstring zn = zipArg.substr(zipArg.find_last_of(L"\\/") + 1);
        zipName = U8(zn);
        if (wantVer.empty()) {  // Kerosene-0.12.0-alpha-larp.zip
            size_t a = zipName.find('-'), b = zipName.rfind('-');
            if (a != std::string::npos && b != std::string::npos && b > a) wantVer = zipName.substr(a + 1, b - a - 1);
        }
    } else {
        Target t; std::string terr;
        bool haveT = menuResolveTarget(c, m, t, terr);
        if (wantVer.empty()) {
            if (!haveT) { logf("Hedef surum belirlenemedi: %s", terr.c_str()); menuWriteStatus(c, inst, "", terr); return 2; }
            wantVer = t.ver;
        }
        wantVer = normVer(wantVer);
        if (haveT && normVer(t.ver) == wantVer) { pinned = t.pinnedZipSha; kzUrl = t.kozmosUrl; kzSha = t.kozmosSha; }
        if (!validVer(wantVer)) { logf("Gecersiz surum: %s", wantVer.c_str()); return 2; }
        if (!inst.empty() && verCmp(wantVer, inst) < 0) { logf("Hedef v%s kurulu v%s'den eski: otomatik geri gidilmez (menu-rollback kullan).", wantVer.c_str(), inst.c_str()); return 2; }
        // ayni surum: yalnizca duz Kerosene kuruluysa ve Kozmos yamali paket varsa ona gecilir
        if (inst == wantVer && (kzUrl.empty() || instPatch > 0)) { logf("Kozmos Menu zaten v%s.", inst.c_str()); menuApplyTr(c, m, true); menuRebrandOthers(c, m); menuWriteStatus(c, inst, wantVer, "guncel", 0); return 0; }
        if (!kzUrl.empty()) {
            // Kozmos yamali paket (Kozmos ekibinin derleyip onayladigi): SHA256 sabitlemesi sart
            if (kzSha.size() != 64) { logf("Kozmos yamali paket icin kozmos_zip_sha256 yok/gecersiz: kurulmadi"); return 2; }
            if (kzUrl.compare(0, 8, "https://") != 0) { logf("Kozmos yamali paket adresi https degil: kurulmadi"); return 2; }
            std::string nm = kzUrl.substr(kzUrl.find_last_of('/') + 1);
            size_t q = nm.find('?');
            zipName = q == std::string::npos ? nm : nm.substr(0, q);
            logf("Indiriliyor (Kozmos yamali): %s", kzUrl.c_str());
            HttpResult z = httpGet(W(kzUrl), true, (size_t)256 << 20);
            if (z.status != 200 || z.body.empty()) { logf("Indirilemedi (%s)", z.err.empty() ? ("HTTP " + std::to_string(z.status)).c_str() : z.err.c_str()); return 2; }
            zip.swap(z.body);
            pinned = kzSha;
        } else {
            zipName = "Kerosene-" + wantVer + "-" + m.flavor + ".zip";
            std::string base = "https://github.com/" + m.repo + "/releases/download/v" + wantVer + "/";
            logf("Indiriliyor: %s", (base + zipName).c_str());
            HttpResult z = httpGet(W(base + zipName), true, (size_t)256 << 20);
            if (z.status != 200 || z.body.empty()) { logf("Indirilemedi (%s)", z.err.empty() ? ("HTTP " + std::to_string(z.status)).c_str() : z.err.c_str()); return 2; }
            zip.swap(z.body);
            HttpResult s = httpGet(W(base + "Kerosene-" + wantVer + "-SHA256SUMS.txt"), true, 1 << 20);
            if (s.status == 200) sums.swap(s.body);
        }
    }

    // dogrulama: SHA256SUMS ve/veya manifest sabitlemesi; ikisi de yoksa kurulmaz
    std::string got = sha256v(zip), expect;
    if (!sums.empty()) {
        for (auto& l : lines(std::string(sums.begin(), sums.end()))) {
            std::string t = trim(l);
            size_t sp = t.find_first_of(" \t");
            if (sp == std::string::npos) continue;
            std::string h = U8(lower(W(t.substr(0, sp)))), n = trim(t.substr(sp));
            if (!n.empty() && n[0] == '*') n.erase(0, 1);
            if (n == zipName) expect = h;
        }
    }
    if (!pinned.empty() && !expect.empty() && pinned != expect) { logf("SHA uyusmazligi (manifest ve SHA256SUMS farkli)"); return 2; }
    if (expect.empty()) expect = pinned;
    if (expect.empty()) { logf("Dogrulanamadi: %s icin SHA256 yok", zipName.c_str()); return 2; }
    if (got != expect) { logf("SHA256 tutmuyor! beklenen %s, gelen %s", expect.c_str(), got.c_str()); return 2; }
    logf("SHA256 dogrulandi: %s", got.c_str());

    // zip'i oku: yalnizca mods\ altindaki dosyalar
    mz_zip_archive za{};
    if (!mz_zip_reader_init_mem(&za, zip.data(), zip.size(), 0)) { logf("zip acilamadi"); return 2; }
    struct Entry { std::wstring rel; std::vector<uint8_t> data; };
    std::vector<Entry> ents;
    std::vector<Entry> lic;
    bool ok = true;
    mz_uint n = mz_zip_reader_get_num_files(&za);
    for (mz_uint i = 0; i < n && ok; i++) {
        mz_zip_archive_file_stat fs;
        if (!mz_zip_reader_file_stat(&za, i, &fs) || mz_zip_reader_is_file_a_directory(&za, i)) continue;
        std::wstring rel = toBackslash(W(fs.m_filename));
        while (!rel.empty() && rel[0] == L'\\') rel.erase(0, 1);
        if (rel.find(L"..") != std::wstring::npos || rel.find(L':') != std::wstring::npos) { logf("supheli zip yolu: %s", U8(rel).c_str()); ok = false; break; }
        std::wstring rl = lower(rel);
        bool isMod = rl.compare(0, 5, L"mods\\") == 0;
        bool isLic = rl.compare(0, 9, L"licenses\\") == 0 || rl == L"license.txt" || rl == L"license";
        if (!isMod && !isLic) continue;
        size_t sz = 0;
        void* d = mz_zip_reader_extract_to_heap(&za, i, &sz, 0);
        if (!d) { logf("cikarilamadi: %s", U8(rel).c_str()); ok = false; break; }
        Entry e{isMod ? rel.substr(5) : rel, std::vector<uint8_t>((uint8_t*)d, (uint8_t*)d + sz)};
        mz_free(d);
        (isMod ? ents : lic).push_back(std::move(e));
    }
    mz_zip_reader_end(&za);
    if (!ok) return 2;
    bool hasAsi = false;
    int newPatch = 0;
    for (auto& e : ents)
        if (lower(e.rel) == L"kerosene.asi") { hasAsi = true; newPatch = kozmosPatchOf(e.data.data(), e.data.size()); }
    if (!hasAsi) { logf("Zip'te mods\\Kerosene.asi yok: bu bir larp paketi degil"); return 2; }
    // Kozmos yamali derleme koruması
    if (instPatch > 0 && newPatch == 0 && !force) {
        logf("Kurulu Kozmos Menu Kozmos yamali (yama %d). Bu paket duz Kerosene v%s: Diller, Kozmos Ekstra ve renk kareleri kaybolurdu.",
             instPatch, wantVer.c_str());
        logf("Kozmos yamali paket gelene kadar bekletildi (manifest [kerosene] kozmos_zip_url). Yine de kurmak icin: menu-update --force");
        menuWriteStatus(c, inst, wantVer, "kozmos yamali paket bekleniyor", 0);
        return 5;
    }

    // yedek + yazma (journal: R=degisti, A=eklendi)
    std::wstring rb = joinp(c.rollback, W("kerosene-" + (inst.empty() ? std::string("onceki") : inst) + "-" + std::to_string(nowUnix())));
    mkdirs(rb);
    std::string journal = "# Kozmos Menu guncellemesi: v" + inst + " -> v" + wantVer + "\r\n";
    int wrote = 0, kept = 0, same = 0;
    for (auto& e : ents) {
        std::wstring dst = joinp(m.mods, e.rel), rl = lower(e.rel);
        if (!menuSafeTarget(c, m, dst)) { logf("Atlandi (korunan yol): %s", U8(e.rel).c_str()); continue; }
        bool exists = fileExists(dst);
        bool themeFile = rl.compare(0, 16, L"kerosene\\themes\\") == 0 && rl != L"kerosene\\themes\\readme.txt";
        if (exists && (menuUserFile(rl) || themeFile)) { kept++; continue; }
        if (exists && sha256File(dst) == sha256v(e.data)) { same++; continue; }
        if (exists) {
            std::vector<uint8_t> old;
            if (!readFile(dst, old) || !writeFileAtomic(joinp(rb, e.rel), old.data(), old.size())) { logf("Yedeklenemedi, durduruldu: %s", U8(e.rel).c_str()); return 2; }
            journal += "R\t" + U8(e.rel) + "\r\n";
        } else journal += "A\t" + U8(e.rel) + "\r\n";
        writeText(joinp(rb, L"_journal.txt"), journal);
        if (!writeFileAtomic(dst, e.data.data(), e.data.size())) { logf("Yazilamadi: %s (menu-rollback ile geri alinabilir)", U8(dst).c_str()); return 2; }
        wrote++;
    }
    std::wstring licDir = joinp(joinp(c.kozmos, L"licenses"), L"kerosene");
    for (auto& e : lic) writeFileAtomic(joinp(licDir, e.rel), e.data.data(), e.data.size());

    Ini st;
    st.set("kerosene", "version", wantVer);
    st.set("kerosene", "previous", inst);
    st.set("kerosene", "zip", zipName);
    st.set("kerosene", "zip_sha256", got);
    st.set("kerosene", "kozmos_patch", std::to_string(newPatch));
    st.set("kerosene", "installed_at", nowIso());
    writeText(joinp(c.state, L"kerosene-installed.ini"), st.dump());
    menuApplyTr(c, m);
    menuRebrandOthers(c, m);
    menuPrune(c);
    menuWriteStatus(c, wantVer, wantVer, "guncellendi", 0);
    logf("Kozmos Menu v%s kuruldu (%s): %d dosya yazildi, %d ayni, %d kullanici dosyasi korundu. Yedek: %s", wantVer.c_str(),
         newPatch ? ("Kozmos yamasi " + std::to_string(newPatch)).c_str() : "duz Kerosene", wrote, same, kept, U8(rb).c_str());
    return 0;
}

static int menuRollback(Ctx& c) {
    MenuCtx m = menuCtx(c);
    std::string which;
    if (gameRunning(which)) { logf("Oyun/VODKA acik (%s). Kapatip tekrar dene.", which.c_str()); return 3; }
    std::vector<std::pair<FILETIME, std::wstring>> dirs;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(joinp(c.rollback, L"kerosene-*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back({fd.ftCreationTime, fd.cFileName}); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (dirs.empty()) { logf("Geri alinacak Kozmos Menu yedegi yok."); return 2; }
    std::sort(dirs.begin(), dirs.end(), [](auto& a, auto& b) { return CompareFileTime(&a.first, &b.first) > 0; });
    std::wstring rb = joinp(c.rollback, dirs[0].second);
    std::string j = readText(joinp(rb, L"_journal.txt"));
    int restored = 0, removedN = 0;
    std::vector<std::wstring> toDelete;
    for (auto& l : lines(j)) {
        if (l.size() < 3 || l[0] == '#') continue;
        std::wstring rel = W(trim(l.substr(2)));
        std::wstring dst = joinp(m.mods, rel);
        if (!menuSafeTarget(c, m, dst)) continue;
        if (l[0] == 'R') {
            std::vector<uint8_t> d;
            if (readFile(joinp(rb, rel), d) && writeFileAtomic(dst, d.data(), d.size())) restored++;
        } else if (l[0] == 'A') {
            if (DeleteFileW(dst.c_str())) removedN++;
        }
    }
    // surum: klasor adi kerosene-<surum>-<zaman>
    std::string nm = U8(dirs[0].second);
    std::string prev = nm.substr(9);
    size_t dash = prev.rfind('-');
    if (dash != std::string::npos) prev = prev.substr(0, dash);
    Ini st;
    st.set("kerosene", "version", prev == "onceki" ? "" : prev);
    st.set("kerosene", "installed_at", nowIso());
    st.set("kerosene", "rolled_back_from", menuInstalledVersion(c));
    st.set("kerosene", "kozmos_patch", std::to_string(menuInstalledPatch(m)));
    writeText(joinp(c.state, L"kerosene-installed.ini"), st.dump());
    menuWriteStatus(c, prev, "", "geri alindi");
    logf("Kozmos Menu geri alindi -> v%s (%d dosya geri yuklendi, %d yeni dosya kaldirildi)", prev.c_str(), restored, removedN);
    removeTree(rb);
    return 0;
}

static int menuCheck(Ctx& c, bool force, std::string* outTarget = nullptr) {
    MenuCtx m = menuCtx(c);
    std::string inst = menuInstalledVersion(c);
    Ini s;
    s.load(joinp(c.state, L"menu-status.ini"));
    long long last = atoll(s.get("menu", "last_check_unix", "0").c_str());
    if (!force && c.checkHours > 0 && nowUnix() - last < (long long)c.checkHours * 3600 && s.get("menu", "installed") == inst) {
        std::string tv = s.get("menu", "target");
        if (outTarget) *outTarget = tv;
        bool avail = s.get("menu", "available") == "1";
        logf("Kozmos Menu kurulu: v%s | %s kanal: v%s (onbellek) | %s", inst.c_str(), c.channel.c_str(), tv.c_str(),
             avail ? "YENI SURUM VAR" : s.get("menu", "message", "guncel").c_str());
        return avail ? 10 : 0;
    }
    Target t; std::string err;
    if (!menuResolveTarget(c, m, t, err)) { logf("Kozmos Menu kontrol edilemedi: %s", err.c_str()); menuWriteStatus(c, inst, "", err); return 2; }
    if (outTarget) *outTarget = t.ver;
    bool avail = verCmp(t.ver, inst) > 0;
    int patch = menuInstalledPatch(m);
    std::string msg = avail ? "yeni surum var" : "guncel";
    if (!t.kozmosUrl.empty() && patch == 0 && !avail && verCmp(t.ver, inst) == 0) { avail = true; msg = "Kozmos yamali paket var"; }
    else if (avail && patch > 0 && t.kozmosUrl.empty()) { avail = false; msg = "v" + t.ver + " cikti; Kozmos yamali paketi bekleniyor"; }
    menuWriteStatus(c, inst, t.ver, msg, avail ? 1 : 0);
    logf("Kozmos Menu kurulu: v%s%s | %s kanal: v%s | %s", inst.c_str(), patch ? (" (Kozmos yamasi " + std::to_string(patch) + ")").c_str() : "",
         c.channel.c_str(), t.ver.c_str(), avail ? "YENI SURUM VAR" : msg.c_str());
    return avail ? 10 : 0;
}

static int menuStatus(Ctx& c) {
    MenuCtx m = menuCtx(c);
    int patch = menuInstalledPatch(m);
    logf("Kozmos Menu (Kerosene %s) : v%s | %s", m.flavor.c_str(), menuInstalledVersion(c).c_str(),
         patch ? ("Kozmos yamasi " + std::to_string(patch)).c_str() : "duz Kerosene (Kozmos yamasi yok)");
    Ini s;
    s.load(joinp(c.state, L"menu-status.ini"));
    logf("Son kontrol: %s -> hedef v%s (%s)", s.get("menu", "last_check", "-").c_str(), s.get("menu", "target", "-").c_str(), s.get("menu", "message", "").c_str());
    std::string tr = readText(joinp(joinp(m.keroDir, L"locales"), L"tr-TR.ini"));
    logf("Kozmos Turkcesi: %s", tr.find(kKozmosTrMark) != std::string::npos ? "uygulanmis" : "UYGULANMAMIS (KozmosUpdater menu-tr)");
    return 0;
}
