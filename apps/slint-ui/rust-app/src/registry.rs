// Real Suborno SettingsStore access (Windows registry), mirroring
// src/platform/windows/tsf/SettingsStore.cpp exactly:
//   HKCU\Software\Suborno, one DWORD per field (EnabledLayouts is a
//   comma-separated REG_SZ), SettingsRevision seqlock protocol
//   (odd = writing, even = stable, +2 per published Save), writer
//   serialized with the named mutex Local\SubornoIME_SettingsStoreWriter,
//   and NotifySettingsChanged broadcast after Save so the TSF engine in
//   every app reloads. On non-Windows this module is inert and the UI
//   falls back to its JSON config (development only).

/// Every persisted SettingsState field (core/common/Types.h defaults).
#[derive(Clone, Debug, PartialEq)]
pub struct EngineState {
    pub current_layout: u32,
    pub typing_style: u32,
    pub phonetic_autocorrect: bool,
    pub ime_enabled: bool,
    pub enabled_layouts: String,
    pub remember_last_layout: bool,
    pub hide_language_indicator: bool,
    pub start_as: u32,
    pub switching_mode: u32,
    pub theme: u32,
    pub show_candidate_window: bool,
    pub next_word_prediction: bool,
    pub suggestion_candidates: bool,
    pub orientation: u32,
    pub fixed_height: bool,
    pub use_os_default_bangla_font: bool,
    pub enable_sliding_effect: bool,
    pub follow_mouse_pointer: bool,
    pub remember_topbar_position: bool,
    pub topbar_visible: bool,
    pub topbar_x: i32,
    pub topbar_y: i32,
    pub enable_idle_dimming: bool,
    pub idle_opacity_percent: i32,
    pub idle_time_seconds: i32,
    pub layout_shortcut: u32,
    pub disable_encoding_shortcut: bool,
    pub map_numpad_to_bangla_numbers: bool,
    pub change_locale_to_bn_bd: bool,
    pub ignore_caps_lock: bool,
    pub select_candidate_with_numbers: bool,
    pub default_layout: u32,
    pub candidate_count: i32,
    pub osk_size_percent: i32,
    pub large_text: bool,
    pub reduce_animation: bool,
    pub ui_language_english: bool,
}

impl Default for EngineState {
    fn default() -> Self {
        Self {
            current_layout: 3, // AvroPhonetic
            typing_style: 0,
            phonetic_autocorrect: true,
            ime_enabled: true,
            enabled_layouts: "3,2,5,6".into(),
            remember_last_layout: true,
            hide_language_indicator: false,
            start_as: 1, // English
            switching_mode: 1,
            theme: 0, // Default (Dark)
            show_candidate_window: true,
            next_word_prediction: true,
            suggestion_candidates: true,
            orientation: 0,
            fixed_height: false,
            use_os_default_bangla_font: true,
            enable_sliding_effect: true,
            follow_mouse_pointer: true,
            remember_topbar_position: true,
            topbar_visible: true,
            topbar_x: -1,
            topbar_y: -1,
            enable_idle_dimming: true,
            idle_opacity_percent: 70,
            idle_time_seconds: 10,
            layout_shortcut: 4, // F10
            disable_encoding_shortcut: false,
            map_numpad_to_bangla_numbers: true,
            change_locale_to_bn_bd: true,
            ignore_caps_lock: false,
            select_candidate_with_numbers: true,
            default_layout: 3,
            candidate_count: 3,
            osk_size_percent: 100,
            large_text: false,
            reduce_animation: false,
            ui_language_english: true,
        }
    }
}

impl EngineState {
    /// ClampSettings() from Types.h, for the fields this UI can set.
    pub fn clamp(&mut self) {
        if self.current_layout == 1 {
            self.current_layout = 3; // Borno migrates to Avro
        }
        if ![2, 3, 5, 6].contains(&self.current_layout) {
            self.current_layout = 3;
        }
        if ![2, 3, 5, 6].contains(&self.default_layout) {
            self.default_layout = 3;
        }
        if self.start_as > 2 {
            self.start_as = 0;
        }
        self.switching_mode = 1; // Global, always (ClampSettings)
        if self.theme > 10 {
            self.theme = 0;
        }
        // Legacy theme migration (MigrateTheme): Cream/Mist/Pearl -> Light,
        // the rest -> Dark. Offered values 0/6/10 pass through.
        self.theme = match self.theme {
            0 | 6 | 10 => self.theme,
            4 | 7 | 8 => 6,
            _ => 0,
        };
        if self.orientation > 1 {
            self.orientation = 0;
        }
        if self.layout_shortcut > 9 {
            self.layout_shortcut = 4;
        }
        self.idle_opacity_percent = self.idle_opacity_percent.clamp(70, 100);
        self.idle_time_seconds = self.idle_time_seconds.clamp(1, 60);
        self.candidate_count = 3; // free tier (ClampSettings)
        self.osk_size_percent = self.osk_size_percent.clamp(75, 150);
        if self.enabled_layouts.trim().is_empty() {
            self.enabled_layouts = "3".into();
        }
    }

    fn dword_entries(&self) -> Vec<(&'static str, u32)> {
        let b = |v: bool| u32::from(v);
        vec![
            ("PhoneticCorrection", b(self.phonetic_autocorrect)),
            ("TypingStyle", self.typing_style),
            ("ImeEnabled", b(self.ime_enabled)),
            ("CurrentLayout", self.current_layout),
            ("RememberLastLayout", b(self.remember_last_layout)),
            (
                "HideLanguageIndicatorOptIn",
                b(self.hide_language_indicator),
            ),
            ("StartAs", self.start_as),
            ("SwitchingMode", self.switching_mode),
            ("Theme", self.theme),
            ("ShowCandidateWindow", b(self.show_candidate_window)),
            ("NextWordPrediction", b(self.next_word_prediction)),
            ("SuggestionCandidates", b(self.suggestion_candidates)),
            ("Orientation", self.orientation),
            ("FixedHeight", b(self.fixed_height)),
            ("UseOsDefaultBanglaFont", b(self.use_os_default_bangla_font)),
            ("EnableSlidingEffect", b(self.enable_sliding_effect)),
            ("FollowMousePointer", b(self.follow_mouse_pointer)),
            ("RememberTopbarPosition", b(self.remember_topbar_position)),
            ("TopbarVisible", b(self.topbar_visible)),
            ("TopbarX", self.topbar_x as u32),
            ("TopbarY", self.topbar_y as u32),
            ("EnableIdleDimming", b(self.enable_idle_dimming)),
            ("IdleOpacityPercent", self.idle_opacity_percent as u32),
            ("IdleTimeSeconds", self.idle_time_seconds as u32),
            ("LayoutShortcut", self.layout_shortcut),
            ("DisableEncodingShortcut", b(self.disable_encoding_shortcut)),
            (
                "MapNumpadToBanglaNumbers",
                b(self.map_numpad_to_bangla_numbers),
            ),
            ("ChangeLocaleToBnBD", b(self.change_locale_to_bn_bd)),
            ("IgnoreCapsLock", b(self.ignore_caps_lock)),
            (
                "SelectCandidateWithNumbers",
                b(self.select_candidate_with_numbers),
            ),
            ("DefaultLayout", self.default_layout),
            ("CandidateCount", self.candidate_count as u32),
            ("OskSizePercent", self.osk_size_percent as u32),
            ("LargeText", b(self.large_text)),
            ("ReduceAnimation", b(self.reduce_animation)),
            ("UiLanguageEnglish", b(self.ui_language_english)),
        ]
    }
}

#[cfg(windows)]
mod win {
    use super::EngineState;
    use std::ffi::OsStr;
    use std::os::windows::ffi::OsStrExt;

    type Hkey = *mut core::ffi::c_void;
    const HKCU: Hkey = 0x8000_0001usize as Hkey;
    const KEY_READ: u32 = 0x2_0019;
    const KEY_WRITE: u32 = 0x2_0006;
    const REG_SZ: u32 = 1;
    const REG_DWORD: u32 = 4;
    const ERROR_SUCCESS: i32 = 0;
    const ERROR_FILE_NOT_FOUND: i32 = 2;
    const WAIT_OBJECT_0: u32 = 0;
    const WAIT_ABANDONED: u32 = 0x80;
    const HWND_BROADCAST: *mut core::ffi::c_void = 0xffffusize as *mut core::ffi::c_void;
    const HWND_MESSAGE: *mut core::ffi::c_void = (-3isize) as *mut core::ffi::c_void;

    #[link(name = "advapi32")]
    extern "system" {
        fn RegCreateKeyExW(
            key: Hkey,
            sub: *const u16,
            reserved: u32,
            class: *const u16,
            options: u32,
            access: u32,
            security: *const core::ffi::c_void,
            result: *mut Hkey,
            disposition: *mut u32,
        ) -> i32;
        fn RegOpenKeyExW(
            key: Hkey,
            sub: *const u16,
            options: u32,
            access: u32,
            result: *mut Hkey,
        ) -> i32;
        fn RegQueryValueExW(
            key: Hkey,
            name: *const u16,
            reserved: *mut u32,
            ty: *mut u32,
            data: *mut u8,
            size: *mut u32,
        ) -> i32;
        fn RegSetValueExW(
            key: Hkey,
            name: *const u16,
            reserved: u32,
            ty: u32,
            data: *const u8,
            size: u32,
        ) -> i32;
        fn RegDeleteValueW(key: Hkey, name: *const u16) -> i32;
        fn RegCloseKey(key: Hkey) -> i32;
    }
    #[link(name = "kernel32")]
    extern "system" {
        fn CreateMutexW(
            security: *const core::ffi::c_void,
            initial_owner: i32,
            name: *const u16,
        ) -> *mut core::ffi::c_void;
        fn WaitForSingleObject(handle: *mut core::ffi::c_void, ms: u32) -> u32;
        fn ReleaseMutex(handle: *mut core::ffi::c_void) -> i32;
        fn CloseHandle(handle: *mut core::ffi::c_void) -> i32;
        fn GetModuleFileNameW(module: *mut core::ffi::c_void, buf: *mut u16, size: u32) -> u32;
    }
    #[link(name = "user32")]
    extern "system" {
        fn RegisterWindowMessageW(name: *const u16) -> u32;
        fn SendNotifyMessageW(
            hwnd: *mut core::ffi::c_void,
            msg: u32,
            wparam: usize,
            lparam: isize,
        ) -> i32;
        fn FindWindowExW(
            parent: *mut core::ffi::c_void,
            child_after: *mut core::ffi::c_void,
            class: *const u16,
            title: *const u16,
        ) -> *mut core::ffi::c_void;
        fn PostMessageW(
            hwnd: *mut core::ffi::c_void,
            msg: u32,
            wparam: usize,
            lparam: isize,
        ) -> i32;
    }

    fn wide(s: &str) -> Vec<u16> {
        OsStr::new(s).encode_wide().chain([0]).collect()
    }

    struct Key(Hkey);
    impl Drop for Key {
        fn drop(&mut self) {
            if !self.0.is_null() {
                // SAFETY: handle from RegCreate/OpenKeyExW, closed once.
                unsafe { RegCloseKey(self.0) };
            }
        }
    }

    fn open_key(path: &str, access: u32, create: bool) -> Result<Key, String> {
        let mut handle: Hkey = std::ptr::null_mut();
        let sub = wide(path);
        // SAFETY: valid NUL-terminated wide strings; handle out-param.
        let rc = unsafe {
            if create {
                RegCreateKeyExW(
                    HKCU,
                    sub.as_ptr(),
                    0,
                    std::ptr::null(),
                    0,
                    access,
                    std::ptr::null(),
                    &mut handle,
                    std::ptr::null_mut(),
                )
            } else {
                RegOpenKeyExW(HKCU, sub.as_ptr(), 0, access, &mut handle)
            }
        };
        if rc == ERROR_SUCCESS && !handle.is_null() {
            Ok(Key(handle))
        } else {
            Err(format!("registry open {path} failed (error {rc})"))
        }
    }

    fn query_dword(key: &Key, name: &str) -> Option<u32> {
        let mut ty = 0u32;
        let mut value = 0u32;
        let mut size = 4u32;
        let wname = wide(name);
        // SAFETY: 4-byte buffer for a DWORD value.
        let rc = unsafe {
            RegQueryValueExW(
                key.0,
                wname.as_ptr(),
                std::ptr::null_mut(),
                &mut ty,
                (&mut value as *mut u32).cast::<u8>(),
                &mut size,
            )
        };
        (rc == ERROR_SUCCESS && ty == REG_DWORD && size == 4).then_some(value)
    }

    fn query_string(key: &Key, name: &str) -> Option<String> {
        let wname = wide(name);
        let mut ty = 0u32;
        let mut size = 0u32;
        // SAFETY: size probe with null data pointer, then exact buffer.
        let rc = unsafe {
            RegQueryValueExW(
                key.0,
                wname.as_ptr(),
                std::ptr::null_mut(),
                &mut ty,
                std::ptr::null_mut(),
                &mut size,
            )
        };
        if rc != ERROR_SUCCESS || ty != REG_SZ || size == 0 || size > 8192 {
            return None;
        }
        let mut buf = vec![0u16; (size as usize).div_ceil(2)];
        let rc = unsafe {
            RegQueryValueExW(
                key.0,
                wname.as_ptr(),
                std::ptr::null_mut(),
                &mut ty,
                buf.as_mut_ptr().cast::<u8>(),
                &mut size,
            )
        };
        if rc != ERROR_SUCCESS {
            return None;
        }
        while buf.last() == Some(&0) {
            buf.pop();
        }
        String::from_utf16(&buf).ok()
    }

    fn set_dword(key: &Key, name: &str, value: u32) -> Result<(), String> {
        let wname = wide(name);
        // SAFETY: 4-byte DWORD payload.
        let rc = unsafe {
            RegSetValueExW(
                key.0,
                wname.as_ptr(),
                0,
                REG_DWORD,
                (&value as *const u32).cast::<u8>(),
                4,
            )
        };
        if rc == ERROR_SUCCESS {
            Ok(())
        } else {
            Err(format!("registry write {name} failed (error {rc})"))
        }
    }

    fn set_string(key: &Key, name: &str, value: &str) -> Result<(), String> {
        let wname = wide(name);
        let wvalue = wide(value);
        let bytes = (wvalue.len() * 2) as u32;
        // SAFETY: wide string including NUL terminator, byte count matches.
        let rc = unsafe {
            RegSetValueExW(
                key.0,
                wname.as_ptr(),
                0,
                REG_SZ,
                wvalue.as_ptr().cast::<u8>(),
                bytes,
            )
        };
        if rc == ERROR_SUCCESS {
            Ok(())
        } else {
            Err(format!("registry write {name} failed (error {rc})"))
        }
    }

    struct WriterLock {
        mutex: *mut core::ffi::c_void,
        acquired: bool,
    }
    impl WriterLock {
        fn acquire() -> Result<Self, String> {
            let name = wide("Local\\SubornoIME_SettingsStoreWriter");
            // SAFETY: valid wide mutex name.
            let mutex = unsafe { CreateMutexW(std::ptr::null(), 0, name.as_ptr()) };
            if mutex.is_null() {
                // Same fallback as SettingsStore.cpp: proceed with the
                // revision protocol rather than failing outright.
                return Ok(Self {
                    mutex,
                    acquired: false,
                });
            }
            // SAFETY: live mutex handle, 5s bound like the C++ store.
            let wait = unsafe { WaitForSingleObject(mutex, 5000) };
            if wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED {
                Ok(Self {
                    mutex,
                    acquired: true,
                })
            } else {
                // SAFETY: closing our own handle on the timeout path.
                unsafe { CloseHandle(mutex) };
                Err("settings are being saved by another process; try again".into())
            }
        }
    }
    impl Drop for WriterLock {
        fn drop(&mut self) {
            if !self.mutex.is_null() {
                // SAFETY: handle owned by this lock; released once if held.
                unsafe {
                    if self.acquired {
                        ReleaseMutex(self.mutex);
                    }
                    CloseHandle(self.mutex);
                }
            }
        }
    }

    pub fn load() -> Result<EngineState, String> {
        // Consistent snapshot: revision -> fields -> revision, bounded
        // retry while a writer is mid-Save (SettingsStore::Load).
        for _ in 0..8 {
            let key = match open_key("Software\\Suborno", KEY_READ, false) {
                Ok(k) => k,
                Err(_) => return Ok(EngineState::default()), // fresh install
            };
            let before = query_dword(&key, "SettingsRevision");
            let mut st = EngineState::default();
            let get = |name: &str| query_dword(&key, name);
            if let Some(v) = get("CurrentLayout") {
                st.current_layout = v;
            }
            if let Some(v) = get("TypingStyle") {
                st.typing_style = v;
            }
            if let Some(v) = get("PhoneticCorrection") {
                st.phonetic_autocorrect = v != 0;
            }
            if let Some(v) = get("ImeEnabled") {
                st.ime_enabled = v != 0;
            }
            if let Some(v) = query_string(&key, "EnabledLayouts") {
                if !v.is_empty() {
                    st.enabled_layouts = v;
                }
            }
            if let Some(v) = get("RememberLastLayout") {
                st.remember_last_layout = v != 0;
            }
            if let Some(v) = get("HideLanguageIndicatorOptIn") {
                st.hide_language_indicator = v != 0;
            }
            if let Some(v) = get("StartAs") {
                st.start_as = v;
            }
            if let Some(v) = get("SwitchingMode") {
                st.switching_mode = v;
            }
            if let Some(v) = get("Theme") {
                st.theme = v;
            }
            if let Some(v) = get("ShowCandidateWindow") {
                st.show_candidate_window = v != 0;
            }
            if let Some(v) = get("NextWordPrediction") {
                st.next_word_prediction = v != 0;
            }
            if let Some(v) = get("SuggestionCandidates") {
                st.suggestion_candidates = v != 0;
            }
            if let Some(v) = get("Orientation") {
                st.orientation = v;
            }
            if let Some(v) = get("FixedHeight") {
                st.fixed_height = v != 0;
            }
            if let Some(v) = get("UseOsDefaultBanglaFont") {
                st.use_os_default_bangla_font = v != 0;
            }
            if let Some(v) = get("EnableSlidingEffect") {
                st.enable_sliding_effect = v != 0;
            }
            if let Some(v) = get("FollowMousePointer") {
                st.follow_mouse_pointer = v != 0;
            }
            if let Some(v) = get("RememberTopbarPosition") {
                st.remember_topbar_position = v != 0;
            }
            if let Some(v) = get("TopbarVisible") {
                st.topbar_visible = v != 0;
            }
            if let Some(v) = get("TopbarX") {
                st.topbar_x = v as i32;
            }
            if let Some(v) = get("TopbarY") {
                st.topbar_y = v as i32;
            }
            if let Some(v) = get("EnableIdleDimming") {
                st.enable_idle_dimming = v != 0;
            }
            if let Some(v) = get("IdleOpacityPercent") {
                st.idle_opacity_percent = v as i32;
            }
            if let Some(v) = get("IdleTimeSeconds") {
                st.idle_time_seconds = v as i32;
            }
            if let Some(v) = get("LayoutShortcut") {
                st.layout_shortcut = v;
            }
            if let Some(v) = get("DisableEncodingShortcut") {
                st.disable_encoding_shortcut = v != 0;
            }
            if let Some(v) = get("MapNumpadToBanglaNumbers") {
                st.map_numpad_to_bangla_numbers = v != 0;
            }
            if let Some(v) = get("ChangeLocaleToBnBD") {
                st.change_locale_to_bn_bd = v != 0;
            }
            if let Some(v) = get("IgnoreCapsLock") {
                st.ignore_caps_lock = v != 0;
            }
            if let Some(v) = get("SelectCandidateWithNumbers") {
                st.select_candidate_with_numbers = v != 0;
            }
            if let Some(v) = get("DefaultLayout") {
                st.default_layout = v;
            }
            if let Some(v) = get("CandidateCount") {
                st.candidate_count = v as i32;
            }
            if let Some(v) = get("OskSizePercent") {
                st.osk_size_percent = v as i32;
            }
            if let Some(v) = get("LargeText") {
                st.large_text = v != 0;
            }
            if let Some(v) = get("ReduceAnimation") {
                st.reduce_animation = v != 0;
            }
            if let Some(v) = get("UiLanguageEnglish") {
                st.ui_language_english = v != 0;
            }
            let after = query_dword(&key, "SettingsRevision");
            let consistent = before == after && before.map(|r| r % 2 == 0).unwrap_or(true);
            if consistent {
                st.clamp();
                return Ok(st);
            }
            std::thread::sleep(std::time::Duration::from_millis(5));
        }
        // Bounded fallback, same as the C++ store: never hang the UI.
        Ok(EngineState::default())
    }

    pub fn save(state: &EngineState) -> Result<(), String> {
        let mut state = state.clone();
        state.clamp();
        let _lock = WriterLock::acquire()?;
        let key = open_key("Software\\Suborno", KEY_READ | KEY_WRITE, true)?;
        let revision = query_dword(&key, "SettingsRevision").unwrap_or(0);
        // Odd begin revision first, fields, even end revision last.
        let begin = if revision % 2 == 0 {
            revision.wrapping_add(1)
        } else {
            revision.wrapping_add(2)
        };
        set_dword(&key, "SettingsRevision", begin)?;
        let mut result: Result<(), String> = Ok(());
        for (name, value) in state.dword_entries() {
            if let Err(e) = set_dword(&key, name, value) {
                result = Err(e);
                break;
            }
        }
        if result.is_ok() {
            result = set_string(&key, "EnabledLayouts", &state.enabled_layouts);
        }
        // Always publish the even end revision once the odd begin is out,
        // even after a field failure (SettingsStore::Save contract).
        let end = set_dword(&key, "SettingsRevision", begin.wrapping_add(1));
        result.and(end)?;
        notify_settings_changed();
        Ok(())
    }

    pub fn notify_settings_changed() {
        let name = wide("SubornoIME_SettingsChanged");
        // SAFETY: registered message name; broadcast + watcher walk are
        // the exact NotifySettingsChanged() delivery paths.
        unsafe {
            let msg = RegisterWindowMessageW(name.as_ptr());
            if msg == 0 {
                return;
            }
            SendNotifyMessageW(HWND_BROADCAST, msg, 0, 0);
            let class = wide("SubornoSettingsWatcherWindow");
            let mut watcher: *mut core::ffi::c_void = std::ptr::null_mut();
            for _ in 0..256 {
                watcher = FindWindowExW(HWND_MESSAGE, watcher, class.as_ptr(), std::ptr::null());
                if watcher.is_null() {
                    break;
                }
                PostMessageW(watcher, msg, 0, 0);
            }
        }
    }

    pub fn autostart_enabled() -> bool {
        match open_key(
            "Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            KEY_READ,
            false,
        ) {
            Ok(key) => query_string(&key, "SubornoIME").is_some(),
            Err(_) => false,
        }
    }

    pub fn set_autostart(enable: bool) -> Result<(), String> {
        let key = open_key(
            "Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            KEY_READ | KEY_WRITE,
            true,
        )?;
        if enable {
            let mut buf = vec![0u16; 32768];
            // SAFETY: buffer sized for the longest Windows path.
            let len = unsafe {
                GetModuleFileNameW(std::ptr::null_mut(), buf.as_mut_ptr(), buf.len() as u32)
            };
            if len == 0 || len as usize >= buf.len() {
                return Err("could not resolve this exe's path for autostart".into());
            }
            buf.truncate(len as usize);
            let exe = String::from_utf16(&buf).map_err(|e| e.to_string())?;
            set_string(&key, "SubornoIME", &format!("\"{exe}\" --tray"))?;
        } else {
            let name = wide("SubornoIME");
            // SAFETY: deleting our own Run value; absent is success.
            let rc = unsafe { RegDeleteValueW(key.0, name.as_ptr()) };
            if rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND {
                return Err(format!("autostart removal failed (error {rc})"));
            }
        }
        let settings = open_key("Software\\Suborno", KEY_READ | KEY_WRITE, true)?;
        set_dword(&settings, "AutoStartConfigured", 1)
    }

    /// Bump a learnt-store revision DWORD so TSF instances drop their
    /// in-memory learnt state (ClearLearntWords/ClearCandidateChoices).
    pub fn bump_revision(name: &str) -> Result<(), String> {
        let key = open_key("Software\\Suborno", KEY_READ | KEY_WRITE, true)?;
        let current = query_dword(&key, name).unwrap_or(0);
        set_dword(&key, name, current.wrapping_add(1))?;
        notify_settings_changed();
        Ok(())
    }
}

#[cfg(windows)]
pub use win::{autostart_enabled, bump_revision, load, save, set_autostart};

#[cfg(not(windows))]
pub fn load() -> Result<EngineState, String> {
    Err("registry settings are Windows-only".into())
}
#[cfg(not(windows))]
pub fn save(_state: &EngineState) -> Result<(), String> {
    Err("registry settings are Windows-only".into())
}
#[cfg(not(windows))]
pub fn autostart_enabled() -> bool {
    false
}
#[cfg(not(windows))]
pub fn set_autostart(_enable: bool) -> Result<(), String> {
    Err("autostart is Windows-only".into())
}
#[cfg(not(windows))]
pub fn bump_revision(_name: &str) -> Result<(), String> {
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn defaults_match_types_h() {
        let st = EngineState::default();
        assert_eq!(st.current_layout, 3);
        assert_eq!(st.candidate_count, 3);
        assert_eq!(st.idle_opacity_percent, 70);
        assert_eq!(st.layout_shortcut, 4);
        assert_eq!(st.dword_entries().len(), 36);
    }

    #[test]
    fn clamp_matches_clampsettings() {
        let mut st = EngineState {
            current_layout: 1,
            theme: 4,
            idle_opacity_percent: 20,
            candidate_count: 9,
            switching_mode: 0,
            ..EngineState::default()
        };
        st.clamp();
        assert_eq!(st.current_layout, 3);
        assert_eq!(st.theme, 6);
        assert_eq!(st.idle_opacity_percent, 70);
        assert_eq!(st.candidate_count, 3);
        assert_eq!(st.switching_mode, 1);
    }
}
