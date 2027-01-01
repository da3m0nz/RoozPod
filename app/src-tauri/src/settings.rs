//! Settings, saved as JSON in the app's config folder.
use serde::{Deserialize, Serialize};
use tauri::{AppHandle, Manager};

/// The «سبک» themes (warm, neutral, cool): plain colours, no glass, no animation and no light
/// under the pointer.
pub const LITE_THEME: u8 = 8;
pub const LITE_THEMES: [u8; 3] = [8, 12, 13];
/// The highest theme number (9–11 are more «کنتراست بالا» colours).
pub const LAST_THEME: u8 = 13;

#[derive(Clone, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct Settings {
    /// The engine's display mask: calendars, event groups, holidays, sky, fun lists.
    pub mask: u32,
    /// 0 follows the system, 1 light, 2 dark.
    pub appearance: u8,
    /// The theme: 0 «فصل», 1 «ساده», 2 «فیروزه», 3 «شب», 4 «باغ», 5 «YoRHa», 6 «غروب», 7 «کنتراست بالا»,
    /// 8 «سبک», 9–11 more «کنتراست بالا» colours, 12–13 more «سبک» colours (see `lite`).
    pub theme: u8,
    /// Ctrl+Alt+R and Ctrl+Alt+Shift+R.
    pub hotkeys: bool,
    /// The small window closes when you click outside it.
    pub close_outside: bool,
    /// The full window's size in 2.0.0 (from 2.0.1 it always opens at the standard size; kept so older files read).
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
    pub prayers: bool,
    /// A quiet card at each call to prayer.
    pub adhan: bool,
    /// The weather and air quality of your city, and alerts for rain, snow, frost and unhealthy air.
    pub weather: bool,
    pub weather_alert: bool,
    /// The countdowns on «پیش رو»: keys of views::COUNTDOWN_EVENTS.
    pub countdowns: Vec<String>,
    /// Units: amounts in rials instead of tomans, temperatures in Fahrenheit.
    pub rial: bool,
    pub fahrenheit: bool,
    /// Reminders and notes shared through RoozPod-sync.txt in this folder.
    /// A card ten minutes before each meeting in a personal calendar.
    pub meeting_alert: bool,
    pub sync: bool,
    pub sync_path: String,
    /// The desktop widgets: the month, today, prayer times; and where each sits (physical pixels).
    pub widgets: [bool; 3],
    pub widget_places: [Option<(i32, i32)>; 3],
    /// A daily check for a new version.
    pub update_check: bool,
    /// Beside the date in the macOS menu bar: 0 nothing, 1 the second clock, 2 the next prayer time.
    pub bar_extra: u8,
    /// The first-run setup was finished (or skipped).
    pub onboarded: bool,
    /// How much of the desktop shows through: the small window, the hover card and the large
    /// window, each 0 (solid), 1 (90%), 2 (80%) or 3 (70%), as in RoozPod 1.
    pub opacity: [u8; 3],
    /// the notice card's see-through step (macOS), as `opacity`
    pub notice_opacity: u8,
    /// Seconds the pointer rests on the tray icon before the hover card shows (1 to 10).
    pub hover_delay: f32,
    /// More cities on the weather page, besides your own (indexes into roozpod_core::CITIES).
    pub weather_cities: Vec<usize>,
    /// Times on a 12-hour clock (with ق.ظ and ب.ظ) instead of 24 hours.
    pub hour12: bool,
    /// Short messages from RoozPod's maker (messages.rs), shown with the notice card.
    pub messages: bool,
    /// «والپیپر روزانه» (wallpaper.rs): on, the kinds, favourite games and films, tone (0 system,
    /// 1 light, 2 dark), how often (0 daily, 1 six hours, 2 hourly), the date on it, size (0 the
    /// screen's, then wallpaper::SIZES), only pictures at least that big, and which files to keep
    /// (0 today's, 1 thirty days, 2 all).
    pub wall: bool,
    pub wall_kinds: Vec<String>,
    pub wall_games: Vec<String>,
    pub wall_films: Vec<String>,
    pub wall_tone: u8,
    pub wall_every: u8,
    pub wall_date: bool,
    /// how the date reads (wallpaper::date_lines) and in which calendar (0 Solar Hijri, 1 Gregorian)
    pub wall_date_style: u8,
    pub wall_date_cal: u8,
    /// where (0 bottom right, 1 bottom left, 2 top right, 3 top left) and how big (0 100%, 1 75%, 2 50%, 3 25%)
    pub wall_date_pos: u8,
    pub wall_date_size: u8,
    /// under the date: 0 a soft shadow, 1 a dark glow fading out, 2 an outline in the opposite colour
    pub wall_date_fx: u8,
    /// the date's colour: 0 white or black with the system, 1 `wall_date_hex`, 2 the gradient `wall_date_grad`
    pub wall_date_color: u8,
    pub wall_date_hex: String,
    pub wall_date_grad: u8,
    /// the installed program's time stamp: a new one (an install or an update) shows the welcome again
    pub installed: String,
    /// words to hide from events, releases and «امروز در تاریخ» (official holidays still show)
    pub muted: Vec<String>,
    /// «امروز در تاریخ» from Wikipedia on the day card
    pub history: bool,
    pub wall_res: u8,
    pub wall_fit: bool,
    pub wall_keep: u8,
    /// pictures downloaded ahead for days without internet (0 none)
    pub wall_ahead: u8,
    /// Gregorian months as «جولای، آگوست» became the default in 2.0.1: set once on older settings.
    #[serde(default)]
    pub english_months_default: bool,
    /// The «سبک» theme (8) is chosen: no glass under the windows. Kept in step with `theme`; in 2.0.1
    /// it was a switch of its own, so a file with it on opens on that theme.
    #[serde(default)]
    pub lite: bool,
    /// The interface's size in percent (as Ctrl and + or − in a browser); 0 picks it by the screen.
    pub ui_zoom: u16,
}

impl Default for Settings {
    fn default() -> Self {
        Settings { mask: roozpod_core::ALL_OPTIONS | roozpod_core::ENGLISH_MONTH, english_months_default: true, lite: false, ui_zoom: 0, appearance: 0, theme: 0, hotkeys: true, close_outside: false, full_size: (crate::FULL_WIDTH, crate::FULL_HEIGHT), page: "month".into(), city: 0, clocks: [0, 0], show_clocks: true, prayer_city: 0, method: 0, hanafi: false, prayers: true, adhan: false, weather: true, weather_alert: true, countdowns: crate::views::DEFAULT_COUNTDOWNS.iter().map(|k| k.to_string()).collect(), rial: false, fahrenheit: false, meeting_alert: false, sync: false, sync_path: String::new(), widgets: [false; 3], widget_places: [None; 3], update_check: true, bar_extra: 0, onboarded: false, opacity: [1; 3], notice_opacity: 1, hover_delay: 1.0, weather_cities: Vec::new(), hour12: false, messages: true,
            wall: false, wall_kinds: vec!["games".into()], wall_games: vec!["NieR: Automata".into()], wall_films: Vec::new(), wall_tone: 0, wall_every: 0, wall_date: true, wall_date_style: 0, wall_date_cal: 0, wall_date_pos: 0, wall_date_size: 0, wall_date_fx: 0, wall_date_color: 0, wall_date_hex: "#FFFFFF".into(), wall_date_grad: 0, installed: String::new(), muted: Vec::new(), history: true, wall_res: 0, wall_fit: true, wall_keep: 1, wall_ahead: 7 }
    }
}

impl Settings {
    fn path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_config_dir().ok().map(|d| d.join("settings.json")) }

    /// The saved settings. RoozPod 2 starts with its own defaults: RoozPod 1's settings are not
    /// brought over (its reminders and notes are, in reminders.rs). Later updates keep everything.
    pub fn load(app: &AppHandle) -> Settings {
        let saved: Option<Settings> = Self::path(app).and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice(&b).ok());
        let mut s = match saved {
            Some(s) => s,
            None => {
                let s = Settings::default();
                s.save(app);
                s
            }
        };
        // the wallpaper takes one kind at a time (earlier test builds allowed several)
        s.wall_kinds.truncate(1);
        if s.wall_kinds.is_empty() { s.wall_kinds.push("games".into()); }
        if s.lite && !LITE_THEMES.contains(&s.theme) { s.theme = LITE_THEME; }
        if s.theme > LAST_THEME { s.theme = 0; }
        s.lite = LITE_THEMES.contains(&s.theme);
        if !s.english_months_default { s.mask |= roozpod_core::ENGLISH_MONTH; s.english_months_default = true; }
        s.mask &= roozpod_core::PREF_MASK;
        let n = roozpod_core::CITIES.len();
        if s.city >= n { s.city = 0; }
        for c in s.clocks.iter_mut() { if *c > n { *c = 0; } }
        if s.prayer_city > n { s.prayer_city = 0; }
        if s.method >= roozpod_core::geo::METHODS.len() { s.method = 0; }
        // half a second to ten, in halves
        s.hover_delay = if s.hover_delay.is_finite() { (s.hover_delay.clamp(0.5, 10.0) * 2.0).round() / 2.0 } else { 1.0 };
        s.weather_cities.retain(|&c| c < n);
        if s.ui_zoom != 0 { s.ui_zoom = s.ui_zoom.clamp(80, 200); }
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

/// What the settings page shows besides the settings themselves.
#[derive(Serialize)]
pub struct Info {
    version: &'static str,
    autostart: bool,
    cities: Vec<(&'static str, &'static str)>,
    methods: Vec<(&'static str, bool)>,
    fun: String,
    mac: bool,
    /// the countdowns «پیش رو» can show: (key, name)
    countdowns: Vec<(&'static str, &'static str)>,
}

#[tauri::command]
pub fn settings_info(app: AppHandle, state: tauri::State<crate::State>) -> Info {
    use tauri_plugin_autostart::ManagerExt;
    let mask = state.settings.lock().unwrap().mask;
    let fun = {
        let f = state.fun.lock().unwrap();
        let count = state.engine.lock().unwrap().releases.len();
        if mask & roozpod_core::FUN_ALL == 0 { "همهٔ دسته‌ها خاموش است.".to_string() }
        else if f.busy { "در حال دریافت فهرست…".into() }
        else if count == 0 { if f.failed { "دریافت فهرست ناموفق بود. اتصال اینترنت را بررسی کنید.".into() } else { "فهرست هنوز دریافت نشده است.".into() } }
        else {
            let days = f.time.and_then(|t| t.elapsed().ok()).map(|d| (d.as_secs() / 86400) as i32);
            let when = days.map(|d| format!(" ـ دریافت: {}", crate::views::relative(-d))).unwrap_or_default();
            roozpod_core::persian_text(&format!("{count} اثر در فهرست{when}{}", if f.failed { " ـ آخرین تلاش ناموفق بود" } else { "" }))
        }
    };
    Info {
        version: env!("CARGO_PKG_VERSION"),
        autostart: app.autolaunch().is_enabled().unwrap_or(false),
        cities: roozpod_core::CITIES.iter().map(|c| (c.fa, c.en)).collect(),
        methods: roozpod_core::geo::METHODS.iter().map(|m| (m.name, m.shia)).collect(),
        fun,
        mac: cfg!(target_os = "macos"),
     countdowns: crate::views::COUNTDOWN_EVENTS.iter().map(|c| (c.0, c.1)).collect() }
}

/// Opens RoozPod at sign-in, or stops doing so.
#[tauri::command]
pub fn set_autostart(app: AppHandle, on: bool) -> bool {
    use tauri_plugin_autostart::ManagerExt;
    let l = app.autolaunch();
    let _ = if on { l.enable() } else { l.disable() };
    l.is_enabled().unwrap_or(false)
}

#[tauri::command]
pub fn refresh_fun(app: AppHandle) { crate::online::maybe_fetch_fun(&app, true); }
