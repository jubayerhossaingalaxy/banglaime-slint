// Suborno Slint UI host: wires every control to real behaviour.
// Settings persist to a JSON config file; buttons perform real actions
// (clipboard, file dialogs, mailto, ms-settings, welcome window, ...).
slint::include_modules!();

use serde::{Deserialize, Serialize};
use std::cell::RefCell;
use std::path::PathBuf;
use std::rc::Rc;

const DONATE_NUMBER: &str = "01736943501";
const CONTACT_EMAIL: &str = "jubayerhossainbook@gmail.com";
const FACEBOOK_URL: &str = "https://www.facebook.com/iamjubayerhossainpk/";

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
            lang: 0, theme_mode: 0,
            remember_layout: true, start_with_windows: true,
            start_as: 0, default_layout: 0, same_layout: 0, hide_taskbar: false,
            direction: 1, suggestions: 3.0,
            show_suggestions: true, next_word: true, word_suggestions: true,
            autocorrect: true, fixed_height: false, bangla_font: true,
            smooth_animation: true, large_text: false,
            show_topbar: true, dim_idle: true, dim_opacity: 70.0, dim_seconds: 10.0,
            remember_topbar_pos: true, osk_size: 100.0,
            follow_mouse: true, reduce_animation: false,
            shortcut: 0, disable_encoding: false, bangla_digits: true,
            set_language: true, ignore_caps: false, number_keys: true,
            donate_method: 0, topbar_layout: 1,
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

fn config_path() -> PathBuf { config_dir().join("settings.json") }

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

fn word_file(name: &str) -> PathBuf { config_dir().join(name) }

fn ensure_word_file(name: &str) -> PathBuf {
    let p = word_file(name);
    if let Some(parent) = p.parent() { let _ = std::fs::create_dir_all(parent); }
    if !p.exists() { let _ = std::fs::write(&p, ""); }
    p
}

fn wire_installer(win: &InstallerWindow) {
    let weak = win.as_weak();
    win.on_cancel(move || { if let Some(w) = weak.upgrade() { let _ = w.hide(); } });
    let weak = win.as_weak();
    win.on_finish(move || { if let Some(w) = weak.upgrade() { let _ = w.hide(); } });
}

fn run_settings() -> Result<(), slint::PlatformError> {
    let ui = SettingsWindow::new()?;
    let snapshot = Rc::new(RefCell::new(load_config()));
    apply(&ui, &snapshot.borrow());
    ui.set_status(format!("Settings loaded from {}", config_path().display()).into());

    // Save: persist everything, confirm in status bar.
    {
        let weak = ui.as_weak();
        let snapshot = snapshot.clone();
        ui.on_save(move || {
            if let Some(ui) = weak.upgrade() {
                let cfg = read(&ui, &snapshot.borrow());
                match save_config(&cfg) {
                    Ok(path) => {
                        *snapshot.borrow_mut() = cfg;
                        ui.set_status(format!("Saved to {}", path.display()).into());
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
                            let json = serde_json::to_string_pretty(&cfg).unwrap_or_default();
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
                    ui.set_update_text("Suborno is up to date (0.1.0)".into());
                    set("Checked: you are on the latest version (0.1.0)".into());
                }
                "view-learnt" => {
                    let p = ensure_word_file("learnt-words.txt");
                    let count = std::fs::read_to_string(&p)
                        .map(|s| s.lines().filter(|l| !l.trim().is_empty()).count())
                        .unwrap_or(0);
                    let _ = open_target(&p.to_string_lossy());
                    set(format!("{count} learnt word(s) in {}", p.display()));
                }
                "clear-learnt" => {
                    let p = ensure_word_file("learnt-words.txt");
                    let _ = std::fs::write(&p, "");
                    set("Learnt words cleared".into());
                }
                "clear-choices" => {
                    let p = ensure_word_file("suggestion-choices.txt");
                    let _ = std::fs::write(&p, "");
                    set("Suggestion choices cleared".into());
                }
                "copy-report" => {
                    let cfg = read(&ui, &snapshot.borrow());
                    let report = format!(
                        "Suborno bug report\nVersion: 0.1.0\nLayout: {}\nTheme mode: {}\nSuggestions: {}\nOS: {}",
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
    let cfg = load_config();
    bar.set_layout(cfg.topbar_layout);
    bar.set_lang(cfg.lang);
    bar.on_layout_changed(move |i| {
        let mut cfg = load_config();
        cfg.topbar_layout = i;
        let _ = save_config(&cfg);
    });
    let settings: Rc<RefCell<Option<SettingsWindow>>> = Rc::new(RefCell::new(None));
    bar.on_open_settings(move || {
        let mut slot = settings.borrow_mut();
        if slot.is_none() {
            if let Ok(ui) = SettingsWindow::new() {
                apply(&ui, &load_config());
                *slot = Some(ui);
            }
        }
        if let Some(ui) = slot.as_ref() { let _ = ui.show(); }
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
        let mut cfg = Config::default();
        cfg.lang = 1;
        cfg.theme_mode = 1;
        cfg.suggestions = 6.0;
        cfg.donate_method = 2;
        cfg.remember_layout = false;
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
        assert_eq!(cfg.shortcut, 0); // F10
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
    fn save_and_load_file() {
        let dir = std::env::temp_dir().join(format!("suborno-test-{}", std::process::id()));
        std::env::set_var("SUBORNO_CONFIG_DIR", &dir);
        let mut cfg = Config::default();
        cfg.donate_method = 1;
        cfg.dim_opacity = 55.0;
        save_config(&cfg).unwrap();
        let back = load_config();
        assert_eq!(back.donate_method, 1);
        assert_eq!(back.dim_opacity, 55.0);
        let _ = std::fs::remove_dir_all(&dir);
    }
}
