// Suborno Slint UI host: wires every control to real behaviour.
// On Windows, settings load/save through the REAL Suborno SettingsStore
// registry (HKCU\Software\Suborno, revision protocol + change broadcast),
// so Save changes actual keyboard behaviour. JSON is only the
// export/import format and the non-Windows development fallback.
// Registry wiring is Windows-only; on other platforms the mapping code
// is exercised by unit tests and the JSON fallback serves development.
#[cfg_attr(not(windows), allow(dead_code))]
mod registry;

slint::include_modules!();

use serde::{Deserialize, Serialize};
use std::cell::RefCell;
use std::path::PathBuf;
use std::rc::Rc;

const DONATE_NUMBER: &str = "01736943501";
const CONTACT_EMAIL: &str = "jubayerhossainbook@gmail.com";
const FACEBOOK_URL: &str = "https://www.facebook.com/iamjubayerhossainpk/";
const VERSION: &str = "0.1.0"; // src/core/common/SubornoVersion.h

#[derive(Clone, Serialize, Deserialize, PartialEq, Debug)]
#[serde(default)]
struct Config {
    lang: i32,
    theme_mode: i32,
    remember_layout: bool,
    start_with_windows: bool,
    start_as: i32,
    default_layout: i32,
    same_layout: i32,
    hide_taskbar: bool,
    direction: i32,
    suggestions: f32,
    show_suggestions: bool,
    next_word: bool,
    word_suggestions: bool,
    autocorrect: bool,
    fixed_height: bool,
    bangla_font: bool,
    smooth_animation: bool,
    large_text: bool,
    show_topbar: bool,
    dim_idle: bool,
    dim_opacity: f32,
    dim_seconds: f32,
    remember_topbar_pos: bool,
    osk_size: f32,
    follow_mouse: bool,
    reduce_animation: bool,
    shortcut: i32,
    disable_encoding: bool,
    bangla_digits: bool,
    set_language: bool,
    ignore_caps: bool,
    number_keys: bool,
    donate_method: i32,
    topbar_layout: i32,
}

impl Default for Config {
    fn default() -> Self {
        Self {
            lang: 0,
            theme_mode: 0,
            remember_layout: true,
            start_with_windows: true,
            start_as: 0,
            default_layout: 0,
            same_layout: 0,
            hide_taskbar: false,
            direction: 1,
            suggestions: 3.0,
            show_suggestions: true,
            next_word: true,
            word_suggestions: true,
            autocorrect: true,
            fixed_height: false,
            bangla_font: true,
            smooth_animation: true,
            large_text: false,
            show_topbar: true,
            dim_idle: true,
            dim_opacity: 70.0,
            dim_seconds: 10.0,
            remember_topbar_pos: true,
            osk_size: 100.0,
            follow_mouse: true,
            reduce_animation: false,
            shortcut: 4,
            disable_encoding: false,
            bangla_digits: true,
            set_language: true,
            ignore_caps: false,
            number_keys: true,
            donate_method: 0,
            topbar_layout: 0,
        }
    }
}

fn config_dir() -> PathBuf {
    if let Ok(p) = std::env::var("SUBORNO_CONFIG_DIR") {
        return PathBuf::from(p);
    }
    #[cfg(windows)]
    {
        if let Ok(appdata) = std::env::var("APPDATA") {
            return PathBuf::from(appdata).join("Suborno");
        }
    }
    if let Ok(home) = std::env::var("HOME") {
        return PathBuf::from(home).join(".config").join("suborno");
    }
    PathBuf::from(".suborno")
}

fn config_path() -> PathBuf {
    config_dir().join("settings.json")
}

fn load_config() -> Config {
    std::fs::read_to_string(config_path())
        .ok()
        .and_then(|s| serde_json::from_str(&s).ok())
        .unwrap_or_default()
}

fn save_config(cfg: &Config) -> Result<PathBuf, String> {
    let dir = config_dir();
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let path = config_path();
    let json = serde_json::to_string_pretty(cfg).map_err(|e| e.to_string())?;
    std::fs::write(&path, json).map_err(|e| e.to_string())?;
    Ok(path)
}

// UI index <-> registry value mapping (Types.h enums).
#[cfg_attr(not(windows), allow(dead_code))]
const LAYOUT_UI_TO_REG: [u32; 5] = [3, 1, 2, 5, 6]; // Avro Borno Khipro Jatiya Provat
#[cfg_attr(not(windows), allow(dead_code))]
const TOPBAR_UI_TO_REG: [u32; 4] = [3, 2, 5, 6]; // Avro Khipro Jatiya Provat

#[cfg_attr(not(windows), allow(dead_code))]
fn layout_reg_to_ui(reg: u32) -> i32 {
    LAYOUT_UI_TO_REG.iter().position(|&v| v == reg).unwrap_or(0) as i32
}
#[cfg_attr(not(windows), allow(dead_code))]
fn topbar_reg_to_ui(reg: u32) -> i32 {
    TOPBAR_UI_TO_REG.iter().position(|&v| v == reg).unwrap_or(0) as i32
}

#[cfg_attr(not(windows), allow(dead_code))]
fn config_from_engine(st: &registry::EngineState) -> Config {
    Config {
        lang: if st.ui_language_english { 0 } else { 1 },
        theme_mode: match st.theme {
            6 => 0,
            10 => 2,
            _ => 1,
        },
        remember_layout: st.remember_last_layout,
        start_with_windows: registry::autostart_enabled(),
        start_as: match st.start_as {
            1 => 0,
            2 => 1,
            _ => 2,
        },
        default_layout: layout_reg_to_ui(st.default_layout),
        same_layout: if st.switching_mode == 1 { 0 } else { 1 },
        hide_taskbar: st.hide_language_indicator,
        direction: if st.orientation == 1 { 0 } else { 1 },
        suggestions: st.candidate_count as f32,
        show_suggestions: st.show_candidate_window,
        next_word: st.next_word_prediction,
        word_suggestions: st.suggestion_candidates,
        autocorrect: st.phonetic_autocorrect,
        fixed_height: st.fixed_height,
        bangla_font: st.use_os_default_bangla_font,
        smooth_animation: st.enable_sliding_effect,
        large_text: st.large_text,
        show_topbar: st.topbar_visible,
        dim_idle: st.enable_idle_dimming,
        dim_opacity: st.idle_opacity_percent as f32,
        dim_seconds: st.idle_time_seconds as f32,
        remember_topbar_pos: st.remember_topbar_position,
        osk_size: st.osk_size_percent as f32,
        follow_mouse: st.follow_mouse_pointer,
        reduce_animation: st.reduce_animation,
        shortcut: st.layout_shortcut as i32,
        disable_encoding: st.disable_encoding_shortcut,
        bangla_digits: st.map_numpad_to_bangla_numbers,
        set_language: st.change_locale_to_bn_bd,
        ignore_caps: st.ignore_caps_lock,
        number_keys: st.select_candidate_with_numbers,
        donate_method: 0,
        topbar_layout: topbar_reg_to_ui(st.current_layout),
    }
}

#[cfg_attr(not(windows), allow(dead_code))]
fn engine_from_config(cfg: &Config, base: &registry::EngineState) -> registry::EngineState {
    let mut st = base.clone();
    st.ui_language_english = cfg.lang == 0;
    st.theme = [6, 0, 10]
        .get(cfg.theme_mode as usize)
        .copied()
        .unwrap_or(0);
    st.remember_last_layout = cfg.remember_layout;
    st.start_as = [1, 2, 0].get(cfg.start_as as usize).copied().unwrap_or(1);
    st.default_layout = LAYOUT_UI_TO_REG
        .get(cfg.default_layout as usize)
        .copied()
        .unwrap_or(3);
    st.switching_mode = if cfg.same_layout == 0 { 1 } else { 0 };
    st.hide_language_indicator = cfg.hide_taskbar;
    st.orientation = if cfg.direction == 0 { 1 } else { 0 };
    st.candidate_count = cfg.suggestions.round() as i32;
    st.show_candidate_window = cfg.show_suggestions;
    st.next_word_prediction = cfg.next_word;
    st.suggestion_candidates = cfg.word_suggestions;
    st.phonetic_autocorrect = cfg.autocorrect;
    st.fixed_height = cfg.fixed_height;
    st.use_os_default_bangla_font = cfg.bangla_font;
    st.enable_sliding_effect = cfg.smooth_animation;
    st.large_text = cfg.large_text;
    st.topbar_visible = cfg.show_topbar;
    st.enable_idle_dimming = cfg.dim_idle;
    st.idle_opacity_percent = cfg.dim_opacity.round() as i32;
    st.idle_time_seconds = cfg.dim_seconds.round() as i32;
    st.remember_topbar_position = cfg.remember_topbar_pos;
    st.osk_size_percent = cfg.osk_size.round() as i32;
    st.follow_mouse_pointer = cfg.follow_mouse;
    st.reduce_animation = cfg.reduce_animation;
    st.layout_shortcut = cfg.shortcut.clamp(0, 9) as u32;
    st.disable_encoding_shortcut = cfg.disable_encoding;
    st.map_numpad_to_bangla_numbers = cfg.bangla_digits;
    st.change_locale_to_bn_bd = cfg.set_language;
    st.ignore_caps_lock = cfg.ignore_caps;
    st.select_candidate_with_numbers = cfg.number_keys;
    st
}

/// Load real settings: registry on Windows, JSON fallback elsewhere.
fn load_real() -> (Config, String) {
    #[cfg(windows)]
    {
        match registry::load() {
            Ok(st) => (
                config_from_engine(&st),
                "Settings loaded from Suborno (registry)".into(),
            ),
            Err(e) => (
                load_config(),
                format!("Registry load failed ({e}); using local config"),
            ),
        }
    }
    #[cfg(not(windows))]
    {
        (
            load_config(),
            format!("Settings loaded from {}", config_path().display()),
        )
    }
}

/// Save real settings: registry + autostart on Windows (engine reloads
/// via the change broadcast), JSON fallback elsewhere.
fn save_real(cfg: &Config) -> Result<String, String> {
    #[cfg(windows)]
    {
        let base = registry::load().unwrap_or_default();
        let st = engine_from_config(cfg, &base);
        registry::save(&st)?;
        registry::set_autostart(cfg.start_with_windows)?;
        // Keep the JSON mirror for export/debug parity.
        let _ = save_config(cfg);
        Ok("Saved - keyboard settings updated".into())
    }
    #[cfg(not(windows))]
    {
        save_config(cfg).map(|p| format!("Saved to {}", p.display()))
    }
}

fn apply(ui: &SettingsWindow, c: &Config) {
    ui.set_lang(c.lang);
    ui.set_remember_layout(c.remember_layout);
    ui.set_start_with_windows(c.start_with_windows);
    ui.set_start_as(c.start_as);
    ui.set_default_layout(c.default_layout);
    ui.set_same_layout(c.same_layout);
    ui.set_hide_taskbar(c.hide_taskbar);
    ui.set_direction(c.direction);
    ui.set_suggestions(c.suggestions);
    ui.set_show_suggestions(c.show_suggestions);
    ui.set_next_word(c.next_word);
    ui.set_word_suggestions(c.word_suggestions);
    ui.set_autocorrect(c.autocorrect);
    ui.set_fixed_height(c.fixed_height);
    ui.set_bangla_font(c.bangla_font);
    ui.set_smooth_animation(c.smooth_animation);
    ui.set_large_text(c.large_text);
    ui.set_show_topbar(c.show_topbar);
    ui.set_dim_idle(c.dim_idle);
    ui.set_dim_opacity(c.dim_opacity);
    ui.set_dim_seconds(c.dim_seconds);
    ui.set_remember_topbar_pos(c.remember_topbar_pos);
    ui.set_osk_size(c.osk_size);
    ui.set_follow_mouse(c.follow_mouse);
    ui.set_reduce_animation(c.reduce_animation);
    ui.set_shortcut(c.shortcut);
    ui.set_disable_encoding(c.disable_encoding);
    ui.set_bangla_digits(c.bangla_digits);
    ui.set_set_language(c.set_language);
    ui.set_ignore_caps(c.ignore_caps);
    ui.set_number_keys(c.number_keys);
    ui.set_donate_method(c.donate_method);
    ui.global::<Theme>().set_mode(c.theme_mode);
}

fn read(ui: &SettingsWindow, base: &Config) -> Config {
    Config {
        lang: ui.get_lang(),
        theme_mode: ui.global::<Theme>().get_mode(),
        remember_layout: ui.get_remember_layout(),
        start_with_windows: ui.get_start_with_windows(),
        start_as: ui.get_start_as(),
        default_layout: ui.get_default_layout(),
        same_layout: ui.get_same_layout(),
        hide_taskbar: ui.get_hide_taskbar(),
        direction: ui.get_direction(),
        suggestions: ui.get_suggestions().round(),
        show_suggestions: ui.get_show_suggestions(),
        next_word: ui.get_next_word(),
        word_suggestions: ui.get_word_suggestions(),
        autocorrect: ui.get_autocorrect(),
        fixed_height: ui.get_fixed_height(),
        bangla_font: ui.get_bangla_font(),
        smooth_animation: ui.get_smooth_animation(),
        large_text: ui.get_large_text(),
        show_topbar: ui.get_show_topbar(),
        dim_idle: ui.get_dim_idle(),
        dim_opacity: ui.get_dim_opacity().round(),
        dim_seconds: ui.get_dim_seconds().round(),
        remember_topbar_pos: ui.get_remember_topbar_pos(),
        osk_size: ui.get_osk_size().round(),
        follow_mouse: ui.get_follow_mouse(),
        reduce_animation: ui.get_reduce_animation(),
        shortcut: ui.get_shortcut(),
        disable_encoding: ui.get_disable_encoding(),
        bangla_digits: ui.get_bangla_digits(),
        set_language: ui.get_set_language(),
        ignore_caps: ui.get_ignore_caps(),
        number_keys: ui.get_number_keys(),
        donate_method: ui.get_donate_method(),
        topbar_layout: base.topbar_layout,
    }
}

fn open_target(target: &str) -> Result<(), String> {
    #[cfg(windows)]
    let mut cmd = {
        let mut c = std::process::Command::new("cmd");
        c.args(["/C", "start", "", target]);
        c
    };
    #[cfg(not(windows))]
    let mut cmd = {
        let mut c = std::process::Command::new("xdg-open");
        c.arg(target);
        c
    };
    cmd.spawn().map(|_| ()).map_err(|e| e.to_string())
}

fn copy_to_clipboard(text: &str) -> Result<(), String> {
    let mut cb = arboard::Clipboard::new().map_err(|e| e.to_string())?;
    cb.set_text(text.to_string()).map_err(|e| e.to_string())
}

fn word_file(name: &str) -> PathBuf {
    config_dir().join(name)
}

fn ensure_word_file(name: &str) -> PathBuf {
    let p = word_file(name);
    if let Some(parent) = p.parent() {
        let _ = std::fs::create_dir_all(parent);
    }
    if !p.exists() {
        let _ = std::fs::write(&p, "");
    }
    p
}

/// Real update check against the same GitHub repo the host uses
/// (apps/desktop/main.cpp StartUpdateCheckAsync). Uses the curl.exe
/// bundled with Windows 10/11; offline is reported, never faked.
fn check_for_update() -> String {
    let output = std::process::Command::new("curl")
        .args([
            "-s",
            "--max-time",
            "8",
            "-H",
            "Accept: application/vnd.github+json",
            "https://api.github.com/repos/jubayerhossaindev/banglaime/releases/latest",
        ])
        .output();
    match output {
        Ok(out) if out.status.success() => {
            let body = String::from_utf8_lossy(&out.stdout);
            match serde_json::from_str::<serde_json::Value>(&body)
                .ok()
                .and_then(|v| {
                    v.get("tag_name")
                        .and_then(|t| t.as_str())
                        .map(str::to_string)
                }) {
                Some(tag) => {
                    let latest = tag.trim_start_matches('v');
                    if latest == VERSION {
                        format!("Suborno is up to date ({VERSION})")
                    } else {
                        format!("Update available: {latest} (you have {VERSION})")
                    }
                }
                None => format!("No release published yet - you have {VERSION}"),
            }
        }
        _ => format!("Could not check for updates (offline?) - you have {VERSION}"),
    }
}

fn wire_installer(win: &InstallerWindow) {
    let weak = win.as_weak();
    win.on_cancel(move || {
        if let Some(w) = weak.upgrade() {
            let _ = w.hide();
        }
    });
    let weak = win.as_weak();
    win.on_finish(move || {
        if let Some(w) = weak.upgrade() {
            let _ = w.hide();
        }
    });
}

fn run_settings() -> Result<(), slint::PlatformError> {
    let ui = SettingsWindow::new()?;
    let (initial, load_note) = load_real();
    let snapshot = Rc::new(RefCell::new(initial));
    apply(&ui, &snapshot.borrow());
    ui.set_status(load_note.into());

    // Save: persist everything, confirm in status bar.
    {
        let weak = ui.as_weak();
        let snapshot = snapshot.clone();
        ui.on_save(move || {
            if let Some(ui) = weak.upgrade() {
                let cfg = read(&ui, &snapshot.borrow());
                match save_real(&cfg) {
                    Ok(note) => {
                        *snapshot.borrow_mut() = cfg;
                        ui.set_status(note.into());
                    }
                    Err(e) => ui.set_status(format!("Save failed: {e}").into()),
                }
            }
        });
    }
    // Cancel: revert every control to the last saved snapshot.
    {
        let weak = ui.as_weak();
        let snapshot = snapshot.clone();
        ui.on_cancel(move || {
            if let Some(ui) = weak.upgrade() {
                apply(&ui, &snapshot.borrow());
                ui.set_status("Changes cancelled - reverted to saved settings".into());
            }
        });
    }
    // All buttons.
    let welcome: Rc<RefCell<Option<InstallerWindow>>> = Rc::new(RefCell::new(None));
    {
        let weak = ui.as_weak();
        let snapshot = snapshot.clone();
        ui.on_action(move |name| {
            let Some(ui) = weak.upgrade() else { return };
            let set = |s: String| ui.set_status(s.into());
            match name.as_str() {
                "taskbar-settings" => match open_target("ms-settings:taskbar") {
                    Ok(()) => set("Opened Windows Taskbar settings".into()),
                    Err(e) => set(format!("Could not open Taskbar settings: {e}")),
                },
                "show-welcome" => {
                    let mut slot = welcome.borrow_mut();
                    if slot.is_none() {
                        match InstallerWindow::new() {
                            Ok(w) => { wire_installer(&w); *slot = Some(w); }
                            Err(e) => { set(format!("Welcome failed: {e}")); return; }
                        }
                    }
                    if let Some(w) = slot.as_ref() {
                        w.set_step(0);
                        let _ = w.show();
                        set("Welcome window opened".into());
                    }
                }
                "reset-all" => {
                    apply(&ui, &Config::default());
                    set("All settings reset to defaults - press Save to keep".into());
                }
                "export" => {
                    let cfg = read(&ui, &snapshot.borrow());
                    match rfd::FileDialog::new()
                        .set_file_name("suborno-settings.json")
                        .add_filter("JSON", &["json"])
                        .save_file()
                    {
                        Some(path) => {
                            let json = match serde_json::to_string_pretty(&cfg) {
                                Ok(j) => j,
                                Err(e) => { set(format!("Export failed: {e}")); return; }
                            };
                            match std::fs::write(&path, json) {
                                Ok(()) => set(format!("Exported to {}", path.display())),
                                Err(e) => set(format!("Export failed: {e}")),
                            }
                        }
                        None => set("Export cancelled".into()),
                    }
                }
                "import" => {
                    match rfd::FileDialog::new().add_filter("JSON", &["json"]).pick_file() {
                        Some(path) => {
                            match std::fs::read_to_string(&path)
                                .map_err(|e| e.to_string())
                                .and_then(|s| serde_json::from_str::<Config>(&s).map_err(|e| e.to_string()))
                            {
                                Ok(cfg) => {
                                    apply(&ui, &cfg);
                                    set(format!("Imported from {} - press Save to keep", path.display()));
                                }
                                Err(e) => set(format!("Import failed: {e}")),
                            }
                        }
                        None => set("Import cancelled".into()),
                    }
                }
                "update-now" => {
                    ui.set_update_text("Checking for updates...".into());
                    set("Checking for updates...".into());
                    let weak = ui.as_weak();
                    std::thread::spawn(move || {
                        let note = check_for_update();
                        let _ = slint::invoke_from_event_loop(move || {
                            if let Some(ui) = weak.upgrade() {
                                ui.set_update_text(note.clone().into());
                                ui.set_status(note.into());
                            }
                        });
                    });
                }
                "view-learnt" => {
                    let p = ensure_word_file("learnt_words.tsv");
                    let count = std::fs::read_to_string(&p)
                        .map(|s| s.lines().filter(|l| !l.trim().is_empty()).count())
                        .unwrap_or(0);
                    let _ = open_target(&p.to_string_lossy());
                    set(format!("{count} learnt word(s) in {}", p.display()));
                }
                "clear-learnt" => {
                    let p = ensure_word_file("learnt_words.tsv");
                    match std::fs::write(&p, "")
                        .map_err(|e| e.to_string())
                        .and_then(|()| registry::bump_revision("LearntWordsClearRevision"))
                    {
                        Ok(()) => set("Learnt words cleared".into()),
                        Err(e) => set(format!("Clear failed: {e}")),
                    }
                }
                "clear-choices" => {
                    let p = ensure_word_file("learnt_choices.tsv");
                    match std::fs::write(&p, "")
                        .map_err(|e| e.to_string())
                        .and_then(|()| registry::bump_revision("LearntChoicesRevision"))
                    {
                        Ok(()) => set("Suggestion choices cleared".into()),
                        Err(e) => set(format!("Clear failed: {e}")),
                    }
                }
                "copy-report" => {
                    let cfg = read(&ui, &snapshot.borrow());
                    let report = format!(
                        "Suborno bug report\nVersion: {VERSION}\nLayout: {}\nTheme mode: {}\nSuggestions: {}\nOS: {}",
                        ["Avro Phonetic", "Borno Phonetic", "Khipro", "Jatiya", "Provat"]
                            .get(cfg.default_layout as usize).unwrap_or(&"Avro Phonetic"),
                        cfg.theme_mode, cfg.suggestions, std::env::consts::OS
                    );
                    match copy_to_clipboard(&report) {
                        Ok(()) => set("Bug report copied to clipboard".into()),
                        Err(e) => set(format!("Copy failed: {e}")),
                    }
                }
                "open-email" => {
                    let url = format!("mailto:{CONTACT_EMAIL}?subject=Suborno%20bug%20report");
                    match open_target(&url) {
                        Ok(()) => set(format!("Opened email to {CONTACT_EMAIL}")),
                        Err(e) => set(format!("Could not open email: {e}")),
                    }
                }
                "guide-pdf" => {
                    let candidates = [
                        PathBuf::from("docs/Suborno-Guide.pdf"),
                        PathBuf::from("docs/guide/Suborno-Guide.pdf"),
                        PathBuf::from("../../docs/guide/Suborno-Guide.pdf"),
                    ];
                    match candidates.iter().find(|p| p.exists()) {
                        Some(p) => {
                            let _ = open_target(&p.to_string_lossy());
                            set(format!("Opened guide: {}", p.display()));
                        }
                        None => {
                            let _ = open_target("https://github.com/jubayerhossaingalaxy/banglaime-slint/blob/main/docs/guide/Suborno-Guide.pdf");
                            set("Opened guide PDF online".into());
                        }
                    }
                }
                "facebook" => match open_target(FACEBOOK_URL) {
                    Ok(()) => set("Opened Facebook page".into()),
                    Err(e) => set(format!("Could not open Facebook: {e}")),
                },
                "copy-number" => {
                    let method = ["bKash", "Nagad", "Rocket"]
                        .get(ui.get_donate_method() as usize).unwrap_or(&"bKash");
                    match copy_to_clipboard(DONATE_NUMBER) {
                        Ok(()) => set(format!("{method} number {DONATE_NUMBER} copied")),
                        Err(e) => set(format!("Copy failed: {e}")),
                    }
                }
                other => set(format!("Unknown action: {other}")),
            }
        });
    }
    ui.run()
}

fn run_installer(step: i32) -> Result<(), slint::PlatformError> {
    let win = InstallerWindow::new()?;
    win.set_step(step);
    wire_installer(&win);
    win.run()
}

fn run_topbar() -> Result<(), slint::PlatformError> {
    let bar = TopBar::new()?;
    let (cfg, _) = load_real();
    bar.set_layout(cfg.topbar_layout);
    bar.set_lang(cfg.lang);
    bar.global::<Theme>().set_mode(cfg.theme_mode);
    bar.on_layout_changed(move |i| {
        // Real engine state: CurrentLayout + ImeEnabled in the registry,
        // broadcast so every app's TSF thread switches layout.
        #[cfg(windows)]
        {
            if let Ok(mut st) = registry::load() {
                st.current_layout = TOPBAR_UI_TO_REG.get(i as usize).copied().unwrap_or(3);
                st.ime_enabled = true;
                let _ = registry::save(&st);
            }
        }
        let mut cfg = load_config();
        cfg.topbar_layout = i;
        let _ = save_config(&cfg);
    });
    let settings: Rc<RefCell<Option<SettingsWindow>>> = Rc::new(RefCell::new(None));
    bar.on_open_settings(move || {
        let mut slot = settings.borrow_mut();
        if slot.is_none() {
            if let Ok(ui) = SettingsWindow::new() {
                apply(&ui, &load_real().0);
                *slot = Some(ui);
            }
        }
        if let Some(ui) = slot.as_ref() {
            let _ = ui.show();
        }
    });
    bar.run()
}

fn main() -> Result<(), slint::PlatformError> {
    let args: Vec<String> = std::env::args().collect();
    if args.iter().any(|a| a == "--installer") {
        run_installer(0)
    } else if args.iter().any(|a| a == "--update") {
        run_installer(6)
    } else if args.iter().any(|a| a == "--uptodate") {
        run_installer(7)
    } else if args.iter().any(|a| a == "--uninstall") {
        run_installer(8)
    } else if args.iter().any(|a| a == "--topbar") {
        run_topbar()
    } else if args.iter().any(|a| a == "--candidate") {
        CandidateWindow::new()?.run()
    } else {
        run_settings()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn config_roundtrip_json() {
        let cfg = Config {
            lang: 1,
            theme_mode: 1,
            suggestions: 6.0,
            donate_method: 2,
            remember_layout: false,
            ..Config::default()
        };
        let json = serde_json::to_string(&cfg).unwrap();
        let back: Config = serde_json::from_str(&json).unwrap();
        assert_eq!(cfg, back);
    }

    #[test]
    fn defaults_match_inventory() {
        let cfg = Config::default();
        assert_eq!(cfg.suggestions, 3.0);
        assert_eq!(cfg.dim_opacity, 70.0);
        assert_eq!(cfg.dim_seconds, 10.0);
        assert_eq!(cfg.shortcut, 4); // F10
        assert!(cfg.remember_layout && cfg.start_with_windows);
        assert!(!cfg.hide_taskbar);
    }

    #[test]
    fn partial_json_uses_defaults() {
        let cfg: Config = serde_json::from_str(r#"{"lang":1}"#).unwrap();
        assert_eq!(cfg.lang, 1);
        assert_eq!(cfg.suggestions, 3.0);
    }

    #[test]
    fn engine_mapping_roundtrip() {
        let cfg = Config {
            lang: 1,
            theme_mode: 2,
            start_as: 1,
            default_layout: 3, // Jatiya
            direction: 0,
            shortcut: 6,
            ..Config::default()
        };
        let st = engine_from_config(&cfg, &registry::EngineState::default());
        assert!(!st.ui_language_english);
        assert_eq!(st.theme, 10);
        assert_eq!(st.start_as, 2);
        assert_eq!(st.default_layout, 5);
        assert_eq!(st.orientation, 1);
        assert_eq!(st.layout_shortcut, 6);
        let back = config_from_engine(&st);
        assert_eq!(back.lang, 1);
        assert_eq!(back.theme_mode, 2);
        assert_eq!(back.default_layout, 3);
        assert_eq!(back.direction, 0);
    }

    #[test]
    fn save_and_load_file() {
        let dir = std::env::temp_dir().join(format!("suborno-test-{}", std::process::id()));
        std::env::set_var("SUBORNO_CONFIG_DIR", &dir);
        let cfg = Config {
            donate_method: 1,
            dim_opacity: 55.0,
            ..Config::default()
        };
        save_config(&cfg).unwrap();
        let back = load_config();
        assert_eq!(back.donate_method, 1);
        assert_eq!(back.dim_opacity, 55.0);
        let _ = std::fs::remove_dir_all(&dir);
    }
}
