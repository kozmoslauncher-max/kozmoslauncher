//! Kozmos: 8-language localization for the F10 settings overlay.
//! Controlled by `KOZMOS_DIL` (or `LARP_LANGUAGE`), matching Launcher's 8 languages:
//! tr-TR, en-US, de-DE, fr-FR, es-MX, pt-BR, ru-RU, zh-CN.
//! Defaults to English (`Lang::En`) when unset.

use larp_overlay::{Lang, lang};

use super::i18n_data;

pub(super) fn tab(name: &'static str) -> &'static str {
    i18n_data::tab(lang(), name)
}

pub(super) fn group(title: &'static str) -> &'static str {
    i18n_data::group(lang(), title)
}

pub(super) fn note(text: &'static str) -> &'static str {
    i18n_data::note(lang(), text)
}

pub(super) fn ui(text: &'static str) -> &'static str {
    i18n_data::ui(lang(), text)
}

pub(super) fn choice(text: &str) -> Option<&'static str> {
    i18n_data::choice(lang(), text)
}

pub(super) fn label(text: &'static str) -> &'static str {
    i18n_data::label(lang(), text)
}

pub(super) fn about(key: &str, english: &'static str) -> &'static str {
    i18n_data::about(lang(), key, english)
}

pub(super) fn control_about(label: &str, english: &'static str) -> String {
    let l = lang();
    if l == Lang::En {
        return english.to_owned();
    }
    if let Some(bound) = i18n_data::binding_about(l, english) {
        return bound;
    }
    i18n_data::control_about(l, label, english).to_owned()
}

pub(super) fn pad_about(english: &'static str) -> String {
    let l = lang();
    if l == Lang::En {
        return english.to_owned();
    }
    i18n_data::pad_about(l, english)
        .unwrap_or_else(|| i18n_data::control_about(l, "Reset controller buttons", english).to_owned())
}

pub(super) fn framegen_str(text: &'static str) -> &'static str {
    i18n_data::framegen_str(lang(), text).unwrap_or(text)
}

pub(super) fn fixed_env(about: &str, var: &str) -> String {
    i18n_data::format_fixed_env(lang(), about, var)
}

pub(super) fn this_run(value: &str) -> String {
    i18n_data::format_this_run(lang(), value)
}

pub(super) fn auto_gen(backend: &str) -> String {
    let b = if backend == "none" { ui("None") } else { backend };
    i18n_data::format_auto_gen(lang(), b)
}

pub(super) fn max_rate(most: u32) -> String {
    i18n_data::format_max_rate(lang(), most)
}

pub(super) fn rate_cap_notice(
    active: bool,
    most: u32,
    backend: &str,
    is_unlocker_rtx40: bool,
    is_int8: bool,
) -> String {
    i18n_data::format_rate_cap_notice(lang(), active, most, backend, is_unlocker_rtx40, is_int8)
}

pub(super) fn wait_restart_notice(current: &str, next: &str) -> String {
    i18n_data::format_wait_restart_notice(lang(), current, next)
}

pub(super) fn blocked_reason(backend: &str, kind: &str) -> String {
    i18n_data::format_blocked_reason(lang(), backend, kind)
}

pub(super) fn pick_instead(backend: &str, keep_running: bool) -> String {
    i18n_data::format_pick_instead(lang(), backend, keep_running)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn all_non_english_languages_translate_tabs_and_advanced_abouts() {
        let langs = [Lang::Tr, Lang::De, Lang::Fr, Lang::Es, Lang::Pt, Lang::Ru, Lang::Zh];
        for l in langs {
            assert_ne!(i18n_data::tab(l, "Advanced"), "Advanced", "{l:?}");
            assert_ne!(i18n_data::tab(l, "Graphics"), "Graphics", "{l:?}");
            for (k, en) in [
                ("directional_shadow_quality", "Quality of the sun's shadows."),
                ("bvh_quality", "Quality of the structures the game uses to trace rays through the scene."),
                ("vrs_enabled", "Lets the GPU shade different parts of the picture at different levels of detail."),
                ("water_tessellation_quality", "How finely the game divides the water surface into shapes."),
                ("tex_lod_scale_slod4", "How far away textures keep their detail on the fourth level of far models."),
                ("raw_reflections", "Sharper, fuller reflections, especially on water."),
                ("frame_pacing", "Keeps frames evenly spaced when the game runs below the frame rate limit."),
                ("texture_sharpness", "Sharp keeps fine texture detail when upscaling."),
                ("controller_light_bar", "Police lights on the light bar."),
            ] {
                assert_ne!(i18n_data::about(l, k, en), en, "{l:?} {k}");
            }
            assert!(i18n_data::binding_about(l, "Also steers. Click the key, then press the new one. Esc cancels.").is_some());
            assert!(i18n_data::pad_about(l, "Aim. Press Cross or Enter, then the new button; Esc or 5 seconds cancels. Its old button takes what the new one did. Only while you play.").is_some());
            assert_ne!(i18n_data::control_about(l, "Gas ramp", "en"), "en");
        }
        assert_eq!(i18n_data::tab(Lang::En, "Advanced"), "Advanced");
        assert_eq!(i18n_data::about(Lang::En, "vrs_enabled", "orig"), "orig");
    }
}
