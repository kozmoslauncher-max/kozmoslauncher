# KOZMOS — GTA VI PC Türkçe Dublaj, Başlatıcı ve Mod Paketi

> **English Summary:** Kozmos is a free, volunteer, student-led open-source Turkish localization, launcher, installer, mod suite, and Linux compatibility toolkit for the GTA VI PC compatibility port. In development (as shown in the live monitor video), **109 main story cinematics** are already dubbed in Turkish while ambient NPC lines and bug fixes are in progress. The current [latest release](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) (`KozmosSetup.exe` / `v1.0.4`) includes the **Prologue Turkish Dubbing Demo** (first 7 intro/prologue cinematics), full Turkish UI/subtitles, a much smaller **solid-compressed single-EXE installer**, Kozmos Launcher (with **weakest-link hardware bottleneck auto-profiling, live VRAM budget bar, strict AMD Radeon / NVIDIA RTX engine path separation, 16 GB RAM commit & Defender pre-launch repair, built-in one-click GitHub auto-updating**, and one-click mod toggles), **Kozmos Çekirdek (`0.7.7-kozmos2`)**, and built-in mods (`KozmosMenu` F10, upgraded **Kozmos Polis Modu** `T` with natural Turkish radio + civilian/patient dialogue, ambulance patient transport, MDT Right-Arrow flow, active combat backup, auto-station drop-off, and `0`/`9` 60% keyboard support, `KozmosSpotify`, `KozmosKeys`, `KozmosCoop`). **This repository contains ZERO copyrighted game files (`.rpf`, game executables, etc.).** All official releases can be verified against [`SHA256SUMS.txt`](SHA256SUMS.txt). **YouTube:** https://www.youtube.com/@kozmoslaunchers | **Discord:** https://discord.gg/xC7tJPDtSa

---

## Proje Hakkında

Kozmos, bir grup öğrenci tarafından tamamen gönüllü olarak geliştirilen ücretsiz ve açık kaynaklı bir Türkçe yerelleştirme, başlatıcı ve mod katmanı projesidir. Çalışma PlayStation sürümü için değil, doğrudan bilgisayar uyumluluk katmanı üzerinden geliştirilmektedir; amaç oyun resmî olarak PC'ye çıktığında da Türkçe dublaj altyapısının temiz ve hazır hâlde olmasıdır.

- **Geliştirme Durumu (Tam Sürüm):** Ana hikâyedeki **109 sinematik sahne** Türkçe dublajlı olarak tamamlanmıştır (canlı monitör videosunda görebilirsiniz); sokaktaki çevre NPC diyalogları ve mevcut ufak hataların giderilmesi aktif olarak sürmektedir.
- **Bu Sürümde Neler Var (`v1.0.4`):** Halka açık tek `.exe` kurulum (`KozmosSetup.exe`) ve tek tıkla güncelleme (`KozmosUpdate.zip`) paketlerinde **Prolog Türkçe Dublaj Demosu (ilk 7 açılış/prolog sinematik sahnesi)**, tam Türkçe arayüz/altyazılar, **katmanlı Solid LZMA2 sıkıştırmalı daha hafif tek `.exe` kurulum**, **"En Zayıf Halka (Darboğaz)" donanım otomatik profili + 16 GB RAM Commit taşması koruması**, **başlatma öncesi tek tıkla 24–32 GB SSD Sanal Bellek & Windows Defender dışlama onarımı**, **Akıcılık / Otomatik / Kalite basit profil seçimi & Canlı VRAM Bütçe Çubuğu**, **AMD Radeon ve NVIDIA RTX için tamamen ayrı motor yolları** (AMD Güvenli Başlangıç, XeFG, RDNA cam/doku korumaları), **Kozmos Çekirdek (`0.7.7-kozmos2`)**, F10 menüsü (`V` ile FPS geçişi) ve kapsamlı şekilde yenilenen **Kozmos Polis Modu (`T`)** yer alır. Videodaki 109 sahnelik tam dublaj paketi ve yeni ekstra modlar, güncellemeyle doğrudan Launcher içinden ücretsiz indirilebilecektir.
- **Canlı Oynanış Kanıtı (Kamera ile Monitör Kaydı):** https://www.youtube.com/watch?v=N_wPW6cdJAY&t=155s
- **YouTube Kanalımız:** https://www.youtube.com/@kozmoslaunchers
- **Discord Sunucumuz (Duyuru, Geri Bildirim & Destek):** https://discord.gg/xC7tJPDtSa

### Dahili Modlar ve Gelecek Ekstra Modlar
- **KozmosMenu (`F10`):** Vice City pembe/camgöbeği temalı Türkçe oyun içi menü (araç çağırma, Türkçe boya adları, emniyet kemeri, kapı kilidi, motoru açık bırakma, `V` tuşuyla 1. şahıs kamera, görsel ve dünya ayarları).
- **Kozmos Polis Modu (`T`):** İstasyon garajı araç çağırma, sağ ok tuşuyla (`→`) MDT sekme ilerletme, `0` / `9` ile %60 klavye uyumlu hız radarı/saha eylemleri, şüphelilerin karakola otomatik teslimi, aktif çatışmaya giren destek ekipleri, yaralıları sedye/ambulansla alıp götüren sağlık ekibi ve 524 kliplik doğal Türkçe telsiz + yüz yüze sivil/hasta seslendirmesi.
- **Mevcut Sürüm Doğrulaması & İlerleme Çubuğu:** Launcher içinden tek tıkla güncelleme başlatıldığında hem üst rozette hem güncelleme ekranında canlı indirme/kurulum ilerleme çubuğu gösterilir ve eski çakışan dosyalar kayıtları koruyarak otomatik temizlenir.
- **Kozmos Müzik (`KozmosSpotify`):** Oyun içi özel müzik ve radyo oynatıcı arayüzü (`Home`).
- **KozmosKeys & KozmosCoop:** Gelişmiş Türkçe tuş profilleri ve deneysel eşli oturum (Co-op) eklentisi.
- **Launcher Mod Yöneticisi:** Yüklü tüm modları Kozmos Launcher içinden tek tıkla açıp kapatabilme desteği.
- **Tek Tıkla Otomatik Güncelleme:** Yeni bir sürüm çıktığında Launcher açılışta bildirir; `AYARLAR -> GÜNCELLEME` sekmesinden SHA-256 doğrulamalı olarak tek tıkla kurulur.
- **Ekstra Modlar Yolda:** Topluluktan gelen isteklere göre yeni araç, oynanış, arayüz ve yaşam kalitesi (QoL) ekstra modları sonraki güncellemelerle **ücretsiz** olarak eklenmeye devam edecektir.

### Hızlı Kurulum (Windows)
1. [Son Sürüm (Releases)](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) sayfasından `KozmosSetup.exe` dosyasını indirin (Linux için `kozmos-linux-v1.tar.gz`).
2. `KozmosSetup.exe`'yi çalıştırıp mevcut oyun klasörünüzü seçin; sihirbaz **Kozmos Launcher, Türkçe arayüz/altyazı, modlar ve Prolog Türkçe Dublaj Demosu**nu otomatik kurar.
3. Kurulum tamamlandıktan sonra **Kozmos Launcher** üzerinden oyunu başlatabilirsiniz (`F10`: Kozmos Menü, `F3`: Grafik/Çekirdek Ayarları). Sonraki tüm güncellemeleri Launcher içinden tek tıkla alabilirsiniz.

> [!IMPORTANT]
> **Telif ve Şeffaflık Bildirimi:** Bu depo ve resmî kurulum paketleri **hiçbir şekilde telifli oyun dosyası (`.rpf`, `game_scarlett_master.exe` vb.) içermez ve dağıtmaz.** Yalnızca açık kaynak kodlu başlatıcı, uyumluluk katmanı yamaları, mod araçları ve Türkçe arayüz bileşenlerini barındırır.

---

## Depo Yapısı ve Açık Kaynak Atıfları

| Klasör | Bileşen | Lisans / Köken ve Katkı |
|---|---|---|
| `core/` | **Kozmos Çekirdek** (`0.7.7-kozmos2`) | [VODKA v0.7.7](https://github.com/skuza-oss/vodka) (**GPL-3.0-or-later**) çatalı. Kozmos tarafından Türkçe F3/F10 arayüzü, Vice-Noir renk paleti, CRT açılış ekranı, sakin 4 yönlü fare/radyo navigasyonu, canlı `settings.ini` izleme ve CPU ölçüm günlüğü eklenmiştir. Detaylar: [`core/KOZMOS-DEGISIKLIKLER.md`](core/KOZMOS-DEGISIKLIKLER.md). |
| `mods/KozmosMenu/` | **KozmosMenu** (F10 Oyun İçi Menü) | [Kerosene `0.12.0-alpha`](https://github.com/ACDevkit/Kerosene) (**MIT**) + Kozmos yaması (`kozmos-0.12.0.patch`, `src/kozmos.cpp` ve `data/ui/`): Türkçe menü, boya adları, ekstra araç/oyuncu özellikleri ve yenilenmiş F10 arayüzü. |
| `launcher/` | **Kozmos Başlatıcı** (`Kozmos.exe`) | Kozmos Ekibi tarafından geliştirilen Türkçe başlatıcı, mod yöneticisi, grafik/tuş profili editörü, kayıt yönetimi ve tanılama aracı. (`miniz` — MIT) |
| `setup/` | **Kozmos Kurulum Sihirbazı** (`KozmosSetup.exe`) | Kozmos Ekibi tarafından geliştirilen kurulum sihirbazı. (`miniz` — MIT) |
| `updater/` | **Kozmos Güncelleyici** (`KozmosUpdater.exe`) | Kozmos Ekibi tarafından geliştirilen sürüm güncelleyici. (`miniz` — MIT) |
| `linux/` | **Linux / CachyOS / Arch Desteği** | `kozmos-kur.sh` ve `kozmos-baslat.sh` betikleri ile Wine/Proton/MangoHud/GameMode kurulum ve başlatma desteği. |
| `mods/KozmosSpotify/` | **Kozmos Müzik Modu** | Kozmos Ekibi tarafından geliştirilen oyun içi radyo/müzik arayüzü ve ses motoru. |
| `mods/KozmosKeys/` | **Kozmos Tuş Katmanı** | Kozmos Ekibi tarafından geliştirilen Türkçe tuş/kısayol desteği. |
| `mods/KozmosCoop/` | **Kozmos Co-op Modu** | Kozmos Ekibi tarafından geliştirilen deneysel eşli oturum eklentisi. |
| `mods/KozmosRpfMods/` | **Kozmos RPF Mod Yükleyici** | Kozmos Ekibi tarafından geliştirilen bellek/RPF yama köprüsü. (`MinHook` — BSD-2-Clause) |
| `mods/` (**Kozmos Polis Modu**) | **Kozmos Polis Modu** (`Florinida FR.dll`) | Florinida FR tabanlı Türkçe polis devriye, MDT tablet, ambulans/destek ve 524 kliplik Türkçe telsiz/diyalog paketi. |

---

## İkili Paket Doğrulama (Releases)

Hazır kurulum dosyalarını (`KozmosSetup.exe`, `kozmos-linux-v1.tar.gz`) yalnızca bu deponun **Releases** bölümünden indirin ve kullanmadan önce sağlama toplamını [`SHA256SUMS.txt`](SHA256SUMS.txt) ile karşılaştırın:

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

### 1. Kozmos Çekirdek (`core/`)
- Gereksinimler: `core/rust-toolchain.toml` içindeki Rust sürümü, Visual Studio C++ Masaüstü araçları ve Windows SDK (`dxc.exe`).
- `core/derle.ps1` veya `core/KozmosCekirdek-Derle.bat` çalıştırılarak `vodka.exe` derlenebilir (`cargo build --release --locked -p larp --target x86_64-pc-windows-msvc`).

### 2. Başlatıcı, Kurulum ve Güncelleyici (`launcher/`, `setup/`, `updater/`)
- Windows üzerinde **MSVC** (`x64 Native Tools Command Prompt`) ile ilgili klasördeki `build.bat` dosyasını çalıştırın.
- Alternatif olarak Linux/WSL üzerinde `mingw-w64` ile `build-mingw.sh` betiklerini kullanabilirsiniz (`setup/` detayları için [`setup/BUILD.txt`](setup/BUILD.txt)).

### 3. Oyun İçi Modlar (`mods/`)
- `mods/KozmosMenu/build.bat` — `KozmosMenu.asi` (`Kerosene.asi`) derlemesi (Visual Studio 2022 C++ araçları).
- `mods/KozmosSpotify/build.bat` veya `build-mingw.sh` — `KozmosSpotify.asi` derlemesi.
- `mods/KozmosRpfMods/build.bat` — `KozmosRpfMods.dll` derlemesi.

### 4. Linux Kurulumu (`linux/`)
- Ayrıntılı adımlar için [`linux/KOZMOS-LINUX-OKU.txt`](linux/KOZMOS-LINUX-OKU.txt) dosyasını inceleyin (`kozmos-kur.sh` ve `kozmos-baslat.sh`).

---

## Lisans

Bu projenin ana çekirdeği **GPL-3.0-or-later** lisanslı [VODKA](https://github.com/skuza-oss/vodka) çatalı üzerine kurulu olduğundan deponun ana lisansı **GNU GPL v3**'tür ([`LICENSE`](LICENSE)). `mods/KozmosMenu/` bileşeni Kerosene (**MIT**), `miniz` (**MIT**) ve `MinHook` (**BSD-2-Clause**) kendi lisans şartlarını korur.
