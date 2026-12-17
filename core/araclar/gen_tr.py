import json, os, sys
_HERE = os.path.dirname(os.path.abspath(__file__))
_CORE = os.path.dirname(_HERE)
tsv=open(os.path.join(_CORE,'..','updater','vodka-ui-tr.tsv'),encoding='utf-8').read().splitlines()
fix={
"Ayarlar":"Ayarlar","Goruntu":"Görüntü","Gelismis":"Gelişmiş","Kontrol":"Kontroller",
"Kontrolleri sifirla":"Kontrolleri sıfırla","Cozunurluk":"Çözünürlük","Pencere":"Pencere modu",
"FPS siniri":"FPS sınırı","Olcekle":"Ölçekleyici","DLSS modu":"Ölçekleyici modu",
"Keskinlestirme":"Keskinleştirme","DLSS keskinlik":"DLSS keskinliği","Isin Yenileme":"Işın Yeniden Oluşturma",
"Kare olusturma":"Kare oluşturma","Kare uretici":"Kare üretici","Reflex 2 Kare Kaydirma (Deneysel)":"Reflex 2 Kare Kaydırma (Deneme)",
"Doku detayi":"Doku detayı","Alan derinligi":"Alan derinliği","Birinci sahis":"Birinci şahıs görünüm",
"Vinyet":"Vinyet","Nisan ve hiz vinyeti":"Nişan ve hız vinyeti","Koyu ekran kenari":"Koyu ekran kenarı",
"Isi pus":"Isı puslanması","Cizim mesafesi":"Çizim mesafesi","Kalabalik":"Kalabalık yoğunluğu",
"Trafik yogun.":"Trafik yoğunluğu","Render olcegi (oyun)":"Render ölçeği (oyun)","TAA kenar yumusatma":"TAA kenar yumuşatma",
"Hareket izi":"Hareket bulanıklığı","Hareket izi limit":"Hareket bulanıklığı sınırı","Hareket izi olcek":"Hareket bulanıklığı ölçeği",
"Gama":"Gama","VSync araligi":"VSync aralığı","Gunes golge kalit.":"Güneş gölgesi kalitesi",
"Genel aydinlatma kalitesi":"Genel aydınlatma kalitesi","Yerel golge kalitesi":"Yerel gölge kalitesi",
"Ayna kalitesi":"Ayna kalitesi","Parcacik kalit.":"Parçacık kalitesi","Yansima kalitesi":"Yansıma kalitesi",
"Yuzey alti sacilim":"Yüzey altı saçılım","Yuzey detay":"Yüzey detayı (tessellation)","Doku kalitesi":"Doku kalitesi",
"Hacimsel sis/isik":"Hacimsel sis/ışık","Su kalitesi":"Su kalitesi","Isik kalitesi":"Işık kalitesi",
"Iz/leke kalit":"İz/leke kalitesi","Cim detay mesafesi":"Çim detay mesafesi","Kucuk obje gizleme":"Küçük obje gizleme",
"RT yapi (BVH) kalitesi":"RT yapı (BVH) kalitesi","RT gunes golgeleri":"RT güneş gölgeleri","RT yerel golgeler":"RT yerel gölgeler",
"RT uzak isik golgesi":"RT uzak ışık gölgeleri","RT hareketli golgeler":"RT hareketli gölgeler","Seffaf golge kalitesi":"Şeffaf gölge kalitesi",
"Renkli seffaf golgeler":"Renkli şeffaf gölgeler","Cim golgeleri":"Çim gölgeleri","Uzun golge":"Uzun gölgeler",
"Parcacik golge":"Parçacık gölgeleri","Yumusak golg":"Yumuşak gölgeler","Agac detaylandirm":"Ağaç detaylandırma",
"Agac kalites":"Ağaç kalitesi","Uzak obje kalit.":"Uzak obje kalitesi","Yuksek detay araclar":"Yüksek detaylı araçlar",
"Yukseklik golge kalitesi":"Yükseklik gölge kalitesi","Hasar modeli":"Hasar modelleri","Asenkron islm":"Asenkron işlem",
"Degisken golgeleme":"Değişken hızlı gölgeleme","Gun zamani kalitesi":"Gün zamanı kalitesi","Su simulasyon kalitesi":"Su simülasyon kalitesi",
"Su dalga simulasyonu":"Su dalga simülasyonu","Su yuzey detayi":"Su yüzey detayı","Su isik kalitesi":"Su ışık kalitesi",
"Hacimsel isik kalitesi":"Hacimsel ışık kalitesi","Nisan hassasiy.":"Nişan hassasiyeti","Analog hassasiyet":"Analog hassasiyeti",
"Ters Y":"Ters Y ekseni","Kosma modu":"Koşma modu","Klavye ile surus":"Klavye ile sürüş","Arac kamera merkez.":"Araç kamera ortalama",
"Yerel PC tuslari":"Yerel PC tuşları","Tekerlek silah deg.":"Tekerlekle silah değiştir","Tus simgeleri":"Tuş simgeleri",
"Ileri / Gaz":"İleri / Gaz","Geri / Fren":"Geri / Fren","Sola Git / Don":"Sola Git / Dön","Saga Git / Don":"Sağa Git / Dön",
"Oto Kosma (Opsiyonel)":"Oto Koşma (isteğe bağlı)","Ates Et / Sag Tetik":"Ateş Et / Sağ Tetik","Nisan / Sol Tetik":"Nişan / Sol Tetik",
"Kos / Onayla (A)":"Koş / Onayla (A)","Sarjor / Iptal (B)":"Şarjör / İptal (B)","Zipla / Yumruk":"Zıpla / Yumruk (X)",
"Araca Bin / In (Y)":"Araca Bin / İn (Y)","Silah Carki (LB)":"Silah Çarkı (LB)","Siper / Arac Ates":"Siper / Araçtan Ateş (RB)",
"Comel / Korna (LS)":"Çömel / Korna (LS)","Arkaya Bak (RS)":"Arkaya Bak (RS)","Odaklanma (LS+RS)":"Odaklanma (LS+RS)",
"Duraklat / Menu":"Duraklat / Menü (Start)","Kamera / Harita":"Kamera / Harita (View)","Yukari (Telefon)":"Yukarı (Telefon)",
"Asagi Yon":"Aşağı","Sol/Radyo":"Sol / Radyo","Sag / Etkilesim":"Sağ / Etkileşim","El Freni (Arac)":"El Freni (Araç)",
"Ucak Sola Donus":"Uçak Sola Dönüş (X)","Ucak Saga Donus":"Uçak Sağa Dönüş (B)","Arac Farlari":"Araç Farları",
"Hizli Atis / Patlat":"Hızlı Atış / Patlat","Omuz Degistir (Nisan)":"Omuz Değiştir (Nişan)","Su Alti Dalis":"Su Altı Dalış",
"Arac Ici Nisan Alma":"Araç İçi Nişan Alma","Fare -> Sag Analog":"Fare -> Sağ Analog","Sag Analog Yukari":"Sağ Analog Yukarı",
"Sag Analog Asagi":"Sağ Analog Aşağı","Sag Analog Sol":"Sağ Analog Sol","Sag Analog Sag":"Sağ Analog Sağ",
}
pairs=[]
for l in tsv:
    if not l or l.startswith('#'): continue
    en,tr=l.split('\t')
    t=fix.get(tr,tr)
    assert len(t)<=31,(t,len(t))
    pairs.append((en,t))
pairs+=[("now","şimdi"),("now, resets","şimdi, sıfırlar"),("next start","sonraki açılış"),("environment","ortam"),
        ("rebind","tuş ata"),("press Enter","Enter'a bas"),("on","açık"),("off","kapalı"),("default","varsayılan")]
# Kozmos Ayarlar (k3): sekme adlari ve daha acik tus adlari
_over={"Picture":"Grafik","Untested":"Gelişmiş Grafik","Controls":"Tuşlar",
       "Right Stick Up (Minigame)":"Araç çalma/kilit: Yukarı","Right Stick Down (Minigame)":"Araç çalma/kilit: Aşağı",
       "Right Stick Left (Minigame)":"Araç çalma/kilit: Sol","Right Stick Right (Minigame)":"Araç çalma/kilit: Sağ",
       "D-Pad Up (Phone)":"Telefon / Yukarı","D-Pad Left":"Radyo / Sol",
       "Stick sensitivity":"Çark/analog fare hassasiyeti"}
pairs=[(e,_over.get(e,t)) for e,t in pairs]
_seen={e for e,_ in pairs}
for e,t in [("Wheel mouse sensitivity","Çark: fareyi ortala"),("Wheel arrow keys","Çarkta yön tuşları"),
            ("Settings key","Ayar menüsü tuşu"),("Resolution (next start)","Çözünürlük (sonraki açılış)")]:
    if e not in _seen: pairs.append((e,t))
# k4: eksik tus adlari ve uzun aciklamalar (aciklamalar ayri tabloda, 32 karakter sinirina girmez)
import json as _j
sys.path.insert(0, _HERE)
import tr_aciklama as _ta
for e,t in _ta.TR_LABELS.items():
    if e not in {x for x,_ in pairs}: pairs.append((e,t))
_ab_en=[x.replace('\\\\','\\') for x in _j.load(open(os.path.join(_HERE,'abouts.json'),encoding='utf-8'))]
uzun=list(zip(_ab_en,_ta.TR_ABOUT))+list(_ta.TR_UI.items())
allowed=set("çğıöşüÇĞİÖŞÜâÂ")
for e,t in pairs:
    for ch in t: assert ord(ch)<128 or ch in allowed,(t,ch)
rs=['// Kozmos Cekirdek: Kozmos tarafindan eklendi, 2026-12-16 (bkz. KOZMOS-DEGISIKLIKLER.md).','//! Kozmos Cekirdek: Kozmos Ayarlar menusunun Turkcesi (Kozmos degisikligi, GPL-3.0-or-later).',
    '//! Dil, baslatma betiginin verdigi KOZMOS_DIL ortam degiskeninden okunur (kozmos.ini [genel] dil=).',
    '//! "tr" ile basliyorsa bu tablodaki metin gosterilir; aksi halde Ingilizce kalir.',
    '','use std::collections::HashMap;','use std::sync::OnceLock;','',
    'static TR: &[(&str, &str)] = &[']
for e,t in pairs:
    rs.append('    (%s, %s),'%(json.dumps(e,ensure_ascii=False),json.dumps(t,ensure_ascii=False)))
rs+=['];','','/// Uzun aciklamalar (k4).','static ACIKLAMA: &[(&str, &str)] = &[']
for e,t in uzun:
    for ch in t: assert ord(ch)<128 or ch in allowed,(t,ch)
    rs.append('    (%s, %s),'%(json.dumps(e,ensure_ascii=False),json.dumps(t,ensure_ascii=False)))
rs+=['];','',
'/// Turkce secili mi (bir kez okunur).',
'pub(crate) fn turkce() -> bool {',
'    static T: OnceLock<bool> = OnceLock::new();',
'    *T.get_or_init(|| {',
'        std::env::var("KOZMOS_DIL")',
'            .map(|v| v.trim().to_ascii_lowercase().starts_with("tr"))',
'            .unwrap_or(false)',
'    })',
'}','',
"fn tablo() -> &'static HashMap<&'static str, &'static str> {",
"    static M: OnceLock<HashMap<&'static str, &'static str>> = OnceLock::new();",
'    M.get_or_init(|| TR.iter().chain(ACIKLAMA.iter()).copied().collect())',
'}','',
'/// Menudeki bir metnin secili dildeki hali (tabloda yoksa aynisi).',
'pub(crate) fn yerel(s: String) -> String {',
'    if !turkce() {',
'        return s;',
'    }',
'    match tablo().get(s.as_str()) {',
'        Some(t) => (*t).to_owned(),',
'        None => s,',
'    }',
'}','',
'/// Kozmos Ayarlar menusunun basligi.',
"pub(crate) fn baslik() -> &'static str {",
'    if turkce() { "KOZMOS Ayarlar" } else { "KOZMOS Settings" }',
'}','',
'#[cfg(test)]','mod tests {','    use super::*;','',
'    #[test]','    fn turkce_etiketler_sigar() {',
'        for (en, tr) in TR {',
'            assert!(tr.chars().count() < 32, "{en}: {tr}");',
'        }',
'    }','}','']
open(os.path.join(_CORE,'crates','larp-hle','src','settings','kozmos.rs'),'w',encoding='utf-8').write('\n'.join(rs))
print(len(pairs))
