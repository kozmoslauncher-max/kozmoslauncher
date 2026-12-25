# KOZMOS — GTA VI PC Türkçe Dublaj, Başlatıcı ve Mod Paketi

> **English Summary:** Kozmos is a free, volunteer, student-led open-source Turkish localization, launcher, installer, mod suite, and Linux compatibility toolkit for the GTA VI PC compatibility port. In development, full Turkish dubbing of all main story cinematics is actively underway (**109+ main story cinematics** recorded/processed with ongoing dialogue & polish). The current [latest release](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) (`KozmosSetup.exe` / `v1.1.3`) runs **Kozmos Çekirdek `0.9.2-kozmos1` (VODKA v0.9.2 base)** with **184 updated `shader-replace` files**, **native `2X` Frame Generation + `VRS off`** to eliminate spinning-wheel and car-side warping/smearing, and makes **Kozmos Polis Modu (`T`) optional and OFF by default** (live toggle via `F3` with zero idle overhead; Taxi & Police cars also turn off when Polis Modu is off), alongside the redesigned **Kozmos Launcher** (`120 Hz` hardware & frame-time simulation, live accent colors, quick-toggles), **unified custom HUD visuals** (`F2`, `F3`, `F4`, startup card), two-sided **Vehicle Mod profile switching**, **FasterMP client integration**, and updated Linux support. **This repository contains ZERO copyrighted game files (`.rpf`, game executables, etc.).** Verify official binaries against [`SHA256SUMS.txt`](SHA256SUMS.txt). **YouTube:** https://www.youtube.com/@kozmoslaunchers | **Discord:** https://discord.gg/xC7tJPDtSa

---

## Proje Hakkında

Kozmos, bir grup öğrenci tarafından tamamen gönüllü olarak geliştirilen ücretsiz ve açık kaynaklı bir Türkçe yerelleştirme, başlatıcı ve mod katmanı projesidir. Çalışma doğrudan bilgisayar uyumluluk katmanı üzerinden geliştirilmektedir; amaç oyun resmî olarak PC'ye çıktığında da Türkçe dublaj, başlatıcı ve mod altyapısının temiz ve hazır hâlde olmasıdır.

- **Tam Türkçe Sinematik Dublaj Durumu:** Oyunun **tüm ana hikâye sinematikleri** Türkçe dublajlı olarak hazırlanmaya devam ediyor. Şu ana kadar **109 ana hikâye sinematik sahnesi** tamamlandı; kalan sinematikler, çevre NPC diyalogları ve ses/senkron düzeltmeleri aktif olarak sürüyor. Halka açık `v1.1.3` paketinde **Prolog Türkçe Dublaj Demosu (ilk 7 açılış/prolog sinematik sahnesi)** yer alır; yeni dublaj paketi bu sürüme dahil edilmemiştir.
- **Bu Sürüm (`v1.1.3`):** **Kozmos Polis Modu (`T`)** artık isteğe bağlı ve **varsayılan olarak kapalı** gelir (`F3` panelinden oyun içinde canlı açılabilir; kapalıyken boşta sıfır yük harcar ve Taksi & Polis aracı da kapanır). Ayrıca dönen tekerleklerde ve araç yan yüzeylerindeki mini kayma/bozulmayı önlemek için temiz yerel **`2X` Kare Oluşturma**, `VRS` kapalı ve `>= 12 GB` VRAM kartlarda `vehicle_hd_count = 8` ayarı getirildi (`184` güncel `shader-replace` dosyası ve `VODKA v0.9.2` tabanlı `0.9.2-kozmos1` çekirdek korunur).
- **Canlı Oynanış Kanıtı (Kamera ile Monitör Kaydı):** https://www.youtube.com/watch?v=N_wPW6cdJAY&t=155s
- **YouTube Kanalımız:** https://www.youtube.com/@kozmoslaunchers
- **Discord Sunucumuz (Duyuru, Geri Bildirim & Destek):** https://discord.gg/xC7tJPDtSa

---

## Sonraki Güncellemelerde Neler Bekliyor? (Yol Haritası)

1. **Online & TR Roleplay (FasterMP / SixM Entegrasyonu & Özel Sunucu):**
   - Hikâyeden tamamen bağımsız, **FiveM tarzı** özel sunucu desteği (yakınlık sesli sohbet, telsiz, senkronize trafik/yaya, Luau script motoru) için [FasterMP](https://github.com/traidy2222/FasterMP) altyapısının `Kozmos Launcher` içine tek tıkla kurulum/yönetim desteğiyle eklenmesi planlanıyor.
   - Bunun üzerine **Kozmos TR Roleplay / Freeroam** sunucusu: ev ve mobilya/garaj sistemi, evcil hayvan/tasma sistemi, Türk polis ve taksi meslekleri, ekonomi ve kalıcı karakter ilerlemesi.
2. **Tam Türkçe Sinematik Dublaj Paketi:**
   - Ana hikâyedeki **tüm sinematik sahnelerin** Türkçe dublajla tamamlanıp Launcher içinden ücretsiz indirilebilir paket hâlinde yayınlanması.
   - Çevre NPC diyalogları, doğal tonlama/senkron iyileştirmeleri ve topluluk geri bildirimleriyle güncellenen ses bankası.
3. **Sürekli İyileştirmeler:**
   - Yeni topluluk araç/oynanış modları, Linux/AMD/NVIDIA performans optimizasyonları ve Launcher kalite dokunuşları.

---

### Dahili Modlar
- **KozmosMenu (`F4`):** Sadeleştirilmiş koyu cam temalı Türkçe oyun içi menü (`V` tuşuyla 1. şahıs kamera, Türkçe boya adları, emniyet kemeri, kapı kilidi, motoru açık bırakma, araç ve dünya ayarları) ve yeni **sol üst `F4 / F3 / F2 / F10` başlangıç HUD kartı**.
- **Kozmos Mod Yöneticisi (`F3`):** Oyun içinden çıkmadan modları ve sivil araç paketi profilini yönetme (`KozmosKeys.asi` — özel koyu obsidyen temalı panel).
- **Kozmos Co-op Beta (`F2`):** Deneysel eşli oturum eklentisi (`KozmosCoop.asi`).
- **Kozmos Polis Modu (`T` / `Y`):** İstasyon garajı, **tümü %100 Türkçe telsiz anonsları ve tepkileri** (524 kliplik doğal Türkçe telsiz + sivil/hasta seslendirmesi; İngilizce telsiz ve ceza ekranı kalıntıları temizlendi), gerçekçi şüpheli/kaçış/tackle-kelepçe durum makinesi (`SuspectContext`), banket vektörlü trafik çevirmesi, trafik kilitlemeyen güvenlik koridoru (`SafetyCorridor`), tek tıkla karşıdan karşıya otomatik duba barikatı (`ClosureZone`), **"Buraya Çek / Beni Takip Et"** yönlendirme, bireysel ekip aracıyla tutuklu sevk (`LoadedCruiser`), 64-bit MDT delil/mahkeme zinciri ve `0` / `9` %60 klavye desteği.
- **Kozmos Müzik (`KozmosSpotify`):** Oyun içi özel müzik ve radyo oynatıcı arayüzü (`Home`).
- **Kozmos RPF Mod Köprüsü (`KozmosRpfMods`):** Araç modlarını iki taraflı (`full` / `police_only` / `stock`) profil anahtarlarıyla yöneten hafif katman.
- **Tek Tıkla Otomatik Güncelleme:** Yeni sürüm çıktığında Launcher açılışta bildirir; `AYARLAR -> GÜNCELLEME` sekmesinden SHA-256 doğrulamalı olarak kurulur.

### Hızlı Kurulum (Windows & Linux)
1. [Son Sürüm (Releases)](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) sayfasından `KozmosSetup.exe` dosyasını indirin (Linux için `kozmos-linux-v1.tar.gz`).
2. `KozmosSetup.exe`'yi çalıştırıp mevcut oyun klasörünüzü seçin; sihirbaz **Kozmos Launcher, Türkçe arayüz/altyazı, modlar ve Prolog Türkçe Dublaj Demosu**nu otomatik kurar.
3. `v1.0.4` kullanıcıları Launcher içinden `KozmosUpdate.zip` ile tek tıkla güncellenebilir (`F4`: Kozmos Menü, `F3`: Mod Yöneticisi, `F2`: Co-op Beta, `T`: Polis Telsizi, `Y`: MDT Tablet).

> [!IMPORTANT]
> **Telif ve Şeffaflık Bildirimi:** Bu depo ve resmî kurulum paketleri **hiçbir şekilde telifli oyun dosyası (`.rpf`, `game_scarlett_master.exe` vb.) içermez ve dağıtmaz.** Yalnızca açık kaynak kodlu başlatıcı, uyumluluk katmanı yamaları, mod araçları ve Türkçe arayüz bileşenlerini barındırır.

---

## Depo Yapısı ve Açık Kaynak Atıfları

| Klasör | Bileşen | Lisans / Köken ve Katkı |
|---|---|---|
| `core/` | **Kozmos Çekirdek** (`0.9.2-kozmos1`) | [VODKA v0.9.2](https://github.com/skuza-oss/vodka) (**GPL-3.0**) çatalı. Kozmos tarafından Türkçe arayüz, donanım/kare süresi simülasyonu entegrasyonu, `184` güncel `shader-replace` dosyası (yol, ışık, gölge ve shader düzeltmeleri), akıllı RAM/VRAM korumaları, canlı `settings.ini` izleme ve `launch-vodka.ps1` iyileştirmeleri eklenmiştir. |
| `mods/KozmosMenu/` | **KozmosMenu** (`F4` Oyun İçi Menü) | [Kerosene `0.12.0-alpha`](https://github.com/ACDevkit/Kerosene) (**MIT**) + Kozmos yaması (`src/kozmos.cpp` ve `data/ui/`): Türkçe menü, boya adları, ekstra araç/oyuncu özellikleri ve koyu obsidyen / şampanya-altın temalı `F4 / F3 / F2 / F10` başlangıç HUD kartı. |
| `launcher/` | **Kozmos Başlatıcı** (`Kozmos.exe`) | Kozmos Ekibi tarafından geliştirilen Türkçe başlatıcı, 120 Hz donanım simülatörü, vurgu rengi/hızlı anahtar arayüzü, mod yöneticisi, kayıt yönetimi ve tanılama aracı. (`miniz` — MIT) |
| `setup/` | **Kozmos Kurulum Sihirbazı** (`KozmosSetup.exe`) | Kozmos Ekibi tarafından geliştirilen tek `.exe` kurulum sihirbazı. (`miniz` — MIT) |
| `updater/` | **Kozmos Güncelleyici** (`KozmosUpdater.exe`) | Kozmos Ekibi tarafından geliştirilen SHA-256 doğrulamalı güncelleyici. (`miniz` — MIT) |
| `linux/` | **Linux / CachyOS / Arch Desteği** | `kozmos-kur.sh` (`v1.1.3` / `0.9.2-kozmos1`) ve `kozmos-baslat.sh` (`--online`, `--fps`, varsayılan `2X` FG, VRS kapalı, opsiyonel Polis Modu). |
| `mods/KozmosSpotify/` | **Kozmos Müzik Modu** | Kozmos Ekibi tarafından geliştirilen oyun içi radyo/müzik arayüzü ve ses motoru. |
| `mods/KozmosKeys/` | **Kozmos Mod Yöneticisi & Tuş Katmanı** | Kozmos Ekibi tarafından geliştirilen `F3` canlı mod anahtarı paneli, sinyal (`1/2/3`) ve `V` kamera köprüsü. |
| `mods/KozmosCoop/` | **Kozmos Co-op Beta** | Kozmos Ekibi tarafından geliştirilen deneysel eşli oturum eklentisi (`F2`). |
| `mods/KozmosRpfMods/` | **Kozmos RPF Mod Yükleyici** | Kozmos Ekibi tarafından geliştirilen profil tabanlı RPF yama köprüsü. (`MinHook` — BSD-2-Clause) |
| `mods/` (**Kozmos Polis Modu**) | **Kozmos Polis Modu** (`Florinida FR.dll`) | Florinida FR tabanlı Türkçe polis devriye, MDT tablet, ambulans/destek ve 524 kliplik Türkçe telsiz/diyalog paketi. |

*Ayrıca teşekkür ve atıf:* **VIbrant FR**, **Homestead (Seven)**, **ViceHook (MIT)**, **SDL3 (zlib)**, **MFG Unlocker**.

---

## İkili Paket Doğrulama (Releases)

Hazır kurulum dosyalarını (`KozmosSetup.exe`, `KozmosUpdate.zip`, `kozmos-linux-v1.tar.gz`) yalnızca bu deponun **Releases** bölümünden indirin ve kullanmadan önce sağlama toplamını [`SHA256SUMS.txt`](SHA256SUMS.txt) ile karşılaştırın:

```powershell
# Windows (PowerShell)
Get-FileHash KozmosSetup.exe -Algorithm SHA256
```

```bash
# Linux
sha256sum -c SHA256SUMS.txt
```

---

## Kaynaktan Derleme

- **Kozmos Çekirdek (`core/`):** `core/rust-toolchain.toml`, Visual Studio C++ araçları ve Windows SDK (`dxc.exe`) ile `core/derle.ps1` veya `core/KozmosCekirdek-Derle.bat`.
- **Başlatıcı, Kurulum ve Güncelleyici (`launcher/`, `setup/`, `updater/`):** MSVC x64 ile ilgili klasördeki `build.bat`.
- **Oyun İçi Modlar (`mods/`):** `mods/KozmosMenu/build.bat`, `mods/KozmosSpotify/build.bat`, `mods/KozmosRpfMods/build.bat`.
- **Linux (`linux/`):** [`linux/KOZMOS-LINUX-OKU.txt`](linux/KOZMOS-LINUX-OKU.txt) rehberine göre `kozmos-kur.sh` / `kozmos-baslat.sh`.

---

## Lisans

Bu projenin ana çekirdeği **GPL-3.0** lisanslı [VODKA](https://github.com/skuza-oss/vodka) çatalı üzerine kurulu olduğundan deponun ana lisansı **GNU GPL v3**'tür ([`LICENSE`](LICENSE)). `mods/KozmosMenu/` (**MIT**), `miniz` (**MIT**), `ViceHook` (**MIT**), `SDL3` (**zlib**) ve `MinHook` (**BSD-2-Clause**) kendi lisans şartlarını korur.
