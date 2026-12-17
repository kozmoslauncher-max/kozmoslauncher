#include <windows.h>
#include <clocale>
#include <cassert>
#include <functional>
std::map<int, std::wstring> g_known;
int g_failCopyAfter = -1;
inline const wchar_t* T(const wchar_t* s) { return s; }
#define KZS_NO_UI
#include "../KozmosSaves.h"  // derleme: g++ -std=c++17 -Ishim t_saves.cpp -o t_saves (Linux/WSL)
#include <sys/stat.h>

static const std::wstring R = L"\\tmp\\kzt";
static void mk(const std::wstring& p) { kzs::MkDirsW(p); }
static void wr(const std::wstring& p, const std::string& d) { kzs::MkDirsW(kzs::ParentW(p)); FILE* f = fopen(U(p).c_str(), "wb"); fwrite(d.data(), 1, d.size(), f); fclose(f); }
// saves koku altina bir hikaye: yuvalar ve icerik
static void story(const std::wstring& root, const std::vector<std::pair<std::string, std::string>>& slots, int ver = 2) {
    std::wstring t = root + L"\\0009000000000001\\00000000-0000-0000-0000-00007952987a";
    for (auto& s : slots) {
        std::wstring d = t + L"\\" + Wd(s.first.c_str()) + L"\\v" + std::to_wstring(ver);
        wr(d + L"\\0", s.second); wr(d + L"\\1", "meta" + s.second.substr(0, 3)); wr(d + L"\\manifest", "m"); wr(d + L"\\blobs", "b");
    }
    wr(t + L"\\Player~333\\v7\\0", "player-" + std::to_string(rand()));  // parmak izine katilmamali
}
static std::string treeSig(const std::wstring& d) {  // dosya adlari + icerik (kaynak degismedi mi?)
    std::string o;
    std::function<void(const std::wstring&, const std::wstring&)> rec = [&](const std::wstring& p, const std::wstring& rel) {
        auto ds = kzs::SubDirs(p); std::sort(ds.begin(), ds.end());
        auto fs = kzs::Files(p); std::sort(fs.begin(), fs.end(), [](auto& a, auto& b) { return a.name < b.name; });
        for (auto& f : fs) { FILE* x = fopen(U(p + L"\\" + f.name).c_str(), "rb"); char b[4096]; size_t n = fread(b, 1, sizeof b, x); fclose(x); o += U(rel + f.name) + ":" + std::string(b, n) + ";"; }
        for (auto& s : ds) rec(p + L"\\" + s, rel + s + L"/");
    };
    rec(d, L"");
    return o;
}
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main() {
    setlocale(LC_ALL, "C.UTF-8");
    system("rm -rf /tmp/kzt");
    std::wstring local = R + L"\\local", base = local + L"\\CNF-Larp-Community", data = base + L"\\data\\7952987A";
    std::wstring koz = data + L"\\kozmos-saves", live = data + L"\\saves";
    story(live, {{"SARC0015~f3ad", "LIVE-deneme"}});
    story(data + L"\\saves.old", {{"SARC0015~f3ad", "OLD-240"}}, 240);
    story(data + L"\\saves-backup", {{"SARC0015~f3ad", "ORIJINAL-145"}}, 145);
    story(koz + L"\\deneme", {{"SARC0015~f3ad", "LIVE-deneme"}});
    story(koz + L"\\Orijinal Hikaye Kaydi", {{"SARC0015~f3ad", "ORIJINAL-145"}}, 145);
    mk(koz + L"\\Bos Profil");
    wr(koz + L"\\_active.txt", "deneme");
    mk(base + L"\\_kurulum_testi\\data\\7952987A\\kozmos-saves\\Ana Hikaye");
    story(local + L"\\larp\\data\\7952987A\\saves", {{"SARC0000~a", "LARP-A"}, {"SARC0001~b", "LARP-B"}});
    story(local + L"\\darner\\data\\7952987A\\saves", {{"SARC0000~a", "LARP-A"}, {"SARC0001~b", "LARP-B"}});  // ayni kayit
    story(local + L"\\KozmosGTA6\\data\\7952987A\\kozmos-saves\\Eski Profil", {{"SARC0003~c", "KOZ-OLD"}});
    story(local + L"\\Packages\\Foo\\data\\7952987A\\saves", {{"SARC0009~z", "SKIP-PKG"}});
    std::wstring desk = R + L"\\desktop";
    story(desk + L"\\Larp\\data\\7952987A\\saves", {{"SARC0002~d", "DESK-LARP"}});
    std::wstring D = R + L"\\D";
    mk(D + L"\\GTA6.Xbox.v1.0.2.1-CYBERLEEK");
    wr(D + L"\\GTA6.Xbox.v1.0.2.1-CYBERLEEK\\game_scarlett_master.exe", "x");
    story(D + L"\\vodka\\data\\7952987A\\saves", {{"SARC0004~e", "VODKA-STORY"}});
    story(D + L"\\KozmosDublaj\\data\\7952987A\\saves", {{"SARC0005~f", "MUST-NOT-FIND"}});
    g_known = {{1, local}, {3, desk}};

    std::string sigSrcBefore = treeSig(local + L"\\larp") + treeSig(data + L"\\saves.old") + treeSig(desk) + treeSig(D + L"\\vodka");
    std::string sigLiveBefore = treeSig(live);

    auto res = kzs::Scan(base, D + L"\\GTA6.Xbox.v1.0.2.1-CYBERLEEK");
    printf("raw found: %zu\n", res.size());
    kzs::MarkKnown(res, koz, live);
    for (auto& f : res) printf("  kind=%d known=%d slots=%d src=[%s] hint=[%s] title=[%s] name=[%s]\n     dir=%s\n", f.kind, f.known, f.slots, U(f.source).c_str(), U(f.hint).c_str(), U(kzs::Title(f)).c_str(), U(kzs::ProfileNameFor(f)).c_str(), U(f.dir).c_str());
    auto find = [&](const char* needle) -> kzs::Found* { for (auto& f : res) if (U(f.dir).find(needle) != std::string::npos) return &f; return nullptr; };
    CHECK(find("/larp/") || find("/darner/"));
    CHECK(!(find("/larp/") && find("/darner/")));  // ayni icerik bir kez
    CHECK(find("saves.old") && !find("saves.old")->known && find("saves.old")->kind == kzs::K_OLD);
    CHECK(find("saves-backup") == nullptr || find("saves-backup")->known);  // Orijinal profiliyle ayni
    CHECK(find("KozmosGTA6") && find("KozmosGTA6")->kind == kzs::K_KOZMOS && find("KozmosGTA6")->hint == L"Eski Profil");
    CHECK(find("desktop/Larp") && find("desktop/Larp")->source == L"LarpCity");
    CHECK(find("/D/vodka") && find("/D/vodka")->source == L"VODKA");
    CHECK(!find("KozmosDublaj"));
    CHECK(!find("Packages"));
    CHECK(!find("kozmos-saves/deneme") && !find("/saves/0009") );
    for (auto& f : res) CHECK(U(f.dir) != U(live));
    // canli kayit listede olmamali
    for (auto& f : res) CHECK(f.dir != live);

    // ice aktarma
    int imported = 0;
    for (auto& f : res) {
        if (f.known) continue;
        std::wstring nm = kzs::UniqueName(koz, kzs::ProfileNameFor(f));
        bool ok = kzs::Import(f, data, koz, nm);
        CHECK(ok);
        if (ok) {
            imported++;
            int s; ULONGLONG t; uint64_t fp;
            CHECK(kzs::StoryInfo(koz + L"\\" + nm, s, t, fp) && fp == f.fp && s == f.slots);
            // profil duzeni: profil\0009...\<baslik>\SARC
            CHECK(kzs::IsDirW(koz + L"\\" + nm + L"\\0009000000000001\\00000000-0000-0000-0000-00007952987a"));
            printf("  imported -> [%s]\n", U(nm).c_str());
        }
    }
    CHECK(imported == 5);
    CHECK(!kzs::ExistsW(data + L"\\kozmos-tmp"));
    CHECK(treeSig(local + L"\\larp") + treeSig(data + L"\\saves.old") + treeSig(desk) + treeSig(D + L"\\vodka") == sigSrcBefore);  // kaynaklar ayni
    CHECK(treeSig(live) == sigLiveBefore);
    // ikinci tarama: hepsi bilinen
    auto res2 = kzs::Scan(base, D + L"\\GTA6.Xbox.v1.0.2.1-CYBERLEEK");
    kzs::MarkKnown(res2, koz, live);
    int unknown = 0; for (auto& f : res2) if (!f.known) unknown++;
    CHECK(unknown == 0);
    printf("second scan: %zu found, %d unknown\n", res2.size(), unknown);

    // kopyalama hatasi: yarim profil kalmamali
    story(local + L"\\victory\\data\\7952987A\\saves", {{"SARC0000~a", "VIC-1"}, {"SARC0001~b", "VIC-2"}});
    auto r3 = kzs::Scan(base, L""); kzs::MarkKnown(r3, koz, live);
    kzs::Found* vic = nullptr; for (auto& f : r3) if (U(f.dir).find("victory") != std::string::npos) vic = &f;
    CHECK(vic && vic->source == L"VIctory" && !vic->known);
    if (vic) {
        g_failCopyAfter = 3;
        std::wstring nm = kzs::UniqueName(koz, kzs::ProfileNameFor(*vic));
        CHECK(!kzs::Import(*vic, data, koz, nm));
        g_failCopyAfter = -1;
        CHECK(!kzs::ExistsW(koz + L"\\" + nm));
        CHECK(!kzs::ExistsW(data + L"\\kozmos-tmp\\" + nm));
        CHECK(kzs::Import(*vic, data, koz, nm));
    }
    // ayni ad: UniqueName
    CHECK(kzs::UniqueName(koz, L"deneme") == L"deneme 2");
    CHECK(kzs::SafeName(L"a:b/c*?") == L"a b c");
    CHECK(kzs::SafeName(L"_gizli") == L"Hikaye_gizli");

    // donen yedek
    std::wstring bk = data + L"\\kozmos-backup";
    CHECK(kzs::Backup(koz + L"\\deneme", bk, L"deneme"));
    CHECK(kzs::SubDirs(bk + L"\\deneme").size() == 1);
    CHECK(kzs::Backup(koz + L"\\deneme", bk, L"deneme"));
    CHECK(kzs::SubDirs(bk + L"\\deneme").size() == 1);  // degismedi: yeni yedek yok
    for (int i = 0; i < 7; i++) {
        story(koz + L"\\deneme", {{"SARC0015~f3ad", "LIVE-deneme-" + std::to_string(i)}});
        sleep(1);
        CHECK(kzs::Backup(koz + L"\\deneme", bk, L"deneme"));
    }
    printf("backups kept: %zu\n", kzs::SubDirs(bk + L"\\deneme").size());
    CHECK(kzs::SubDirs(bk + L"\\deneme").size() == 5);
    CHECK(kzs::Backup(koz + L"\\Bos Profil", bk, L"Bos Profil") == false);  // bos: yedek yok

    // silme -> cop kutusu -> KAYIT BUL'da gorunur
    std::string sigOrj = treeSig(koz + L"\\Orijinal Hikaye Kaydi");
    CHECK(kzs::Trash(koz + L"\\Orijinal Hikaye Kaydi", bk, L"Orijinal Hikaye Kaydi"));
    CHECK(!kzs::ExistsW(koz + L"\\Orijinal Hikaye Kaydi"));
    CHECK(kzs::Trash(koz + L"\\Bos Profil", bk, L"Bos Profil"));  // bos profil sadece silinir
    CHECK(!kzs::ExistsW(koz + L"\\Bos Profil"));
    auto r4 = kzs::Scan(base, L""); kzs::MarkKnown(r4, koz, live);
    kzs::Found* tr = nullptr; for (auto& f : r4) if (f.kind == kzs::K_TRASH) tr = &f;
    // saves-backup ayni icerikte ve once gelir (K_OLD < K_TRASH): tekrar onu gosterir; ikisi de bilinmiyor olmali
    kzs::Found* sb = nullptr; for (auto& f : r4) if (U(f.dir).find("saves-backup") != std::string::npos) sb = &f;
    CHECK((tr && !tr->known) || (sb && !sb->known));
    if (tr) { printf("trash: [%s] %s\n", U(kzs::Title(*tr)).c_str(), U(tr->dir).c_str()); CHECK(tr->hint == L"Orijinal Hikaye Kaydi"); }
    if (tr) { std::wstring nm = kzs::UniqueName(koz, kzs::ProfileNameFor(*tr)); CHECK(nm == L"Orijinal Hikaye Kaydi"); CHECK(kzs::Import(*tr, data, koz, nm)); CHECK(treeSig(koz + L"\\" + nm) == sigOrj); }

    // secilen klasor
    auto p1 = kzs::ScanFolder(local + L"\\larp\\data\\7952987A", base);
    CHECK(p1.size() == 1 && p1[0].source == L"LarpCity");
    auto p2 = kzs::ScanFolder(local + L"\\larp\\data\\7952987A\\saves", base);
    CHECK(p2.size() == 1 && p2[0].kind == kzs::K_PICKED && p2[0].dir == local + L"\\larp\\data\\7952987A\\saves");
    auto p3 = kzs::ScanFolder(R + L"\\desktop", base);
    CHECK(p3.size() == 1);
    auto p4 = kzs::ScanFolder(R + L"\\D\\GTA6.Xbox.v1.0.2.1-CYBERLEEK", base);
    CHECK(p4.empty());

    printf(fails ? "\n%d FAILED\n" : "\nALL OK\n", fails);
    return fails ? 1 : 0;
}
