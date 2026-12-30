//! The in-game overlays, drawn on the processor: the F9 performance panel
//! ([`perf`]), the F10 settings ([`settings`]) and the notices at the top of
//! the picture ([`notice`]).
//!
//! Each panel is a plain value (a *view*) that its owner fills in. A view
//! says how large it is, draws itself into a [`Picture`] at any scale, and
//! the settings also say what lies under the pointer. Nothing here knows
//! about D3D12, windows, files or the game: `larp-gpu` blends the pictures
//! into the frame and `larp-hle` fills the settings.
//!
//! Lengths are in design units: pixels of a 1280 x 720 picture.

pub mod canvas;
pub mod generation;
pub mod geometry;
pub mod notice;
pub mod pad;
pub mod pathtracing;
pub mod perf;
pub mod settings;
pub mod text;
pub mod theme;
pub mod widgets;

pub use canvas::{Canvas, Picture};
pub use geometry::{Point, Rect, Size};
pub use notice::Notice;
pub use pathtracing::PathTracingView;
pub use perf::PerfView;
pub use settings::SettingsView;
pub use theme::{Rgb, Theme};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Lang {
    Tr,
    En,
    De,
    Fr,
    Es,
    Pt,
    Ru,
    Zh,
}

pub fn lang() -> Lang {
    static L: std::sync::OnceLock<Lang> = std::sync::OnceLock::new();
    *L.get_or_init(|| {
        let raw = std::env::var("KOZMOS_DIL")
            .or_else(|_| std::env::var("LARP_LANGUAGE"))
            .unwrap_or_default();
        let v = raw.trim().to_ascii_lowercase();
        if v.starts_with("tr") {
            Lang::Tr
        } else if v.starts_with("de") {
            Lang::De
        } else if v.starts_with("fr") {
            Lang::Fr
        } else if v.starts_with("es") {
            Lang::Es
        } else if v.starts_with("pt") {
            Lang::Pt
        } else if v.starts_with("ru") {
            Lang::Ru
        } else if v.starts_with("zh") {
            Lang::Zh
        } else {
            Lang::En
        }
    })
}

pub fn is_turkish() -> bool {
    lang() == Lang::Tr
}

pub fn close_label() -> &'static str {
    match lang() {
        Lang::Tr => "Kapat",
        Lang::En => "Close",
        Lang::De => "Schließen",
        Lang::Fr => "Fermer",
        Lang::Es => "Cerrar",
        Lang::Pt => "Fechar",
        Lang::Ru => "Закрыть",
        Lang::Zh => "关闭",
    }
}

pub fn reset_to_default_label() -> &'static str {
    match lang() {
        Lang::Tr => "Varsayılana sıfırla",
        Lang::En => "Reset to default",
        Lang::De => "Auf Standard",
        Lang::Fr => "Par défaut",
        Lang::Es => "Restablecer",
        Lang::Pt => "Restaurar padrão",
        Lang::Ru => "По умолчанию",
        Lang::Zh => "恢复默认",
    }
}

pub fn vram_used_label() -> &'static str {
    match lang() {
        Lang::Tr => "Kullanılan VRAM",
        Lang::En => "VRAM used",
        Lang::De => "VRAM belegt",
        Lang::Fr => "VRAM utilisée",
        Lang::Es => "VRAM usada",
        Lang::Pt => "VRAM usada",
        Lang::Ru => "Занято VRAM",
        Lang::Zh => "已用显存",
    }
}

pub fn vram_target_word() -> &'static str {
    match lang() {
        Lang::Tr => "hedef",
        Lang::En => "target",
        Lang::De => "Ziel",
        Lang::Fr => "cible",
        Lang::Es => "objetivo",
        Lang::Pt => "alvo",
        Lang::Ru => "цель",
        Lang::Zh => "目标",
    }
}

pub fn vram_budget_word() -> &'static str {
    match lang() {
        Lang::Tr => "bütçe",
        Lang::En => "budget",
        Lang::De => "Budget",
        Lang::Fr => "budget",
        Lang::Es => "límite",
        Lang::Pt => "limite",
        Lang::Ru => "лимит",
        Lang::Zh => "预算",
    }
}

pub fn pad_press_button_label() -> &'static str {
    match lang() {
        Lang::Tr => "Düğmeye bas",
        Lang::En => "Press a button",
        Lang::De => "Taste drücken",
        Lang::Fr => "Appuie sur un bouton",
        Lang::Es => "Pulsa un botón",
        Lang::Pt => "Aperte um botão",
        Lang::Ru => "Нажмите кнопку",
        Lang::Zh => "请按按键",
    }
}

pub fn pad_none_label() -> &'static str {
    match lang() {
        Lang::Tr => "Yok",
        Lang::En => "None",
        Lang::De => "Keine",
        Lang::Fr => "Aucun",
        Lang::Es => "Ninguno",
        Lang::Pt => "Nenhum",
        Lang::Ru => "Нет",
        Lang::Zh => "无",
    }
}

pub fn core_footer_prefix() -> &'static str {
    match lang() {
        Lang::Tr => "Kozmos Çekirdek • VODKA",
        Lang::En => "Vodka Continued",
        _ => "Kozmos • VODKA",
    }
}

/// How round a panel's own corners are.
pub(crate) const CORNER: f32 = 16.0;

/// A number with its thousands separated: "3,798".
pub fn count(value: u64) -> String {
    let mut digits = value.to_string();
    let mut end = digits.len();
    while end > 3 {
        end -= 3;
        digits.insert(end, ',');
    }
    digits
}

/// What holds the frame rate back, in words, and what helps.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Limiter {
    /// "GPU is the limit".
    pub headline: String,
    /// The figure behind it: "97% busy".
    pub figure: Option<String>,
    /// What to do: "Turn on frame generation or lower the upscaling mode".
    pub tip: Option<String>,
    /// A problem (memory), not only the current limit.
    pub urgent: bool,
}

/// A key and what it does: "F11", "Dismiss".
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct KeyHint {
    pub keys: Vec<String>,
    pub action: String,
}

/// The card's memory in use, against the target the layer aims to stay
/// under (or the budget where there is none).
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Vram {
    pub used: u64,
    pub target: Option<u64>,
    pub budget: u64,
    /// What holds it, largest first. Drawn as segments of the bar.
    pub pools: Vec<Pool>,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Pool {
    pub name: String,
    pub bytes: u64,
}
