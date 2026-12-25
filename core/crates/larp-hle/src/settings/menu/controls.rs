//! Mouse, keyboard and key binding rows stored in bindings.ini.

use std::path::PathBuf;

use larp_overlay::settings::Control;

use crate::modules::gameinput::mnk;
use crate::vehicle::AutoCenterMode;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub(super) enum Id {
    MnkEnabled,
    NativeAim,
    MenuMouse,
    KeyPreset,
    MultiKeyMode,
    RepairBindings,
    AimSensitivity,
    StickSensitivity,
    InvertY,
    SprintMode,
    WalkSpeed,
    KeyboardDriving,
    VehicleAutoCenter,
    GasRamp,
    GasFall,
    NativeActions,
    AircraftBumperYaw,
    AircraftTenkeyless,
    WheelWeaponSwitch,
    AutoPadLayout,
    PromptStyle,
    KozmosShortcut(u8),
    Bind(usize),
    ResetDefaults,
}

const AIM_SENS_STEPS: &[f32] = &[
    0.0004, 0.0006, 0.0008, 0.0010, 0.0012, 0.0015, 0.0018, 0.0022, 0.0026, 0.0030, 0.0040, 0.0050, 0.0060,
];
const STICK_SENS_STEPS: &[f32] = &[0.045, 0.075, 0.100, 0.135, 0.175, 0.220, 0.280, 0.350];
/// Keyboard gas ramp choices in milliseconds, in the order of the stepper's names. 0 is off.
const GAS_RAMP_STEPS: [u16; 6] = [0, 300, 500, 700, 1000, 1500];
const GAS_FALL_STEPS: [u16; 5] = [0, 100, 250, 400, 600];
const WALK_SPEED_STEPS: [f32; 5] = [0.20, 0.30, 0.45, 0.60, 0.80];

/// The step closest to the saved `GasRiseMs`, so a hand-edited value still shows a choice.
fn gas_ramp_index() -> usize {
    let saved = mnk::gas_rise_ms();
    GAS_RAMP_STEPS
        .iter()
        .enumerate()
        .skip(usize::from(saved != 0))
        .min_by_key(|(_, ms)| ms.abs_diff(saved))
        .map_or(0, |(i, _)| i)
}

fn gas_fall_index() -> usize {
    let saved = mnk::gas_fall_ms();
    GAS_FALL_STEPS
        .iter()
        .enumerate()
        .min_by_key(|(_, ms)| ms.abs_diff(saved))
        .map_or(2, |(i, _)| i)
}

fn walk_speed_index() -> usize {
    nearest(&WALK_SPEED_STEPS, mnk::walk_scale())
}

type Save = Result<PathBuf, String>;

enum Field {
    Slider {
        steps: &'static [f32],
        decimals: usize,
        default: f32,
        get: fn() -> f32,
        set: fn(f32) -> Save,
    },
    Switch {
        default: bool,
        get: fn() -> bool,
        set: fn(bool) -> Save,
    },
    Stepper {
        names: &'static [&'static str],
        default: usize,
        get: fn() -> usize,
        set: fn(usize) -> Save,
    },
    Key(Option<&'static mnk::ControlMeta>),
    Action(&'static str),
    ReadOnly(&'static str),
    Reset,
}

fn entry(id: Id) -> (&'static str, &'static str, Field) {
    use Field::*;
    match id {
        Id::MnkEnabled => (
            "Keyboard and mouse controls",
            "Master switch for keyboard and mouse input in bindings.ini. Takes effect the next time the game starts.",
            Switch { default: true, get: mnk::mnk_file_enabled, set: mnk::set_mnk_file_enabled },
        ),
        Id::NativeAim => (
            "Direct mouse aim (1:1)",
            "Raw PC mouse aiming instead of emulating the right stick. Applies the next time the game starts.",
            Switch { default: true, get: mnk::native_aim_setting, set: mnk::set_native_aim },
        ),
        Id::MenuMouse => (
            "Menu and map cursor",
            "Use the mouse cursor directly inside pause menus and the map. Applies the next time the game starts.",
            Switch { default: true, get: mnk::menu_mouse_setting, set: mnk::set_menu_mouse },
        ),
        Id::KeyPreset => (
            "Key layout preset",
            "Switch between Kozmos Custom, GTA V Classic and the stock default key layout. Mouse sensitivity is preserved.",
            Stepper {
                names: &["Kozmos Custom", "GTA V Classic", "Default (Stock)"],
                default: 0,
                get: mnk::active_preset_index,
                set: mnk::apply_preset,
            },
        ),
        Id::MultiKeyMode => (
            "Key assign mode",
            "Replace overwrites the binding when you press a key. Add 2nd key appends an extra key (such as Shift, Enter) to actions that support multiple keys.",
            Stepper {
                names: &["Replace key", "Add 2nd key"],
                default: 0,
                get: mnk::multi_bind_mode,
                set: |i| {
                    mnk::set_multi_bind_mode(i);
                    Ok(mnk::bindings_path().unwrap_or_default())
                },
            },
        ),
        Id::RepairBindings => (
            "Fix missing or broken keys",
            "Restores any unbound essential movement, combat, vehicle or menu keys from the active preset and ensures Pause (Esc) and Extra PC keys stay active.",
            Action("Fix keys"),
        ),
        Id::GasFall => (
            "Gas release smoothing",
            "How smoothly throttle drops back to zero after releasing W.",
            Stepper {
                names: &["Off", "100 ms", "250 ms (default)", "400 ms", "600 ms"],
                default: 2,
                get: gas_fall_index,
                set: |i| mnk::set_gas_fall_ms(GAS_FALL_STEPS[i.min(GAS_FALL_STEPS.len() - 1)]),
            },
        ),
        Id::WalkSpeed => (
            "Walk speed",
            "Movement speed while holding the Walk key on foot.",
            Stepper {
                names: &["20%", "30% (default)", "45%", "60%", "80%"],
                default: 1,
                get: walk_speed_index,
                set: |i| mnk::set_walk_scale(WALK_SPEED_STEPS[i.min(WALK_SPEED_STEPS.len() - 1)]),
            },
        ),
        Id::KozmosShortcut(0) => (
            "First-person camera (Kozmos)",
            "Toggles first-person view on foot and inside vehicles.",
            ReadOnly("V"),
        ),
        Id::KozmosShortcut(1) => (
            "Turn signals & hazards",
            "Vehicle left signal (1), right signal (2) and hazard lights (3).",
            ReadOnly("1 / 2 / 3"),
        ),
        Id::KozmosShortcut(2) => (
            "Toggle HUD",
            "Hides or restores the in-game HUD.",
            ReadOnly("4"),
        ),
        Id::KozmosShortcut(3) => (
            "Kozmos mod manager",
            "Opens the live in-game Kozmos mod switch panel.",
            ReadOnly("F3"),
        ),
        Id::KozmosShortcut(4) => (
            "Kozmos trainer menu",
            "Opens KozmosMenu in-game.",
            ReadOnly("F4"),
        ),
        Id::KozmosShortcut(5) => (
            "Kozmos music player",
            "Opens the in-game music player.",
            ReadOnly("Home"),
        ),
        Id::KozmosShortcut(6) => (
            "Kozmos Co-op panel",
            "Opens the Co-op multiplayer overlay when enabled.",
            ReadOnly("F2"),
        ),
        Id::KozmosShortcut(7) => (
            "Police Mod shortcuts",
            "Police radio (T), MDT tablet & garage (Y) and radar (9) while Police Mod is enabled in F3.",
            ReadOnly("T / Y / 9"),
        ),
        Id::KozmosShortcut(_) => (
            "Live aim sensitivity",
            "Decreases or increases mouse aim sensitivity live while playing.",
            ReadOnly("[ / ]"),
        ),
        Id::AimSensitivity => (
            "Aim sensitivity",
            "The [ and ] keys also change this while you play.",
            Slider {
                steps: AIM_SENS_STEPS, decimals: 4, default: 0.0015,
                get: mnk::aim_sensitivity, set: mnk::set_aim_sensitivity,
            },
        ),
        Id::StickSensitivity => (
            "Weapon wheel sensitivity",
            "Mouse speed in the weapon wheel and while the mouse moves the right stick.",
            Slider {
                steps: STICK_SENS_STEPS, decimals: 3, default: 0.135,
                get: mnk::stick_sensitivity, set: mnk::set_stick_sensitivity,
            },
        ),
        Id::InvertY => (
            "Invert Y axis",
            "Moving the mouse up looks down.",
            Switch { default: false, get: mnk::invert_y, set: mnk::set_invert_y },
        ),
        Id::WheelWeaponSwitch => (
            "Scroll wheel switches weapons",
            "Also changes items inside the weapon wheel. Requires Extra PC keys.",
            Switch { default: true, get: mnk::wheel_weapon_switch_enabled, set: mnk::set_wheel_weapon_switch_enabled },
        ),
        Id::SprintMode => (
            "Sprint input",
            "How the optional Auto-sprint key works while you move. Match your controller layout in the game.",
            Stepper {
                names: &["Tap", "Hold A", "Click", "Hold"],
                default: mnk::SprintMode::default() as usize,
                get: || mnk::sprint_mode() as usize,
                set: |i| mnk::set_sprint_mode(mnk::SprintMode::ALL[i]),
            },
        ),
        Id::NativeActions => (
            "Extra PC keys",
            "Separate keys for actions that share one controller button, such as headlights, diving and quick throw.",
            Switch { default: true, get: mnk::native_actions_enabled, set: mnk::set_native_actions_enabled },
        ),
        Id::AircraftBumperYaw => (
            "Aircraft bumper yaw",
            "Classic PC flight layout. Xbox LB/RB or DualSense L1/R1 yaw. Hold X or Square for the weapon wheel. A or Cross fires and confirms. Controller remapping requires Extra PC keys.",
            Switch { default: false, get: mnk::aircraft_bumper_yaw_enabled, set: mnk::set_aircraft_bumper_yaw_enabled },
        ),
        Id::AircraftTenkeyless => (
            "Aircraft tenkeyless",
            "With Aircraft bumper yaw on, use keyboard look keys for pitch and roll (I/K and J/L by default).",
            Switch { default: false, get: mnk::aircraft_tenkeyless_enabled, set: mnk::set_aircraft_tenkeyless_enabled },
        ),
        Id::AutoPadLayout => (
            "Match controller layout",
            "Keeps on-foot controls in step with the controller layout chosen in the game.",
            Switch { default: true, get: mnk::auto_pad_layout_enabled, set: mnk::set_auto_pad_layout },
        ),
        Id::PromptStyle => (
            "Button icons",
            "Which button icons the game shows.",
            Stepper {
                names: &["Auto", "Keys", "Xbox", "PlayStation"],
                default: mnk::PromptMode::default() as usize,
                get: || mnk::prompt_mode() as usize,
                set: |i| mnk::set_prompt_mode(mnk::PromptMode::ALL[i]),
            },
        ),
        Id::KeyboardDriving => (
            "Keyboard vehicle controls",
            "PC-style controls for driving and flying. Press F5 to temporarily use on-foot controls.",
            Switch { default: true, get: mnk::keyboard_driving_setting, set: mnk::set_keyboard_driving },
        ),
        Id::VehicleAutoCenter => (
            "Camera auto-center",
            "When the vehicle camera moves back behind you. Auto waits 1.5 seconds after you move the mouse. \
             Once active, press F8 to switch modes.",
            Stepper {
                names: &["Off", "Auto", "Original"],
                default: AutoCenterMode::default() as usize,
                get: || mnk::vehicle_auto_center_mode() as usize,
                set: |i| mnk::set_vehicle_auto_center_mode(AutoCenterMode::from_u8(i as u8)),
            },
        ),
        Id::GasRamp => (
            "Gas ramp",
            "How long W takes to reach full gas while driving, like an analog trigger. A quick tap stays light. \
             Off gives full gas at once.",
            Stepper {
                names: &["Off", "300 ms", "500 ms", "700 ms (recommended)", "1000 ms", "1500 ms"],
                default: 0,
                get: gas_ramp_index,
                set: |i| mnk::set_gas_rise_ms(GAS_RAMP_STEPS[i.min(GAS_RAMP_STEPS.len() - 1)]),
            },
        ),
        Id::Bind(i) => {
            let meta = mnk::CONTROLS.get(i);
            let (label, about) = meta.map_or(("Key binding", "This action is unavailable."), binding_words);
            (label, about, Key(meta))
        }
        Id::ResetDefaults => (
            "Reset mouse and keyboard",
            "Restores every mouse and keyboard setting and every key binding.",
            Reset,
        ),
    }
}

fn binding_words(meta: &mnk::ControlMeta) -> (&'static str, &'static str) {
    macro_rules! help {
        ($($about:literal)?) => { concat!($($about, " ",)? "Click the key, then press the new one. Esc cancels.") };
    }
    match meta.key {
        "MoveUp" => ("Move forward", help!("Also accelerates with keyboard vehicle controls.")),
        "MoveDown" => ("Move backward", help!("Also brakes with keyboard vehicle controls.")),
        "MoveLeft" => ("Move left", help!("Also steers.")),
        "MoveRight" => ("Move right", help!("Also steers.")),
        "Sprint" => ("Auto-sprint", help!("Hold while moving to use the selected sprint input.")),
        "A" => ("Sprint / Confirm", help!()),
        "X" => ("Jump / Climb", help!()),
        "LS" => ("Crouch", help!()),
        "RS" => ("Look behind", help!()),
        "Dive" => ("Dive underwater", help!("Requires Extra PC keys.")),
        "RT" => ("Fire", help!()),
        "LT" => ("Aim", help!()),
        "B" => ("Reload / Cancel", help!()),
        "LB" => ("Weapon wheel", help!("Hold it, then pick with the mouse.")),
        "RB" => ("Take cover", help!("Also fires from a car.")),
        "QuickThrow" => ("Quick throw / Detonate", help!("Requires Extra PC keys.")),
        "SwitchShoulder" => ("Switch shoulder", help!("While aiming on foot. Requires Extra PC keys.")),
        "Focus" => ("Special ability", help!("Press both sticks at once with one key.")),
        "Y" => ("Enter / Exit vehicle", help!()),
        "Handbrake" => ("Handbrake", help!("For land vehicles with keyboard vehicle controls.")),
        "Horn" => ("Horn", help!()),
        "Headlights" => ("Headlights", help!("Requires Extra PC keys.")),
        "VehicleAim" => ("Aim from vehicle", help!("Requires Extra PC keys.")),
        "AircraftYawLeft" => ("Turn left", help!()),
        "AircraftYawRight" => ("Turn right", help!()),
        "AircraftPitchForward" => ("Pitch forward", help!("Lower the nose. Bind both pitch directions to use them.")),
        "AircraftPitchBack" => ("Pitch back", help!("Raise the nose. Bind both pitch directions to use them.")),
        "AircraftGear" => ("Landing gear", help!("Takes priority over quick throw while flying.")),
        "AircraftRollLeft" => ("Aircraft roll left", help!("Bind both directions to replace the shared movement axis while piloting.")),
        "AircraftRollRight" => ("Aircraft roll right", help!("Bind both directions to replace the shared movement axis while piloting.")),
        "AircraftFire" => ("Aircraft fire override", help!("Fires while piloting independently of the yaw keys.")),
        "DpadRight" => ("Interact", help!()),
        "DpadUp" => ("Phone", help!()),
        "DpadLeft" => ("D-pad left", help!("Also moves left in menus.")),
        "View" => ("Map", help!()),
        "Menu" => ("Pause menu", help!()),
        "DpadDown" => ("Quick navigation", help!("Hold it and press the Jump / Climb key to change the camera.")),
        "RightStickMouse" => ("Mouse as right stick", help!("Hold to move the right stick with the mouse.")),
        "LookUp" => ("Right stick up", help!()),
        "LookDown" => ("Right stick down", help!()),
        "LookLeft" => ("Right stick left", help!()),
        "LookRight" => ("Right stick right", help!()),
        "Walk" => ("Walk slowly", help!("Hold while moving on foot to walk at the selected walk speed.")),
        _ => (meta.label, meta.about),
    }
}

pub(super) fn words(id: Id) -> (&'static str, &'static str) {
    let (label, about, _) = entry(id);
    (label, about)
}

pub(super) fn fixed(id: Id) -> Option<(&'static str, &'static str)> {
    if id != Id::PromptStyle {
        return None;
    }
    let mode = mnk::PromptMode::from_env()?;
    let Field::Stepper { names, .. } = entry(id).2 else { return None };
    Some(("LARP_PROMPTS", names[mode as usize]))
}

fn nearest(steps: &[f32], value: f32) -> usize {
    steps.iter().enumerate()
        .min_by(|(_, a), (_, b)| (*a - value).abs().total_cmp(&(*b - value).abs()))
        .map_or(0, |(i, _)| i)
}

pub(super) fn index(id: Id) -> usize {
    match entry(id).2 {
        Field::Slider { steps, get, .. } => nearest(steps, get()),
        Field::Switch { get, .. } => usize::from(get()),
        Field::Stepper { get, .. } => get(),
        Field::Key(_) | Field::Action(_) | Field::ReadOnly(_) | Field::Reset => 0,
    }
}

pub(super) fn count(id: Id) -> usize {
    match entry(id).2 {
        Field::Slider { steps, .. } => steps.len(),
        Field::Switch { .. } => 2,
        Field::Stepper { names, .. } => names.len(),
        Field::Key(_) | Field::Action(_) | Field::ReadOnly(_) | Field::Reset => 0,
    }
}

pub(super) fn control(id: Id, shown: Option<usize>, listening: bool) -> Control {
    match entry(id).2 {
        Field::Slider { steps, decimals, get, .. } => {
            // Hotkeys and file edits can land between steps. Snap just the handle until the player edits it.
            let value = shown.and_then(|i| steps.get(i).copied()).unwrap_or_else(get);
            let i = nearest(steps, value);
            let fraction = i as f32 / (steps.len() - 1) as f32;
            let value = if value == steps[i] {
                format!("{value:.decimals$}")
            } else {
                format!("{value:.6}").trim_end_matches('0').trim_end_matches('.').to_owned()
            };
            Control::Slider { value, fraction }
        }
        Field::Switch { get, .. } => Control::Switch(shown.map_or_else(get, |i| i != 0)),
        Field::Stepper { names, get, .. } => {
            let index = shown.unwrap_or_else(get).min(names.len() - 1);
            Control::Stepper { value: names[index].to_owned(), index, count: names.len() }
        }
        Field::Key(meta) => {
            let text = if listening {
                "Press a key".to_owned()
            } else {
                meta.map_or_else(String::new, |m| mnk::format_binding(m.key))
            };
            Control::Key { text, listening }
        }
        Field::Action(text) => Control::Button(text.to_owned()),
        Field::ReadOnly(text) => Control::Fixed(text.to_owned()),
        Field::Reset => Control::Button("Reset".to_owned()),
    }
}

fn default_key(meta: &mnk::ControlMeta) -> &'static str {
    if meta.default_text == "none" { "(unbound)" } else { meta.default_text }
}

pub(super) fn default_text(id: Id) -> String {
    match entry(id).2 {
        Field::Slider { default, decimals, .. } => format!("{default:.decimals$}"),
        Field::Switch { default, .. } => if default { "On" } else { "Off" }.to_owned(),
        Field::Stepper { default, names, .. } => names[default].to_owned(),
        Field::Key(Some(meta)) => default_key(meta).to_owned(),
        Field::Key(None) | Field::Action(_) | Field::ReadOnly(_) | Field::Reset => String::new(),
    }
}

pub(super) fn is_default(id: Id) -> bool {
    if id == Id::MnkEnabled {
        return mnk::mnk_file_enabled();
    }
    // An inactive store has no saved choices to mark as changed.
    if !mnk::enabled() {
        return true;
    }
    match entry(id).2 {
        Field::Slider { default, get, .. } => get() == default,
        Field::Switch { default, get, .. } => get() == default,
        Field::Stepper { default, get, .. } => get() == default,
        Field::Key(Some(meta)) => mnk::format_binding(meta.key) == default_key(meta),
        Field::Key(None) | Field::Action(_) | Field::ReadOnly(_) | Field::Reset => true,
    }
}

pub(super) fn next_start(id: Id) -> bool {
    matches!(id, Id::PromptStyle | Id::MnkEnabled | Id::NativeAim | Id::MenuMouse)
        || (id == Id::VehicleAutoCenter && !crate::vehicle::auto_center_hook_active())
}

/// The step shown differs from the one this run started with.
pub(super) fn waits_for_start(id: Id, shown: Option<usize>) -> bool {
    if id == Id::MnkEnabled {
        let cur = shown.map_or_else(mnk::mnk_file_enabled, |i| i != 0);
        return cur != mnk::enabled();
    }
    if matches!(id, Id::NativeAim | Id::MenuMouse) {
        let Some((native, menus)) = mnk::started_aim() else { return false };
        let started = usize::from(if id == Id::NativeAim { native } else { menus });
        return shown.unwrap_or_else(|| index(id)) != started;
    }
    let Some((prompts, auto_center)) = mnk::started_with() else { return false };
    let started = if id == Id::PromptStyle { prompts as usize } else { auto_center as usize };
    next_start(id) && shown.unwrap_or_else(|| index(id)) != started
}

pub(super) fn active() -> Result<(), &'static str> {
    mnk::enabled().then_some(()).ok_or("Keyboard and mouse controls are off.")
}

fn save(id: Id, edit: impl FnOnce() -> Save) -> Result<(), String> {
    if fixed(id).is_some() {
        return Err("The environment fixes this value.".into());
    }
    if id != Id::MnkEnabled
        && let Err(reason) = active()
    {
        tracing::warn!(?id, reason, "mouse and keyboard controls unavailable");
        return Err(reason.to_owned());
    }
    edit().map(|_| ()).map_err(|error| {
        tracing::warn!(?id, %error, file = ?mnk::bindings_path(), "could not save mouse and keyboard controls");
        "Could not save the change to bindings.ini.".to_owned()
    })
}

pub(super) fn repair() -> Result<(), String> {
    save(Id::RepairBindings, mnk::repair_bindings)
}

pub(super) fn apply(id: Id, index: usize) -> Result<(), String> {
    save(id, || match entry(id).2 {
        Field::Slider { steps, set, .. } if index < steps.len() => set(steps[index]),
        Field::Switch { set, .. } if index < 2 => set(index != 0),
        Field::Stepper { names, set, .. } if index < names.len() => set(index),
        _ => Err(format!("invalid step {index}")),
    })
}

pub(super) fn reset(id: Id) -> Result<(), String> {
    save(id, || match entry(id).2 {
        Field::Slider { default, set, .. } => set(default),
        Field::Switch { default, set, .. } => set(default),
        Field::Stepper { default, set, .. } => set(default),
        Field::Key(Some(meta)) => mnk::reset_binding(meta),
        Field::Key(None) => Err("unknown key binding".to_owned()),
        Field::Action(_) | Field::ReadOnly(_) => Err("not resettable".to_owned()),
        Field::Reset => mnk::reset_defaults(),
    })
}

pub(super) fn bind(id: usize, vk: Option<u8>) -> Result<(), String> {
    if vk.is_some_and(crate::modules::gameinput::shortcut) {
        return Err("That key is used by a shortcut.".into());
    }
    save(Id::Bind(id), || {
        let meta = mnk::CONTROLS.get(id).ok_or("unknown key binding")?;
        mnk::set_binding(meta.key, vk)
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{env, fs, path::Path, process, thread};

    // The live store is initialized once per process. Give each test a fresh one and a private file.
    fn isolated(initial: Option<&str>, check: impl FnOnce(&Path)) {
        const CHILD: &str = "LARP_TEST_MENU_CONTROLS";
        if let Some(root) = env::var_os(CHILD) {
            let root = PathBuf::from(root);
            let path = root.join("bindings.ini");
            assert_eq!(root.parent(), Some(env::temp_dir().as_path()));
            assert_eq!(env::var_os("LARP_MNK_BINDINGS").as_deref(), Some(path.as_os_str()));
            check(&path);
            return;
        }
        let current = thread::current();
        let test = current.name().unwrap();
        let name = test.rsplit("::").next().unwrap();
        let root = env::temp_dir().join(format!("larp-controls-{}-{name}", process::id()));
        fs::create_dir(&root).unwrap();
        let path = root.join("bindings.ini");
        if let Some(text) = initial {
            fs::write(&path, text).unwrap();
        }
        let output = process::Command::new(env::current_exe().unwrap())
            .args(["--exact", test, "--nocapture"])
            .env(CHILD, &root)
            .env_remove("LARP_PROMPTS")
            .env("LARP_MNK", "1")
            .env("LARP_MNK_BINDINGS", &path)
            .env("LARP_DATA_DIR", &root)
            .output();
        fs::remove_dir_all(root).unwrap();
        let output = output.unwrap();
        let stdout = String::from_utf8_lossy(&output.stdout);
        assert!(
            output.status.success() && stdout.contains("1 passed;"),
            "{stdout}{}",
            String::from_utf8_lossy(&output.stderr)
        );
    }

    #[test]
    fn edits_and_resets_use_the_live_defaults() {
        isolated(None, |path| {
            active().unwrap();
            assert_eq!(mnk::bindings_path().as_deref(), Some(path));
            for id in [
                Id::AimSensitivity, Id::StickSensitivity, Id::InvertY, Id::SprintMode, Id::KeyboardDriving,
                Id::VehicleAutoCenter, Id::GasRamp, Id::NativeActions, Id::AircraftBumperYaw, Id::AircraftTenkeyless,
                Id::WheelWeaponSwitch, Id::AutoPadLayout, Id::PromptStyle,
            ] {
                let original = control(id, None, false);
                assert!(is_default(id), "{id:?}");
                assert!(!waits_for_start(id, None), "{id:?}");
                let next = (index(id) + 1) % count(id);
                assert_eq!(waits_for_start(id, Some(next)), next_start(id));
                let preview = control(id, Some(next), false);
                assert_ne!(preview, original);
                assert!(is_default(id));
                apply(id, next).unwrap();
                assert!(!is_default(id));
                assert_eq!(index(id), next);
                assert_eq!(control(id, None, false), preview);
                reset(id).unwrap();
                assert_eq!(control(id, None, false), original);
            }
            for (i, meta) in mnk::CONTROLS.iter().enumerate() {
                assert!(is_default(Id::Bind(i)), "{}", meta.key);
                assert_eq!(default_text(Id::Bind(i)), mnk::format_binding(meta.key));
            }
            let i = mnk::CONTROLS.iter().position(|m| m.key == "A").unwrap();
            bind(i, Some(6)).unwrap();
            assert_eq!(control(Id::Bind(i), None, false), Control::Key { text: "Mouse5".into(), listening: false });
            assert_eq!(control(Id::Bind(i), None, true), Control::Key { text: "Press a key".into(), listening: true });
            assert!(!is_default(Id::Bind(i)));
            let confirm = || mnk::bound_keys().into_iter()
                .find(|(button, _)| *button == larp_core::pad::PadControl::A)
                .map(|(_, keys)| keys).unwrap_or_default();
            assert_eq!(confirm(), [6]);
            bind(i, None).unwrap();
            assert_eq!(mnk::format_binding("A"), "(unbound)");
            assert!(confirm().is_empty());
            apply(Id::InvertY, 1).unwrap();
            reset(Id::Bind(i)).unwrap();
            assert_eq!(mnk::format_binding("A"), "Shift, Enter");
            assert_eq!(confirm(), [16, 13]);
            assert!(mnk::invert_y());
            reset(Id::ResetDefaults).unwrap();
            assert!(!mnk::invert_y());
        });
    }

    #[test]
    fn a_style_loaded_at_startup_is_not_waiting_for_the_next_start() {
        isolated(Some("MoveUp = W\nPrompts = keys\n"), |_| {
            assert!(!is_default(Id::PromptStyle));
            assert!(!waits_for_start(Id::PromptStyle, None));
            reset(Id::PromptStyle).unwrap();
            assert!(is_default(Id::PromptStyle) && waits_for_start(Id::PromptStyle, None));
        });
    }

    #[test]
    fn resetting_everything_keeps_the_icon_style_the_environment_covers() {
        isolated(Some("MoveUp = W\nPrompts = keys\nInvertY = 1\n"), |path| {
            // SAFETY: this child process runs just this test.
            unsafe { env::set_var("LARP_PROMPTS", "playstation") };
            reset(Id::ResetDefaults).unwrap();
            assert!(!mnk::invert_y());
            assert_eq!(mnk::prompt_mode(), mnk::PromptMode::Keys);
            assert!(fs::read_to_string(path).unwrap().contains("Prompts = keys"));
        });
    }

    #[test]
    fn short_gas_ramps_are_enabled_and_survive_unrelated_edits() {
        isolated(Some("MoveUp = W\nGasRiseMs = 100\nGasFallMs = 123\n"), |path| {
            assert_eq!(index(Id::GasRamp), 1);
            assert!(!is_default(Id::GasRamp));
            apply(Id::InvertY, 1).unwrap();
            assert_eq!(mnk::gas_rise_ms(), 100);
            assert!(fs::read_to_string(path).unwrap().contains("GasFallMs = 123"));
            reset(Id::GasRamp).unwrap();
            assert_eq!(mnk::gas_rise_ms(), 0);
        });
    }

    #[test]
    fn off_step_sensitivity_survives_previews_and_failed_saves() {
        let ini = "MoveUp = W\nAimSensitivity = 0.00153\nSensitivity = 0.211\n";
        isolated(Some(ini), |path| {
            assert_eq!(AIM_SENS_STEPS[index(Id::AimSensitivity)], 0.0015);
            assert_eq!(STICK_SENS_STEPS[index(Id::StickSensitivity)], 0.220);
            assert!(!is_default(Id::AimSensitivity));
            let Control::Slider { value, .. } = control(Id::AimSensitivity, None, false) else { panic!() };
            assert_eq!(value, "0.00153");
            assert_eq!(fs::read_to_string(path).unwrap(), ini);

            let blocker = mnk::block_binding_save(path);
            assert!(reset(Id::AimSensitivity).is_err());
            drop(blocker);
            assert_eq!(mnk::aim_sensitivity(), 0.00153);
            fs::write(path, "MoveUp = bad key").unwrap();
            assert!(apply(Id::InvertY, 1).is_err());
            assert_eq!(fs::read_to_string(path).unwrap(), "MoveUp = bad key");
            assert!(!mnk::invert_y());
        });
    }

    #[test]
    fn inactive_store_refuses_edits() {
        isolated(Some("Enabled = 0\n"), |path| {
            let reason = active().unwrap_err();
            assert!(is_default(Id::Bind(0)));
            assert_eq!(apply(Id::InvertY, 1).unwrap_err(), reason);
            assert_eq!(bind(0, None).unwrap_err(), reason);
            assert_eq!(reset(Id::ResetDefaults).unwrap_err(), reason);
            assert_eq!(fs::read_to_string(path).unwrap(), "Enabled = 0\n");
        });
    }
}
