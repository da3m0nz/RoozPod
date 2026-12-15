//! Settings, saved as JSON in the app's config folder.
use serde::{Deserialize, Serialize};
use tauri::{AppHandle, Manager};

#[derive(Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct Settings {
    /// The engine's display mask: calendars, event groups, holidays, sky, fun lists.
    pub mask: u32,
    /// 0 follows the system, 1 light, 2 dark.
    pub appearance: u8,
    /// Ctrl+Alt+R and Ctrl+Alt+Shift+R.
    pub hotkeys: bool,
    /// The full window's size, in logical pixels.
    pub full_size: (f64, f64),
    /// The full window's last page.
    pub page: String,
    /// Your city (an index into roozpod_core::CITIES): the first clock, the weather and prayer times.
    pub city: usize,
    /// The second and third clocks: a city index + 1, or 0 for none.
    pub clocks: [usize; 2],
    pub show_clocks: bool,
    /// Prayer times: another city (index + 1, 0 for your city), the method, and Hanafi asr.
    pub prayer_city: usize,
    pub method: usize,
    pub hanafi: bool,
}

impl Default for Settings {
    fn default() -> Self {
        Settings { mask: roozpod_core::ALL_OPTIONS, appearance: 0, hotkeys: true, full_size: (crate::FULL_WIDTH, crate::FULL_HEIGHT), page: "month".into(), city: 0, clocks: [0, 0], show_clocks: true, prayer_city: 0, method: 0, hanafi: false }
    }
}

impl Settings {
    fn path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_config_dir().ok().map(|d| d.join("settings.json")) }

    /// The saved settings; on the first start, RoozPod 1's.
    pub fn load(app: &AppHandle) -> Settings {
        let saved: Option<Settings> = Self::path(app).and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice(&b).ok());
        let mut s = match saved {
            Some(s) => s,
            None => {
                let mut s = Settings::default();
                if let Some(old) = crate::v1::Old::open() { old.settings(&mut s); }
                s.save(app);
                s
            }
        };
        s.mask &= roozpod_core::PREF_MASK;
        let n = roozpod_core::CITIES.len();
        if s.city >= n { s.city = 0; }
        for c in s.clocks.iter_mut() { if *c > n { *c = 0; } }
        if s.prayer_city > n { s.prayer_city = 0; }
        if s.method >= roozpod_core::geo::METHODS.len() { s.method = 0; }
        s
    }

    pub fn save(&self, app: &AppHandle) {
        let Some(p) = Self::path(app) else { return };
        if let Some(d) = p.parent() { let _ = std::fs::create_dir_all(d); }
        if let Ok(b) = serde_json::to_vec_pretty(self) {
            let tmp = p.with_extension("tmp");
            if std::fs::write(&tmp, b).is_ok() { let _ = std::fs::rename(tmp, p); }
        }
    }

    /// Whether the Windows taskbar is dark (it follows the system theme, not the apps' one).
    pub fn taskbar_dark(&self) -> bool {
        #[cfg(windows)]
        {
            use winreg::{enums::HKEY_CURRENT_USER, RegKey};
            let key = RegKey::predef(HKEY_CURRENT_USER).open_subkey(r"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize");
            return key.and_then(|k| k.get_value::<u32, _>("SystemUsesLightTheme")).map(|v| v == 0).unwrap_or(true);
        }
        #[allow(unreachable_code)]
        false
    }
}
