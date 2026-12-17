// Kozmos Cekirdek: Kozmos tarafindan eklendi, 2026-12-16 (bkz. KOZMOS-DEGISIKLIKLER.md).
//! Kozmos Cekirdek: Kozmos Ayarlar menusunun Turkcesi (Kozmos degisikligi, GPL-3.0-or-later).
//! Dil, baslatma betiginin verdigi KOZMOS_DIL ortam degiskeninden okunur (kozmos.ini [genel] dil=).
//! "tr" ile basliyorsa bu tablodaki metin gosterilir; aksi halde Ingilizce kalir.

use std::collections::HashMap;
use std::sync::OnceLock;

static TR: &[(&str, &str)] = &[
    ("Settings", "Ayarlar"),
    ("Picture", "Grafik"),
    ("HDR & FX", "HDR & Efekt"),
    ("Untested", "Gelişmiş"),
    ("Controls", "Tuşlar"),
    ("HDR peak brightness", "HDR maksimum parlaklık"),
    ("HDR black level", "HDR siyah seviyesi"),
    ("HDR brightness", "HDR parlaklık"),
    ("HDR paper white", "HDR arayüz beyazı"),
    ("Performance overlay size", "Performans panel boyutu"),
    ("Performance alerts", "Performans uyarıları"),
    ("Rain fix", "Yağmur düzeltmesi"),
    ("Reset controls to defaults", "Kontrolleri sıfırla"),
    ("Resolution", "Çözünürlük"),
    ("Window mode", "Pencere modu"),
    ("Frame-rate cap", "FPS sınırı"),
    ("Upscaler", "Ölçekleyici"),
    ("Upscaler mode", "Ölçekleyici modu"),
    ("Upscaler sharpening", "Keskinleştirme"),
    ("DLSS sharpener", "DLSS keskinliği"),
    ("Ray Reconstruction", "Işın Yeniden Oluşturma"),
    ("Frame generation", "Kare oluşturma"),
    ("Frame generator", "Kare üretici"),
    ("Reflex 2 Frame Warp (Experimental)", "Reflex 2 Kare Kaydırma (Deneme)"),
    ("Texture detail", "Doku detayı"),
    ("Depth of field", "Alan derinliği"),
    ("First-person view", "Birinci şahıs görünüm"),
    ("Vignette", "Vinyet"),
    ("Aim and speed vignette", "Nişan ve hız vinyeti"),
    ("Dark screen edges", "Koyu ekran kenarı"),
    ("Heat haze", "Isı puslanması"),
    ("Draw distance scale", "Çizim mesafesi"),
    ("Crowd density", "Kalabalık yoğunluğu"),
    ("Traffic density", "Trafik yoğunluğu"),
    ("Render scale (title's)", "Render ölçeği (oyun)"),
    ("Temporal anti-aliasing", "TAA kenar yumuşatma"),
    ("Motion blur", "Hareket bulanıklığı"),
    ("Motion blur limit", "Hareket bulanıklığı sınırı"),
    ("Motion blur scale", "Hareket bulanıklığı ölçeği"),
    ("Gamma", "Gama"),
    ("Sync interval", "VSync aralığı"),
    ("Sun shadow quality", "Güneş gölgesi kalitesi"),
    ("Global illumination quality", "Genel aydınlatma kalitesi"),
    ("Local shadow quality", "Yerel gölge kalitesi"),
    ("Mirror quality", "Ayna kalitesi"),
    ("Particle quality", "Parçacık kalitesi"),
    ("Reflection quality", "Yansıma kalitesi"),
    ("Subsurface scattering", "Yüzey altı saçılım"),
    ("Tessellation", "Yüzey detayı (tessellation)"),
    ("Texture quality", "Doku kalitesi"),
    ("Volumetrics quality", "Hacimsel sis/ışık"),
    ("Water quality", "Su kalitesi"),
    ("Lighting quality", "Işık kalitesi"),
    ("Decal quality", "İz/leke kalitesi"),
    ("Grass detail distance", "Çim detay mesafesi"),
    ("Small object cull size", "Küçük obje gizleme"),
    ("Ray-tracing structure quality", "RT yapı (BVH) kalitesi"),
    ("Ray-traced sun shadows", "RT güneş gölgeleri"),
    ("Ray-traced local shadows", "RT yerel gölgeler"),
    ("Ray-traced distant lights", "RT uzak ışık gölgeleri"),
    ("Ray-traced moving shadows", "RT hareketli gölgeler"),
    ("See-through shadow quality", "Şeffaf gölge kalitesi"),
    ("Tinted see-through shadows", "Renkli şeffaf gölgeler"),
    ("Grass shadows", "Çim gölgeleri"),
    ("Long shadows", "Uzun gölgeler"),
    ("Particle shadows", "Parçacık gölgeleri"),
    ("Soft shadows", "Yumuşak gölgeler"),
    ("Tree tessellation", "Ağaç detaylandırma"),
    ("Tree quality", "Ağaç kalitesi"),
    ("Imposter quality", "Uzak obje kalitesi"),
    ("High-detail vehicles", "Yüksek detaylı araçlar"),
    ("Height-map shadow quality", "Yükseklik gölge kalitesi"),
    ("Damage models", "Hasar modelleri"),
    ("Async compute", "Asenkron işlem"),
    ("Variable-rate shading", "Değişken hızlı gölgeleme"),
    ("Time-of-day quality", "Gün zamanı kalitesi"),
    ("Water simulation quality", "Su simülasyon kalitesi"),
    ("Water wave simulation", "Su dalga simülasyonu"),
    ("Water tessellation", "Su yüzey detayı"),
    ("Water lighting quality", "Su ışık kalitesi"),
    ("Volumetric lighting quality", "Hacimsel ışık kalitesi"),
    ("Aim sensitivity", "Nişan hassasiyeti"),
    ("Stick sensitivity", "Çark/analog fare hassasiyeti"),
    ("Invert Y", "Ters Y ekseni"),
    ("Sprint mode", "Koşma modu"),
    ("Keyboard driving", "Klavye ile sürüş"),
    ("Vehicle auto-center", "Araç kamera ortalama"),
    ("Native PC actions", "Yerel PC tuşları"),
    ("Wheel weapon switch", "Tekerlekle silah değiştir"),
    ("Button prompts", "Tuş simgeleri"),
    ("Move / Gas (LS Up)", "İleri / Gaz"),
    ("Back / Brake (LS Down)", "Geri / Fren"),
    ("Strafe / Steer Left", "Sola Git / Dön"),
    ("Strafe / Steer Right", "Sağa Git / Dön"),
    ("Auto-Sprint (Optional)", "Oto Koşma (isteğe bağlı)"),
    ("Shoot / Right Trigger", "Ateş Et / Sağ Tetik"),
    ("Aim / Left Trigger", "Nişan / Sol Tetik"),
    ("Sprint / Confirm (A)", "Koş / Onayla (A)"),
    ("Reload / Cancel (B)", "Şarjör / İptal (B)"),
    ("Jump / Melee (X)", "Zıpla / Yumruk (X)"),
    ("Enter / Exit Vehicle (Y)", "Araca Bin / İn (Y)"),
    ("Weapon Wheel / Loadout (LB)", "Silah Çarkı (LB)"),
    ("Cover / Car Fire (RB)", "Siper / Araçtan Ateş (RB)"),
    ("Crouch / Horn (LS)", "Çömel / Korna (LS)"),
    ("Look Behind (RS)", "Arkaya Bak (RS)"),
    ("Focus / Special (LS+RS)", "Odaklanma (LS+RS)"),
    ("Pause / Menu (Start)", "Duraklat / Menü (Start)"),
    ("Camera / Map (View)", "Kamera / Harita (View)"),
    ("D-Pad Up (Phone)", "Telefon / Yukarı"),
    ("D-Pad Down", "Aşağı"),
    ("D-Pad Left", "Radyo / Sol"),
    ("D-Pad Right / Interact", "Sağ / Etkileşim"),
    ("Driving Handbrake (A)", "El Freni (Araç)"),
    ("Aircraft Yaw Left (X)", "Uçak Sola Dönüş (X)"),
    ("Aircraft Yaw Right (B)", "Uçak Sağa Dönüş (B)"),
    ("Vehicle Headlights (Native)", "Araç Farları"),
    ("Quick Throw / Detonate", "Hızlı Atış / Patlat"),
    ("Switch Shoulder (Aiming)", "Omuz Değiştir (Nişan)"),
    ("Swim Dive (Native)", "Su Altı Dalış"),
    ("Vehicle Drive-By Aim", "Araç İçi Nişan Alma"),
    ("Mouse -> Right Stick", "Fare -> Sağ Analog"),
    ("Right Stick Up (Minigame)", "Araç çalma/kilit: Yukarı"),
    ("Right Stick Down (Minigame)", "Araç çalma/kilit: Aşağı"),
    ("Right Stick Left (Minigame)", "Araç çalma/kilit: Sol"),
    ("Right Stick Right (Minigame)", "Araç çalma/kilit: Sağ"),
    ("now", "şimdi"),
    ("now, resets", "şimdi, sıfırlar"),
    ("next start", "sonraki açılış"),
    ("environment", "ortam"),
    ("rebind", "tuş ata"),
    ("press Enter", "Enter'a bas"),
    ("on", "açık"),
    ("off", "kapalı"),
    ("default", "varsayılan"),
    ("Wheel mouse sensitivity", "Çark: fareyi ortala"),
    ("Wheel arrow keys", "Çarkta yön tuşları"),
    ("Settings key", "Ayar menüsü tuşu"),
    ("Resolution (next start)", "Çözünürlük (sonraki açılış)"),
];

/// Turkce secili mi (bir kez okunur).
pub(crate) fn turkce() -> bool {
    static T: OnceLock<bool> = OnceLock::new();
    *T.get_or_init(|| {
        std::env::var("KOZMOS_DIL")
            .map(|v| v.trim().to_ascii_lowercase().starts_with("tr"))
            .unwrap_or(false)
    })
}

fn tablo() -> &'static HashMap<&'static str, &'static str> {
    static M: OnceLock<HashMap<&'static str, &'static str>> = OnceLock::new();
    M.get_or_init(|| TR.iter().copied().collect())
}

/// Menudeki bir metnin secili dildeki hali (tabloda yoksa aynisi).
pub(crate) fn yerel(s: String) -> String {
    if !turkce() {
        return s;
    }
    match tablo().get(s.as_str()) {
        Some(t) => (*t).to_owned(),
        None => s,
    }
}

/// Kozmos Ayarlar menusunun basligi.
pub(crate) fn baslik() -> &'static str {
    if turkce() { "KOZMOS Ayarlar" } else { "KOZMOS Settings" }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn turkce_etiketler_sigar() {
        for (en, tr) in TR {
            assert!(tr.chars().count() < 32, "{en}: {tr}");
        }
    }
}
