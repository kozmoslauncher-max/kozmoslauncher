# Kozmos Cekirdek

Bu kaynak agaci, VODKA'nin (skuza ve katkida bulunanlar, https://github.com/skuza-oss/vodka)
Kozmos tarafindan degistirilmis halidir. Lisans: GPL-3.0-or-later (LICENSE).
Kozmos kurulumundaki vodka\vodka.exe bu kaynaktan derlenir.

## Degisiklikler (2026-12-30, surum 1.1.4-kozmos1)

- VODKA Continued v1.1.4 tabani uzerine tum Kozmos yamalari tasindi (Legacy olusturucu varsayilan,
  184 guncel `shader-replace` dosyasi, 8 dilde F10 arayuz ve Kiril/CJK yedek yazi tipi).
- F9/F10 surum gostergesi `KOZMOS_SURUM` ortam degiskenini okuyacak sekilde guncellendi
  (`KOZMOS  v1.2.0` / `Kozmos v1.2.0 • VODKA 1.1.4`).
- `VODKA_PLAY_ONLINE=1` ve `start-mode.txt = free` ile FasterMP / Kozmos TR RP otomatik baglanti
  akisi `launch-vodka.ps1` ve `kozmos-baslat.sh` betiklerine eklendi.
- Dusuk giris gecikmesi ve sinematik pop-in azaltma (MFG carpanlarina dokunulmadan):
  `2 ms` / 500 Hz yoklama, `LARP_MOUSE_RAW_BATCH=1`, `LARP_DSTORAGE_TOPOLOGY_V2=1`,
  `LARP_DSTORAGE_STARVATION_GUARD=1`, yukseltilmis `stream_budget` tabanlari, 10+ izlek / 16 GB+ RAM
  sistemlerde `LARP_DSTORAGE_WORKERS=4` ve `>=10 GB` VRAM'de iyilestirilmis golge varsayilanlari.

## Degisiklikler (2026-12-16, surum 0.7.6-kozmos3)

- crates/larp-gpu/src/overlay/kozmos_splash.rs + larp-hle gameinput.rs:
  Acilis splash'i 3 durumlu durumsal makineye (WAITING / SHOWING / DISMISSED) alindi:
  erken 1..=2 draw/kare siyah acilis ekranini atlayip yalnizca `#20202C` HESAP SECICI
  ekraninda (`6..=24` draws/frame, 11 draws/frame) belirir; tiklama/Space/Enter/3B sahneye
  geciste kalici olarak kapanir.

## Degisiklikler (2026-12-16, surum 0.7.6-kozmos2)

- crates/larp-gpu/src/overlay/kozmos_splash.rs + overlay.rs + host.rs + larp-hle gameinput.rs:
  `#20202C` acilis/hesap secici ekraninda gomulu retro CRT piksel KOZMOS logosu,
  animasyonlu tiklama imleci/halkasi ve `"EKRANA TIKLA  *  SPACE"` uyarisi eklendi;
  fare tiklamasi, Space, Enter, kol dugmesi veya dunya cizimine geciste otomatik kapanir.

## Degisiklikler (2026-12-16, surum 0.7.6-kozmos1)

- VODKA v0.7.6 tabani entegre edildi: hizli suruste doku akis takilmalarini azaltan iyilestirmeler,
  CPU hazirlama / kare zamanlama duzenlemeleri, canli HDR10 kalibrasyon ayarlari ve 4 sekmeli
  overlay menusu (`Picture`, `HDR & FX`, `Untested`, `Controls`) + performans uyari cubugu.
  Mevcut CPU VSH5/PSO shader onbellegi (%100 uyumlu) korunur.
- crates/larp-hle/src/modules/gameinput/mnk.rs: arac radyo/ek menusu icin sakin 4 yonlu
  fare navigasyonu (Yukari/Asagi 140 px, Saga/Sola 160 px esik, 45 ms tek darbe,
  230 ms soguma suresi, baskin eksen tetiklemesi ve tekerlek adimlari) eklendi.
- Onceki 0.7.5-kozmos1..0.7.5-kozmos4 yamalarinin tamami v0.7.6 uzerine tasindi:
  - settings/kozmos.rs + overlay/font.rs: F3/F10 overlay Turkcesi ve Turkce UTF-8 harfler
    (yeni `HDR & FX` sayfasi ve HDR ayarlari dahil).
  - overlay.rs: Kozmos Vice-Noir renk paleti (`OverlayPalette::KOZMOS`) varsayilan.
  - settings.rs: `KOZMOS_AYAR_TUSU` (F3 varsayilan), harici `settings.ini` degisikliklerini
    300 ms aralikla canli izleme (`SETTINGS_REV`), ve `kozmos.ini` cozunurluk kaydi.
  - modules/gameinput/mnk.rs & native_actions.rs: `WheelRecenter`, `WheelArrows`, ve
    radyo acikken fare tekerleginin silah degistirmemesi.
  - apps/larp/src/kozmos_olcum.rs: CPU thread kullanim telemetrisi (`play.log`).

## Derleme

derle.ps1 (ya da KozmosCekirdek-Derle.bat): Rust (rust-toolchain.toml'daki surum), Visual Studio
C++ araclari ve Windows SDK'daki dxc.exe gerekir. Komut:
  cargo build --release --locked -p larp --target x86_64-pc-windows-msvc
  (RUSTFLAGS=-C target-cpu=x86-64-v3, DXC=<dxc.exe>, fat LTO, tek codegen birimi)
