# KOZMOS — GTA VI PC Türkçe Arayüz, Başlatıcı ve Mod Paketi

> **English Summary:** Kozmos is a free, open-source Turkish localization, launcher, installer, mod suite, and Linux compatibility toolkit for the GTA VI PC compatibility port. The current [latest release](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) (`v1.1.5`) runs **Kozmos Çekirdek `0.9.2-kozmos2` (VODKA v0.9.2 base)** with **full parity in-game `F10` & Launcher Controls/Keybindings**, **in-memory `.zip` Windows installer (no `tar.exe` dependency)**, **fixed optional Police Mod `T` key / pause-menu guard**, **backward-compatible one-click `KozmosUpdate.zip` for all previous launchers**, **184 updated `shader-replace` files**, native **`2X` Frame Generation + `VRS off`**, and **full 8-language localization**. **This repository contains zero copyrighted game files (`.rpf`, game executables, etc.).** Verify downloads against [`SHA256SUMS.txt`](SHA256SUMS.txt). **YouTube:** https://www.youtube.com/@kozmoslaunchers | **Discord:** https://discord.gg/xC7tJPDtSa

---

## Proje Hakkında

Kozmos, ücretsiz ve açık kaynaklı bir Türkçe yerelleştirme, başlatıcı ve mod paketi projesi. Doğrudan bilgisayar uyumluluk katmanı üzerinde geliştiriliyor; amaç oyun resmî olarak PC'ye çıktığında da başlatıcı, çeviri ve mod tarafının hazır hâlde olması.

- **Güncel Sürüm (`v1.1.5`):** `F10` oyun içi ayarlar menüsü ve Launcher `KONTROLLER` sekmesi tamamen eşitlendi: hazır tuş düzeni profilleri (`Kozmos Özel`, `GTA V Klasik`, `Varsayılan`), tek tıkla eksik/bozuk tuş düzeltme, 2. tuş ekleme, fare tekeri ve `Delete` ile temizleme, tüm etkinleştirme/hassasiyet/sürüş/uçuş ayarları ile oyundaki tüm tuşlar ve Kozmos kısayolları (8 dilde) tek yerde toplandı. Ayrıca `KozmosSetup.exe` artık `tar.exe` gerektirmeden gömülü `.zip` arşivini bellekten açıyor (Windows 10/11 uyumlu), Polis Modu'nun kapalıyken veya `ESC` / oyun menüleri / `F10` / `F4` / `F3` / `F2` / `Home` açıkken `T` tuşuyla telsiz açması düzeltildi ve `KozmosUpdate.zip` eski Launcher sürümlerinden (`v1.0.1`+) tek tıkla güncellenecek şekilde düzenlendi. Önceki sürümlerdeki `184` güncel `shader-replace` dosyası, `2X` kare oluşturma / teker kayma düzeltmesi ve 8 dilde tam `F10` arayüzü aynen devam ediyor.
- **Canlı Oynanış Kaydı:** https://www.youtube.com/watch?v=N_wPW6cdJAY&t=155s
- **YouTube:** https://www.youtube.com/@kozmoslaunchers
- **Discord (duyuru, geri bildirim ve destek):** https://discord.gg/xC7tJPDtSa

---

## Planlananlar

1. **Online & TR Roleplay:** Hikâyeden bağımsız çok oyunculu sunucu desteği için [FasterMP](https://github.com/traidy2222/FasterMP) entegrasyonu ve kendi Türkçe Roleplay sunucumuz üzerine çalışmalar sürüyor.
2. **Türkçe Dublaj:** Ana hikâyenin Türkçe dublaj ve ses/senkron çalışmaları arka planda devam ediyor; hazır oldukça güncellemelerle paylaşılacak.
3. **Sürekli İyileştirmeler:** Yeni topluluk modları, Linux/AMD/NVIDIA performans ayarları ve arayüz düzeltmeleri.

---

### Dahili Modlar
- **KozmosMenu (`F4`):** Koyu cam temalı Türkçe oyun içi menü (`V` ile 1. şahıs kamera, Türkçe boya adları, emniyet kemeri, kapı kilidi, motoru açık bırakma ve araç/dünya ayarları).
- **Kozmos Mod Yöneticisi (`F3`):** Oyun içinden çıkmadan modları canlı açıp kapatma (`KozmosKeys.asi`).
- **Kozmos Co-op Beta (`F2`):** Deneysel eşli oturum eklentisi (`KozmosCoop.asi`).
- **Kozmos Polis Modu (`T` / `Y` — İsteğe Bağlı):** Varsayılan kapalı gelir, `F3` panelinden ya da Launcher'dan açılır. Açıldığında devriye, trafik çevirme, MDT tablet, Türkçe telsiz anonsları, Taksi & Polis aracı ve `VIbrantFR` çakar eklentisi devreye girer; kapalıyken boşta yük oluşturmaz.
- **Kozmos Müzik (`KozmosSpotify`):** Oyun içi müzik oynatıcı (`Home`).
- **Kozmos RPF Mod Köprüsü (`KozmosRpfMods`):** Araç modlarını profil anahtarlarıyla (`full` / `police_only` / `stock`) yönetir.
- **Otomatik Güncelleme:** Yeni sürüm çıktığında Launcher açılışta haber verir; `AYARLAR -> GÜNCELLEME` sekmesinden SHA-256 doğrulamalı kurulur.

### Hızlı Kurulum (Windows & Linux)
1. [Releases](https://github.com/kozmoslauncher-max/kozmoslauncher/releases/latest) sayfasından `KozmosSetup.exe` dosyasını indirin (Linux için `kozmos-linux-v1.tar.gz`).
2. `KozmosSetup.exe`'yi çalıştırıp oyun klasörünüzü seçin. Mevcut sürüm varsa ayarlarınız ve kayıtlarınız korunarak güncellenir.
3. Önceki sürümlerden Launcher içinden `KozmosUpdate.zip` ile de güncelleyebilirsiniz. Kısayollar: `F4` Kozmos Menü, `F3` Mod Yöneticisi, `F2` Co-op Beta, `F10` Ayarlar, `T`/`Y` Polis Modu (açıksa).

> [!IMPORTANT]
> Bu depo ve yayınlanan kurulum paketleri hiçbir telifli oyun dosyası (`.rpf`, `game_scarlett_master.exe` vb.) içermez ve dağıtmaz.

---

## Depo Yapısı ve Atıflar

| Klasör | Bileşen | Lisans / Köken |
|---|---|---|
| `core/` | **Kozmos Çekirdek** (`0.9.2-kozmos2`) | [VODKA v0.9.2](https://github.com/skuza-oss/vodka) (**GPL-3.0**) çatalı. 8 dilde `F10` arayüzü ve açıklamalar, gelişmiş `F10` Kontroller / Tuş Atamaları, `184` güncel `shader-replace` dosyası, akıllı RAM/VRAM korumaları ve `launch-vodka.ps1` iyileştirmeleri. |
| `mods/KozmosMenu/` | **KozmosMenu** (`F4`) | [Kerosene `0.12.0-alpha`](https://github.com/ACDevkit/Kerosene) (**MIT**) + Kozmos yaması. |
| `launcher/` | **Kozmos Launcher** (`Kozmos.exe`) | 8 dilde başlatıcı, donanım simülasyonu, mod yöneticisi, kayıt yedekleme ve tanılama (`miniz` — MIT). |
| `setup/` | **Kozmos Kurulum** (`KozmosSetup.exe`) | Tek dosya kurulum sihirbazı (`miniz` — MIT). |
| `updater/` | **Kozmos Güncelleyici** (`KozmosUpdater.exe`) | SHA-256 doğrulamalı güncelleyici (`miniz` — MIT). |
| `linux/` | **Linux Desteği** | `kozmos-kur.sh` (`v1.1.5` / `0.9.2-kozmos2`) ve `kozmos-baslat.sh`. |
| `mods/KozmosSpotify/` | **Kozmos Müzik** | Oyun içi radyo/müzik arayüzü. |
| `mods/KozmosKeys/` | **Kozmos Mod Yöneticisi** | `F3` canlı mod anahtarı paneli, sinyal (`1/2/3`) ve `V` kamera köprüsü. |
| `mods/KozmosCoop/` | **Kozmos Co-op Beta** | Deneysel eşli oturum eklentisi (`F2`). |
| `mods/KozmosRpfMods/` | **Kozmos RPF Mod Yükleyici** | Profil tabanlı RPF yama köprüsü (`MinHook` — BSD-2-Clause). |

*Teşekkür ve atıflar:* **VIbrant FR**, **Homestead (Seven)**, **ViceHook (MIT)**, **SDL3 (zlib)**, **MFG Unlocker**.

---

## Doğrulama

İkili paketleri yalnızca **Releases** sayfasından indirin ve [`SHA256SUMS.txt`](SHA256SUMS.txt) ile doğrulayın:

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

- `core/`: `core/rust-toolchain.toml`, Visual Studio C++ araçları ve Windows SDK (`dxc.exe`) ile `core/derle.ps1` veya `core/KozmosCekirdek-Derle.bat`.
- `launcher/`, `setup/`, `updater/`: MSVC x64 ile ilgili klasördeki `build.bat`.
- `mods/`: `mods/KozmosMenu/build.bat`, `mods/KozmosSpotify/build.bat`, `mods/KozmosRpfMods/build.bat`.
- `linux/`: [`linux/KOZMOS-LINUX-OKU.txt`](linux/KOZMOS-LINUX-OKU.txt) rehberi.

---

## Lisans

Ana çekirdek **GPL-3.0** lisanslı [VODKA](https://github.com/skuza-oss/vodka) çatalı olduğu için deponun ana lisansı **GNU GPL v3**'tür ([`LICENSE`](LICENSE)). `mods/KozmosMenu/` (**MIT**), `miniz` (**MIT**), `ViceHook` (**MIT**), `SDL3` (**zlib**) ve `MinHook` (**BSD-2-Clause**) kendi lisanslarını korur.
