# KozmosUpdater

VODKA çalışma zamanını KeroKozmos kurulumunu bozmadan günceller.

| Komut | Ne yapar |
|---|---|
| `status` | Kurulu sürüm, kanal, son kontrol, Türkçe yama durumu |
| `check [--force]` | Yeni sürüm var mı (çıkış kodu 10 = var). Sonuç `kozmos\state\update-status.ini` |
| `update [--version X]` | İndir → SHA-256 doğrula → staging'e aç → TR yama → sadece upstream dosyaları değiştir |
| `update --version X --zip Z --sums S` | İnternetsiz kurulum (Setup paketi için) |
| `rollback` | Son güncellemeyi geri al |
| `patch-tr` | `vodka.exe` Türkçe yamasını garanti et (zaten yamalıysa dokunmaz) |
| `auto` | `updater.ini` politikasına göre kontrol + kurulum |

Güvenlik kuralları:
- Sadece `vodka\` ve `kozmos\` altına yazar; oyun klasörü ve `D:\KozmosDublaj` kapsam dışı.
- `kozmos\protected.txt` içindeki yollar (tuş dosyası, dlssg proxy, tr_yama, launch betiği…) asla yazılmaz.
- Değişen her dosyanın eski hali `kozmos\rollback\vodka-<eski>\` altına alınır; son 2 sürüm saklanır.
- Oyun / VODKA açıkken güncelleme yapmaz.
- Otomatik modda asla eski sürüme dönmez.

Kanallar: `latest` (her yeni VODKA sürümü, test için) ve `stable` (public repodaki `channel.ini` içinde onaylanan sürüm + sabit SHA-256).

Türkçe etiketler `kozmos\tr\vodka-ui-tr.tsv` dosyasından okunur (yoksa exe içindeki tablo). Algoritma `patch_vodka_tr.py` ile bayt bayt aynıdır (`tests/test_core.cpp`).
