// RoozPod 2: the tray (Windows) and menu bar (macOS) app around roozpod-core.
//
// Two windows show the same page (ui/index.html): "board", the small window
// that opens from the tray icon, and "full", the large resizable window.
// The interface asks the Rust side for whole views (a month, a day) and
// draws them; all calendar logic stays in roozpod-core.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod data;
mod desk;
mod extras;
mod feeds;
mod messages;
mod notes;
mod ical;
mod notice;
mod online;
mod reminders;
mod settings;
mod sync;
mod tools;
mod v1;
mod views;
mod wallpaper;
mod offline;
mod weather;
mod widgetkit;

use settings::Settings;
use std::sync::Mutex;
use tauri::{
    tray::{MouseButton, MouseButtonState, TrayIconBuilder, TrayIconEvent},
    AppHandle, Emitter, Manager, PhysicalPosition, Rect, WebviewUrl, WebviewWindow, WebviewWindowBuilder,
};
use tauri_plugin_global_shortcut::{Code, GlobalShortcutExt, Modifiers, Shortcut, ShortcutState};

pub const BOARD_WIDTH: f64 = 472.0;
pub const BOARD_HEIGHT: f64 = 640.0;
pub const FULL_WIDTH: f64 = 1120.0;
pub const FULL_HEIGHT: f64 = 700.0;
/// The full window has two states only: one standard size in the middle of the screen, or the
/// whole screen. The size follows the screen's free area in points (so Windows' 100%, 125% and
/// 150% scaling and Retina screens all get the same layout): 60% of its width, between these.
const FULL_MIN: (f64, f64) = (1100.0, 960.0);
const FULL_MAX_WIDTH: f64 = 1440.0;
const FULL_RATIO: f64 = 0.625;
/// The full window fills the screen («تمام‌صفحه»).
static FULL_ZOOMED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

pub struct State {
    pub settings: Mutex<Settings>,
    pub engine: Mutex<roozpod_core::Engine>,
    pub data: Mutex<data::Data>,
    pub fun: Mutex<online::FunState>,
    pub weather: Mutex<weather::Weather>,
    /// The weather of the other cities on the weather page.
    pub others: Mutex<weather::Others>,
    /// Where the tray icon was last clicked, to place the small window beside it.
    tray_rect: Mutex<Option<Rect>>,
    /// The pointer is resting on the tray icon (and which rest it is), for the hover card.
    hover: Mutex<(bool, u64)>,
    /// Where the tray menu was asked for (physical pixels).
    menu_at: Mutex<Option<(f64, f64)>>,
    /// When the small window last closed itself because you clicked elsewhere.
    closed_outside: Mutex<Option<std::time::Instant>>,
}

/// Minutes past local midnight.
pub fn now_minute() -> i32 {
    use chrono::Timelike;
    let n = chrono::Local::now();
    (n.hour() * 60 + n.minute()) as i32
}

// ---------- commands the interface calls ----------

#[tauri::command]
fn today() -> i32 { roozpod_core::today() }

#[tauri::command]
fn month(state: tauri::State<State>, day: i32, wide: bool) -> views::Month {
    let mask = state.settings.lock().unwrap().mask;
    views::month(&state.engine.lock().unwrap(), day, mask, wide)
}

#[tauri::command]
fn day(app: AppHandle, state: tauri::State<State>, day: i32) -> views::Day {
    let (mask, online) = { let s = state.settings.lock().unwrap(); (s.mask, s.weather) };
    let mut v = views::day(&state.engine.lock().unwrap(), day, mask);
    // the notes put on this day, before the sky
    let items: Vec<views::Item> = state.data.lock().unwrap().notes.iter().filter(|n| n.day == day)
        .map(|n| views::Item { text: notes::card_text(&notes::plain(&n.text), 140), phase: None, holiday: false }).collect();
    if !items.is_empty() {
        let at = v.groups.iter().position(|g| g.title == "آسمان").unwrap_or(v.groups.len());
        v.groups.insert(at, views::Group { title: "یادداشت‌ها".into(), items });
    }
    // this day in past years, from Wikipedia (when RoozPod may go online for the weather)
    if online && state.settings.lock().unwrap().history {
        let engine = state.engine.lock().unwrap();
        let items: Vec<views::Item> = extras::history(&app, day).into_iter().filter(|t| !engine.is_muted(t)).map(|text| views::Item { text, phase: None, holiday: false }).collect();
        drop(engine);
        if !items.is_empty() {
            let at = v.groups.iter().position(|g| g.title == "آسمان").unwrap_or(v.groups.len());
            v.groups.insert(at, views::Group { title: "امروز در تاریخ".into(), items });
        }
    }
    // the personal calendars' events, first
    if mask & 8 != 0 && mask & (1 << 8) != 0 {
        let items: Vec<views::Item> = feeds::day_lines(day).into_iter().map(|text| views::Item { text, phase: None, holiday: false }).collect();
        if !items.is_empty() { v.groups.insert(0, views::Group { title: "تقویم‌های شخصی".into(), items }); }
    }
    v
}

#[tauri::command]
fn upcoming(state: tauri::State<State>, start: i32, filter: usize) -> views::Upcoming {
    let (mask, picked) = { let s = state.settings.lock().unwrap(); (s.mask, s.countdowns.clone()) };
    let fun = state.fun.lock().unwrap().clone();
    let e = state.engine.lock().unwrap();
    let mut v = views::upcoming(&e, start, filter, mask, !e.releases.is_empty(), &picked);
    if v.state == 2 && !fun.busy { v.state = 4; }   // not here, and not on its way: no connection
    v
}

#[derive(serde::Serialize)]
struct SearchResult { events: Vec<views::Found>, message: String, notes: Vec<(usize, String)>, reminders: Vec<reminders::Row> }

/// Events in the next two years, and notes whose words hold the query.
#[tauri::command]
fn search(state: tauri::State<State>, query: String) -> SearchResult {
    let mask = state.settings.lock().unwrap().mask;
    let (events, message) = views::search(&state.engine.lock().unwrap(), &query, mask);
    let q = query.trim().to_lowercase();
    let notes = if q.is_empty() { Vec::new() } else {
        state.data.lock().unwrap().notes.iter().enumerate().filter_map(|(i, n)| {
            let p = notes::plain(&n.text);
            p.to_lowercase().contains(&q).then(|| (i, notes::excerpt(&p, 110)))
        }).collect()
    };
    let reminders: Vec<reminders::Row> = if q.is_empty() { Vec::new() } else {
        reminders::rows(&state).into_iter().filter(|r| r.title.to_lowercase().contains(&q) || r.note.to_lowercase().contains(&q)).collect()
    };
    // a saved reminder is listed once, with the reminders, not again with each day it comes
    let events = events.into_iter().filter(|f| !f.reminder).collect::<Vec<_>>();
    let message = if events.is_empty() && !reminders.is_empty() { String::new() } else { message };
    SearchResult { events, message, notes, reminders }
}

/// What comes next: holidays and reminders, for the search page.
#[tauri::command]
fn soon(state: tauri::State<State>) -> Vec<views::Found> {
    let mask = state.settings.lock().unwrap().mask;
    views::soon(&state.engine.lock().unwrap(), mask, 8)
}

#[tauri::command]
fn get_settings(state: tauri::State<State>) -> Settings { state.settings.lock().unwrap().clone() }

#[tauri::command]
fn set_settings(app: AppHandle, state: tauri::State<State>, mut value: Settings) {
    // where the widgets sit is kept here, not in the page's copy
    value.widget_places = state.settings.lock().unwrap().widget_places;
    let hotkeys_changed = state.settings.lock().unwrap().hotkeys != value.hotkeys;
    weather::FAHRENHEIT.store(value.fahrenheit, std::sync::atomic::Ordering::Relaxed);
    roozpod_core::HOUR12.store(value.hour12, std::sync::atomic::Ordering::Relaxed);
    value.lite = settings::LITE_THEMES.contains(&value.theme);
    value.save(&app);
    let before = std::mem::replace(&mut *state.settings.lock().unwrap(), value.clone());
    if hotkeys_changed { register_hotkeys(&app); }
    if before.ui_zoom != value.ui_zoom { rezoom(&app); }
    if before.lite != value.lite {
        for (label, w) in app.webview_windows() {
            if ["board", "full", "hover", "notice", "menu"].contains(&label.as_str()) { effects(&w, &label); }
        }
    }
    { let mut e = state.engine.lock().unwrap(); e.display_mask = value.mask; e.muted = value.muted.clone(); }
    online::maybe_fetch_fun(&app, false);
    weather::maybe_fetch(&app);
    feeds::maybe_fetch(&app, false);
    let _ = app.emit("settings", ());
    refresh_tray(&app);
    desk::sync_widgets(&app);
    wallpaper::settings_changed(&app, &before, &value);
}

/// Every six hours (the first time a minute after start): reads ahead what is needed without
/// internet: «امروز در تاریخ» for three months (wallpapers are read ahead by `wallpaper::tick`).
fn offline_tick(app: &AppHandle) {
    static LAST: Mutex<Option<std::time::Instant>> = Mutex::new(None);
    static STARTED: std::sync::OnceLock<std::time::Instant> = std::sync::OnceLock::new();
    if STARTED.get_or_init(std::time::Instant::now).elapsed().as_secs() < 60 { return; }
    let mut last = LAST.lock().unwrap();
    if last.is_some_and(|t| t.elapsed().as_secs() < 6 * 3600) { return; }
    *last = Some(std::time::Instant::now());
    drop(last);
    extras::read_ahead(app);
}

/// Opens the full window from the small one (or the small one from the full one).
#[tauri::command]
fn switch_window(app: AppHandle, to_full: bool, page: Option<String>) {
    // The other window draws its page while hidden and calls reveal when it is ready, so it
    // never shows the last page first; if it does not answer soon, it is shown anyway.
    let (to, from) = if to_full { ("full", "board") } else { ("board", "full") };
    let w = window(&app, to);
    if to_full { place_full(&app, &w); } else { place_board(&app, &w); }
    let _ = app.emit_to(to, "prepare", page.unwrap_or_default());
    std::thread::spawn(move || {
        std::thread::sleep(std::time::Duration::from_millis(400));
        let a = app.clone();
        let _ = app.run_on_main_thread(move || {
            if !a.get_webview_window(to).is_some_and(|w| w.is_visible().unwrap_or(false)) { show_now(&a, to, from); }
        });
    });
}

/// The window that was drawn by "prepare" is ready: show it and hide the other one.
#[tauri::command]
fn reveal(app: AppHandle, label: String) {
    let to = if label == "full" { "full" } else { "board" };
    show_now(&app, to, if to == "full" { "board" } else { "full" });
}

/// Shows one window and lets the other fade out under it before it hides, so the switch reads as
/// one soft movement rather than a jump.
fn show_now(app: &AppHandle, to: &str, from: &str) {
    let _ = app.emit_to(from, "leaving", ());
    if let Some(w) = app.get_webview_window(to) {
        let _ = w.unminimize();
        let _ = w.show();
        let _ = w.set_focus();
        let _ = app.emit_to(to, "revealed", ());
    }
    let (app, from) = (app.clone(), from.to_string());
    std::thread::spawn(move || {
        std::thread::sleep(std::time::Duration::from_millis(130));
        let a = app.clone();
        let _ = app.run_on_main_thread(move || hide(&a, &from));
    });
}

#[derive(serde::Serialize)]
struct Ymd { y: i32, m: i32, d: i32, days: i32, months: Vec<&'static str> }

/// A day's year, month and day in a calendar, the month's length and the month names.
#[tauri::command]
fn ymd(day: i32, cal: Option<usize>) -> Ymd {
    let cal = cal.unwrap_or(0).min(2);
    let d = roozpod_core::from_day(cal, day);
    let days = (29..=31).rev().find(|&n| roozpod_core::to_day(cal, roozpod_core::Date { y: d.y, m: d.m, d: n }) != 0).unwrap_or(29);
    Ymd { y: d.y, m: d.m, d: d.d, days, months: roozpod_core::MONTHS[cal].to_vec() }
}

/// The day of a year, month and day (the day kept inside the month); 0 if out of range.
#[tauri::command]
fn from_ymd(y: i32, m: i32, d: i32, cal: Option<usize>) -> i32 {
    let cal = cal.unwrap_or(0).min(2);
    (1..=d.clamp(1, 31)).rev().map(|d| roozpod_core::to_day(cal, roozpod_core::Date { y, m: m.clamp(1, 12), d })).find(|&j| j != 0).unwrap_or(0)
}

#[tauri::command]
fn hide_window(app: AppHandle, label: String) { hide(&app, &label); }

/// The small window asks for the height its page needs.
#[tauri::command]
fn fit_board(app: AppHandle, height: f64) {
    if let Some(w) = app.get_webview_window("board") {
        // never taller than the screen's free area: the page scrolls inside instead
        let room = w.current_monitor().ok().flatten().or_else(|| w.primary_monitor().ok().flatten())
            .map_or(900.0, |m| m.work_area().size.height as f64 / m.scale_factor() - 24.0);
        let z = small_zoom(&app, &w);
        let height = (height * z).clamp(300.0, room.max(300.0));
        let _ = w.set_size(tauri::LogicalSize::new(BOARD_WIDTH * z, height));
        place_near_tray(&app, &w, Some((BOARD_WIDTH * z, height)));
    }
}

#[tauri::command]
fn quit(app: AppHandle) { app.exit(0); }

// ---------- windows ----------

pub(crate) fn window(app: &AppHandle, label: &str) -> WebviewWindow {
    if let Some(w) = app.get_webview_window(label) { return w; }
    let full = label == "full";
    let hover = label == "hover" || label == "notice";
    let menu = label == "menu";
    let b = WebviewWindowBuilder::new(app, label, WebviewUrl::App(format!("index.html?window={label}").into()))
        .title("روزپاد")
        .decorations(false)
        .visible(false)
        // the full window is the standard size or the whole screen (full_zoom); GTK only honours a
        // new size on a resizable window (Linux is for tests: no edges to drag there either)
        .resizable(full && cfg!(target_os = "linux"))
        .skip_taskbar(!full)
        .always_on_top(!full)
        .focused(!hover)
        .transparent(true)   // the paper is drawn by the page, see-through as the settings say
        .shadow(!menu && !cfg!(windows));   // on Windows the shadow's frame brings a grey edge line that won't go away
    let b = if full {
        // made at the size it will show at (place_full sets it again before each showing)
        let m = app.cursor_position().ok().and_then(|p| app.monitor_from_point(p.x, p.y).ok().flatten()).or_else(|| app.primary_monitor().ok().flatten());
        let (w0, h0) = m.as_ref().map_or((FULL_WIDTH, FULL_HEIGHT), |m| {
            let (_, size, _) = full_frame(m, false, ui_zoom(app, Some(m)));
            (size.width as f64 / m.scale_factor(), size.height as f64 / m.scale_factor())
        });
        b.inner_size(w0, h0).maximizable(false)
    } else {
        b.inner_size(if label == "notice" { notice::WIDTH } else if menu { MENU_WIDTH } else { BOARD_WIDTH }, if hover || menu { 60.0 } else { BOARD_HEIGHT })
    };
    let w = b.build().expect("window");
    glass(&w, label);
    if label == "board" || hover && label == "hover" { small_zoom(app, &w); }
    if menu {
        // the menu goes as soon as you click anywhere else
        let app2 = app.clone();
        w.on_window_event(move |e| if let tauri::WindowEvent::Focused(false) = e { hide(&app2, "menu"); });
    }
    if label == "board" {
        let app2 = app.clone();
        w.on_window_event(move |e| {
            if let tauri::WindowEvent::Focused(false) = e {
                if !app2.state::<State>().settings.lock().unwrap().close_outside { return; }
                let visible = app2.get_webview_window("board").map(|w| w.is_visible().unwrap_or(false)).unwrap_or(false);
                if visible {
                    *app2.state::<State>().closed_outside.lock().unwrap() = Some(std::time::Instant::now());
                    let _ = app2.emit_to("board", "closing", ());
                    hide(&app2, "board");
                }
            }
        });
    }
    if full {
        let app2 = app.clone();
        w.on_window_event(move |e| match e {
            tauri::WindowEvent::CloseRequested { api, .. } => {
                api.prevent_close();
                hide(&app2, "full");
            }
            _ => {}
        });
    }
    w
}

/// The system's own frosted glass behind the page: acrylic on Windows, a visual effect view on
/// the Mac. The page lays its paper over it, as see-through as the settings say. On Windows 11
/// the window gets round corners and no edge line.
#[allow(unused_variables)]
fn glass(w: &WebviewWindow, label: &str) {
    effects(w, label);
    #[cfg(windows)]
    {
        edge(w);
        // Windows puts its own edge line back when the light or dark look changes
        let w2 = w.clone();
        w.on_window_event(move |e| if matches!(e, tauri::WindowEvent::ThemeChanged(_) | tauri::WindowEvent::Focused(_) | tauri::WindowEvent::Resized(_)) { edge(&w2); });
    }
}

/// The system's glass under the page, or none in the light mode («حالت سبک»: plain colours, no
/// effects, for slower computers). Asked again when the light mode is switched.
#[allow(unused_variables)]
fn effects(w: &WebviewWindow, label: &str) {
    let lite = w.app_handle().state::<State>().settings.lock().unwrap().lite;
    if lite { let _ = w.set_effects(None::<tauri::utils::config::WindowEffectsConfig>); return; }
    #[cfg(windows)]
    {
        use tauri::window::{Effect, EffectsBuilder};
        // Windows' acrylic is a heavy grey frost: lowering the paper's opacity showed grey,
        // not what is behind. The small windows use plain blur, so the desktop shows through
        // softened. The large window keeps acrylic, which stays smooth while it is dragged.
        let fx = if label == "full" { Effect::Acrylic } else { Effect::Blur };
        let _ = w.set_effects(EffectsBuilder::new().effect(fx).build());
    }
    #[cfg(target_os = "macos")]
    {
        use tauri::window::{Effect, EffectState, EffectsBuilder};
        let zoomed = label == "full" && FULL_ZOOMED.load(std::sync::atomic::Ordering::SeqCst);
        let fx = EffectsBuilder::new().effect(if label == "full" { Effect::UnderWindowBackground } else { Effect::Popover })
            .state(EffectState::Active).radius(if zoomed { 0.0 } else { corner_radius(label) }).build();
        let _ = w.set_effects(fx);
    }
}

/// Windows 11: its own round corners and no edge line around the window.
/// Runs the calling thread at background priority (lower CPU, disk and memory priority on
/// Windows), so the app's own chores never take time from a video or a game.
pub(crate) fn background_thread() {
    #[cfg(windows)]
    unsafe {
        use windows_sys::Win32::System::Threading::{GetCurrentThread, SetThreadPriority, THREAD_MODE_BACKGROUND_BEGIN};
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
    }
}

/// Something is filling the screen (a full-screen video, game or presentation): heavy chores wait.
pub(crate) fn screen_busy() -> bool {
    #[cfg(windows)]
    unsafe {
        use windows_sys::Win32::UI::Shell::SHQueryUserNotificationState;
        let mut q = 0;
        // 2 busy (a full-screen app), 3 full-screen Direct3D, 4 presentation mode
        if SHQueryUserNotificationState(&mut q) == 0 { return matches!(q, 2 | 3 | 4); }
    }
    false
}

#[cfg(windows)]
pub(crate) fn edge(w: &WebviewWindow) {
    use windows_sys::Win32::Graphics::Dwm::{DwmSetWindowAttribute, DWMWA_BORDER_COLOR, DWMWA_WINDOW_CORNER_PREFERENCE, DWMWCP_DONOTROUND, DWMWCP_ROUND};
    let Ok(h) = w.hwnd() else { return };
    let hwnd = h.0 as windows_sys::Win32::Foundation::HWND;
    // square while the full window fills the screen, as a maximized window
    let square = w.label() == "full" && FULL_ZOOMED.load(std::sync::atomic::Ordering::SeqCst);
    let corners: i32 = if square { DWMWCP_DONOTROUND } else { DWMWCP_ROUND };
    let none: u32 = 0xFFFF_FFFE;   // DWMWA_COLOR_NONE
    unsafe {
        DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE as u32, &corners as *const i32 as _, 4);
        DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR as u32, &none as *const u32 as _, 4);
    }
}

/// The corners of each window, in logical pixels (the page rounds its paper the same, in style.css).
#[cfg(target_os = "macos")]
fn corner_radius(label: &str) -> f64 {
    match label { "full" => 14.0, "menu" => 12.0, _ => 18.0 }
}

/// Light or dark for the system's part of every window (the glass under the page), as the app's
/// own appearance says; asked by each page as it draws, done only when it changes. With `system`
/// the windows go back to following the system, so the page hears the system's choice again
/// (a window held at light would tell the page "light" even when the system is dark).
#[tauri::command]
fn window_theme(app: AppHandle, dark: bool, system: Option<bool>) {
    static LAST: std::sync::atomic::AtomicU8 = std::sync::atomic::AtomicU8::new(0);
    let system = system.unwrap_or(false);
    let v = if system { 3 } else if dark { 2 } else { 1 };
    if LAST.swap(v, std::sync::atomic::Ordering::Relaxed) == v { return; }
    let theme = if system { None } else { Some(if dark { tauri::Theme::Dark } else { tauri::Theme::Light }) };
    for w in app.webview_windows().values() {
        let _ = w.set_theme(theme);
        #[cfg(windows)]
        edge(w);
    }
}

/// Whether the keyboard in use writes right to left (Persian, Arabic, Hebrew, Urdu…), so an empty
/// line of a note can put its caret on the right. Windows only; elsewhere `None` and the page goes
/// by the last letter typed. (The web view's own layout map can't tell: with a Persian keyboard it
/// answers with the first English one.)
#[tauri::command]
fn keyboard_rtl() -> Option<bool> {
    #[cfg(windows)]
    unsafe {
        use windows_sys::Win32::UI::Input::KeyboardAndMouse::GetKeyboardLayout;
        use windows_sys::Win32::UI::WindowsAndMessaging::{GetForegroundWindow, GetWindowThreadProcessId};
        let thread = GetWindowThreadProcessId(GetForegroundWindow(), std::ptr::null_mut());
        let lang = (GetKeyboardLayout(thread) as usize & 0x3ff) as u16;
        // primary languages: Arabic, Hebrew, Persian, Urdu, Syriac, Divehi, Pashto, Uyghur, Sindhi, Kurdish (Central)
        return Some(matches!(lang, 0x01 | 0x0d | 0x29 | 0x20 | 0x5a | 0x65 | 0x63 | 0x80 | 0x59 | 0x92));
    }
    #[allow(unreachable_code)]
    None
}

fn hide(app: &AppHandle, label: &str) {
    if let Some(w) = app.get_webview_window(label) {
        if label == "full" { let st = app.state::<State>(); st.settings.lock().unwrap().save(app); }
        let _ = w.hide();
        let _ = app.emit_to(label, "hidden", ());
    }
}

/// Places a small window (the board or the hover card) next to the tray icon, inside the screen.
fn place_board(app: &AppHandle, w: &WebviewWindow) { place_near_tray(app, w, None); }

/// The same, for a window about to take a new size (a hidden window may not report it yet).
fn place_near_tray(app: &AppHandle, w: &WebviewWindow, logical: Option<(f64, f64)>) {
    // where the icon is: from its last click or hover, or else asked of the tray (at the first start no one has
    // touched it yet)
    let rect = app.state::<State>().tray_rect.lock().unwrap().or_else(|| app.tray_by_id("main").and_then(|t| t.rect().ok().flatten()));
    let monitor = w.current_monitor().ok().flatten().or_else(|| w.primary_monitor().ok().flatten());
    let Some(m) = monitor else { return };
    let size = match logical {
        Some((lw, lh)) => tauri::PhysicalSize::new((lw * m.scale_factor()) as u32, (lh * m.scale_factor()) as u32),
        None => match w.outer_size() { Ok(s) if s.width > 0 && s.height > 0 => s, _ => tauri::PhysicalSize::new((BOARD_WIDTH * m.scale_factor()) as u32, (BOARD_HEIGHT * m.scale_factor()) as u32) },
    };
    let (mp, ms) = (m.position(), m.size());
    let gap = (8.0 * m.scale_factor()) as i32;
    let (x, y) = match rect {
        Some(r) => {
            let scale = m.scale_factor();
            let p = r.position.to_physical::<i32>(scale);
            let s = r.size.to_physical::<i32>(scale);
            let cx = p.x + s.width / 2 - size.width as i32 / 2;
            // Taskbar at the bottom (Windows): above the icon; menu bar at the top (macOS): below it.
            let y = if p.y > mp.y + ms.height as i32 / 2 { p.y - size.height as i32 - gap } else { p.y + s.height + gap };
            (cx, y)
        }
        // the icon's place unknown: the corner by the clock, above the taskbar (Windows) or below the menu bar (macOS)
        None => {
            let wa = m.work_area();
            let x = wa.position.x + wa.size.width as i32 - size.width as i32 - gap;
            if cfg!(target_os = "macos") { (x, wa.position.y + gap) } else { (x, wa.position.y + wa.size.height as i32 - size.height as i32 - gap) }
        }
    };
    let x = x.clamp(mp.x + gap, mp.x + ms.width as i32 - size.width as i32 - gap);
    let y = y.clamp(mp.y + gap, (mp.y + ms.height as i32 - size.height as i32 - gap).max(mp.y + gap));
    let _ = w.set_position(PhysicalPosition::new(x, y));
}

pub fn open_board(app: &AppHandle) { hide_hover(app); show_board(app); }

fn show_board(app: &AppHandle) {
    let w = window(app, "board");
    place_board(app, &w);
    let _ = w.show();
    let _ = w.set_focus();
    let _ = w.emit_to(w.label(), "shown", ());
    // make the large window now, while the small one is open, so switching to it is instant
    if app.get_webview_window("full").is_none() {
        let app = app.clone();
        std::thread::spawn(move || {
            std::thread::sleep(std::time::Duration::from_millis(1500));
            let a = app.clone();
            let _ = app.run_on_main_thread(move || { window(&a, "full"); });
        });
    }
}

/// The tray menu, made the first time it is asked for (it then asks menu_wanted when ready).
static MENU_WANTED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
fn show_menu(app: &AppHandle) {
    if app.get_webview_window("menu").is_none() {
        MENU_WANTED.store(true, std::sync::atomic::Ordering::Relaxed);
        window(app, "menu");
    } else {
        let _ = app.emit_to("menu", "menu-show", ());
    }
}

/// A just-made menu window asks whether it should show itself.
#[tauri::command]
fn menu_wanted() -> bool { MENU_WANTED.swap(false, std::sync::atomic::Ordering::Relaxed) }

pub fn open_full(app: &AppHandle) { hide_hover(app); hide(app, "board"); show_full(app); }

/// The interface's zoom on a screen: as the settings say, or by the screen itself. Windows' and
/// macOS' own scaling already make points the same size everywhere; this is for a screen left at
/// 100% that is very dense (a 4K screen at 100% is 2160 points tall), where it would look tiny.
pub(crate) fn ui_zoom(app: &AppHandle, m: Option<&tauri::Monitor>) -> f64 {
    let set = app.state::<State>().settings.lock().unwrap().ui_zoom;
    if set != 0 { return set as f64 / 100.0; }
    let lh = m.map_or(1000.0, |m| m.size().height as f64 / m.scale_factor());
    if lh >= 2000.0 { 1.5 } else if lh >= 1700.0 { 1.25 } else { 1.0 }
}

/// The small window and the hover card: their zoom on the pointer's screen.
fn small_zoom(app: &AppHandle, w: &WebviewWindow) -> f64 {
    let z = ui_zoom(app, pointer_monitor(app, w).as_ref());
    let _ = w.set_zoom(z);
    z
}

/// The screen the pointer is on (where the person is looking), else the window's or the main one.
fn pointer_monitor(app: &AppHandle, w: &WebviewWindow) -> Option<tauri::Monitor> {
    app.cursor_position().ok().and_then(|p| app.monitor_from_point(p.x, p.y).ok().flatten())
        .or_else(|| w.current_monitor().ok().flatten())
        .or_else(|| w.primary_monitor().ok().flatten())
}

/// The full window's place on a screen: the standard size in its middle, or its whole free area.
/// With the interface zoom: never so large that the page gets less than 1000 by 600 of room.
fn full_frame(m: &tauri::Monitor, zoomed: bool, zoom: f64) -> (tauri::PhysicalPosition<i32>, tauri::PhysicalSize<u32>, f64) {
    let (f, area) = (m.scale_factor(), m.work_area());
    let (lw, lh) = (area.size.width as f64 / f, area.size.height as f64 / f);
    let z = zoom.min((lw - 48.0) / 1000.0).min((lh - 48.0) / 600.0).max(0.8);
    if zoomed { return (area.position, area.size, z); }
    let w = ((lw / z * 0.6).clamp(FULL_MIN.0, FULL_MAX_WIDTH) * z).min(lw - 48.0).max(lw.min(FULL_MIN.1));
    let h = (w * FULL_RATIO).min(lh - 48.0).max(lh.min(560.0));
    let size = tauri::PhysicalSize::new((w * f).round() as u32, (h * f).round() as u32);
    let pos = tauri::PhysicalPosition::new(area.position.x + (area.size.width as i32 - size.width as i32) / 2,
        area.position.y + (area.size.height as i32 - size.height as i32) / 2);
    (pos, size, z)
}

fn set_frame(w: &WebviewWindow, m: &tauri::Monitor, zoomed: bool) {
    FULL_ZOOMED.store(zoomed, std::sync::atomic::Ordering::SeqCst);
    let (pos, size, z) = full_frame(m, zoomed, ui_zoom(w.app_handle(), Some(m)));
    let _ = w.set_zoom(z);
    let _ = w.set_size(size);
    let _ = w.set_position(pos);
    #[cfg(windows)]
    edge(w);
    #[cfg(target_os = "macos")]
    effects(w, "full");
    let _ = w.emit_to("full", "zoomed", zoomed);
}

/// Before the full window shows: always the standard size, in the middle of the pointer's screen.
fn place_full(app: &AppHandle, w: &WebviewWindow) {
    if w.is_visible().unwrap_or(false) { return; }   // open or minimized: left as it is
    if let Some(m) = pointer_monitor(app, w) { set_frame(w, &m, false); }
}

/// «تمام‌صفحه» and back: the screen the window is on.
#[tauri::command]
fn full_zoom(app: AppHandle) -> bool {
    let Some(w) = app.get_webview_window("full") else { return false };
    let zoomed = !FULL_ZOOMED.load(std::sync::atomic::Ordering::SeqCst);
    if let Some(m) = w.current_monitor().ok().flatten().or_else(|| pointer_monitor(&app, &w)) { set_frame(&w, &m, zoomed); }
    zoomed
}

/// The interface zoom changed: the full window keeps its state at the new size, the small one
/// takes the zoom and fits its page again (the page calls fit_board when it redraws).
pub(crate) fn rezoom(app: &AppHandle) {
    if let Some(w) = app.get_webview_window("full") {
        if let Some(m) = w.current_monitor().ok().flatten() { set_frame(&w, &m, FULL_ZOOMED.load(std::sync::atomic::Ordering::SeqCst)); }
    }
    for l in ["board", "hover"] { if let Some(w) = app.get_webview_window(l) { small_zoom(app, &w); } }
}

#[tauri::command]
fn full_zoomed() -> bool { FULL_ZOOMED.load(std::sync::atomic::Ordering::SeqCst) }

fn show_full(app: &AppHandle) {
    let w = window(app, "full");
    place_full(app, &w);
    let _ = w.unminimize();
    let _ = w.show();
    let _ = w.set_focus();
    let _ = w.emit_to(w.label(), "shown", ());
}

fn toggle(app: &AppHandle, label: &str) {
    hide_hover(app);
    if label == "board" {
        // clicking the icon while the board is open first takes the focus away and closes it
        let just = app.state::<State>().closed_outside.lock().unwrap().take();
        if just.is_some_and(|t| t.elapsed().as_millis() < 400) { return; }
    }
    let open = app.get_webview_window(label).map(|w| w.is_visible().unwrap_or(false)).unwrap_or(false);
    if open { hide(app, label); } else if label == "full" { hide(app, "board"); show_full(app); } else { show_board(app); }
}

// ---------- tray ----------

fn tray_icon(day: i32, dark: bool) -> tauri::image::Image<'static> {
    // each file holds the 31 days side by side, drawn at one size (tools/tray_icons.py)
    macro_rules! strips { ($d:literal) => { [
        include_bytes!(concat!("../tray/", $d, "-16.png")).as_slice(), include_bytes!(concat!("../tray/", $d, "-20.png")),
        include_bytes!(concat!("../tray/", $d, "-24.png")), include_bytes!(concat!("../tray/", $d, "-32.png")),
        include_bytes!(concat!("../tray/", $d, "-40.png")), include_bytes!(concat!("../tray/", $d, "-48.png")),
        include_bytes!(concat!("../tray/", $d, "-64.png"))] } }
    const SIZES: [u32; 7] = [16, 20, 24, 32, 40, 48, 64];
    static LIGHT: [&[u8]; 7] = strips!("0");
    static DARK: [&[u8]; 7] = strips!("1");
    let want = tray_size();
    let i = SIZES.iter().position(|&s| s >= want).unwrap_or(SIZES.len() - 1);
    let strip = tauri::image::Image::from_bytes(if dark { DARK[i] } else { LIGHT[i] }).expect("tray icon");
    let (size, d) = (SIZES[i] as usize, roozpod_core::from_day(roozpod_core::PERSIAN, day).d.clamp(1, 31) as usize);
    let (rgba, row) = (strip.rgba(), strip.width() as usize * 4);
    let mut out = Vec::with_capacity(size * size * 4);
    for y in 0..size { let at = y * row + (d - 1) * size * 4; out.extend_from_slice(&rgba[at..at + size * 4]); }
    tauri::image::Image::new_owned(out, size as u32, size as u32)
}

/// The menu bar's icon on macOS: the same rounded square as on Windows, with the day cut out of it,
/// as a template image (only its shape counts), so macOS paints it white or black to match the
/// menu bar, as it does its own icons.
#[cfg(target_os = "macos")]
fn bar_icon(day: i32) -> tauri::image::Image<'static> {
    // the light-taskbar picture: an ink square with the day in cream; ink stays, cream goes clear
    let img = tray_icon(day, false);
    let mut out = img.rgba().to_vec();
    for px in out.chunks_exact_mut(4) {
        let light = (px[0] as u32 * 299 + px[1] as u32 * 587 + px[2] as u32 * 114) / 1000;
        // ink (about 30) fully kept, cream (about 240) gone, the soft edges in between
        let keep = (200u32.saturating_sub(light) * 255 / 160).min(255);
        px[3] = (px[3] as u32 * keep / 255) as u8;
        px[0] = 0; px[1] = 0; px[2] = 0;
    }
    tauri::image::Image::new_owned(out, img.width(), img.height())
}

/// The size of a notification-area icon on this screen, in pixels (16 at 100%, 24 at 150%, ...),
/// so the system shows the picture as drawn instead of shrinking a larger one.
#[cfg(windows)]
fn tray_size() -> u32 {
    use windows_sys::Win32::UI::{HiDpi::{GetDpiForSystem, GetSystemMetricsForDpi}, WindowsAndMessaging::SM_CXSMICON};
    let px = unsafe { GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()) };
    if px > 0 { px as u32 } else { 16 }
}
#[cfg(not(windows))]
fn tray_size() -> u32 { 64 }

/// Today's date on the tray icon and in its tooltip (and as the menu bar title on macOS).
fn refresh_tray(app: &AppHandle) {
    let Some(tray) = app.tray_by_id("main") else { return };
    let j = roozpod_core::today();
    let label = {
        let st = app.state::<State>();
        let e = st.engine.lock().unwrap();
        format!("{} {}", roozpod_core::WEEK[roozpod_core::weekday(j)], e.date_label(roozpod_core::PERSIAN, j, false))
    };
    #[cfg(windows)]
    let _ = &label;
    // On Windows the hover card takes the tooltip's place (both would show at once).
    #[cfg(not(windows))]
    let _ = tray.set_tooltip(Some(&label));
    #[cfg(target_os = "macos")]
    {
        let _ = tray.set_icon(Some(bar_icon(j)));
        let _ = tray.set_icon_as_template(true);
        bar_title(app);
    }
    #[cfg(not(target_os = "macos"))]
    {
        let dark = app.state::<State>().settings.lock().unwrap().taskbar_dark();
        let _ = tray.set_icon(Some(tray_icon(j, dark)));
    }
}

/// Beside the menu bar's icon on macOS: the second clock or the next prayer, if chosen (the icon
/// itself shows the day, as on Windows).
#[cfg(target_os = "macos")]
fn bar_title(app: &AppHandle) {
    let Some(tray) = app.tray_by_id("main") else { return };
    let extra = extras::bar_extra(app);
    let _ = tray.set_title(if extra.is_empty() { None } else { Some(extra) });
}

fn build_tray(app: &AppHandle) -> tauri::Result<()> {
    TrayIconBuilder::with_id("main")
        .icon(tray_icon(roozpod_core::today(), false))
        .show_menu_on_left_click(false)
        .on_tray_icon_event(|tray, e| {
            let app = tray.app_handle();
            match e {
                TrayIconEvent::Click { button: MouseButton::Left, button_state: MouseButtonState::Up, rect, .. } => {
                    *app.state::<State>().tray_rect.lock().unwrap() = Some(rect);
                    hide_hover(app);
                    toggle(app, "board");
                }
                TrayIconEvent::Click { button: MouseButton::Right, button_state: MouseButtonState::Up, rect, position, .. } => {
                    *app.state::<State>().tray_rect.lock().unwrap() = Some(rect);
                    hide_hover(app);
                    *app.state::<State>().menu_at.lock().unwrap() = Some((position.x, position.y));
                    show_menu(app);
                }
                TrayIconEvent::Enter { rect, .. } | TrayIconEvent::Move { rect, .. } => {
                    *app.state::<State>().tray_rect.lock().unwrap() = Some(rect);
                    rest_on_icon(app);
                }
                TrayIconEvent::Leave { .. } => hide_hover(app),
                _ => {}
            }
        })
        .build(app)?;
    refresh_tray(app);
    Ok(())
}

// ---------- the tray menu ----------
// Our own small window instead of the system menu, so it is set in Vazirmatn like the rest of RoozPod.

const MENU_WIDTH: f64 = 250.0;

#[derive(serde::Serialize)]
struct MenuView { title: String, items: Vec<(String, String, String)> }   // id, text, icon; an empty id is a separator

/// What the tray menu shows: today's date, the pages, copying today's date, and quitting.
#[tauri::command]
fn tray_menu(state: tauri::State<State>) -> MenuView {
    let title = {
        let e = state.engine.lock().unwrap();
        let j = roozpod_core::today();
        format!("{}، {}", views::day(&e, j, 0).weekday, e.date_label(roozpod_core::PERSIAN, j, false))
    };
    let i = |id: &str, text: &str, icon: &str| (id.to_string(), text.to_string(), icon.to_string());
    let sep = || (String::new(), String::new(), String::new());
    MenuView { title, items: vec![
        i("full", "پنجرهٔ کامل", "arrow_maximize"), i("month", "تقویم", "calendar_rtl"), i("upcoming", "پیش رو", "calendar_week_start"),
        i("reminders", "یادآور تازه", "alert"), i("tools", "ابزار", "toolbox"), i("search", "جست‌وجو", "search"), sep(),
        i("copy", "کپی تاریخ امروز", "copy"), i("copy-number", "کپی تاریخ عددی امروز", "copy"), sep(),
        i("settings", "تنظیمات", "settings"), sep(),
        i("quit", "خروج از روزپاد", "dismiss"),
    ] }
}

/// The menu has drawn itself: show it beside the pointer, inside the screen, and give it the focus.
#[tauri::command]
fn menu_ready(app: AppHandle, height: f64) {
    let Some(w) = app.get_webview_window("menu") else { return };
    let Some((cx, cy)) = *app.state::<State>().menu_at.lock().unwrap() else { return };
    let Some(m) = w.current_monitor().ok().flatten().or_else(|| w.primary_monitor().ok().flatten())
        .or_else(|| w.available_monitors().ok().and_then(|v| v.into_iter().next())) else { return };
    let f = m.scale_factor();
    let _ = w.set_size(tauri::LogicalSize::new(MENU_WIDTH, height));
    let (pw, ph) = ((MENU_WIDTH * f) as i32, (height * f) as i32);
    let area = m.work_area();
    let (ax, ay, aw, ah) = (area.position.x, area.position.y, area.size.width as i32, area.size.height as i32);
    // right to left: the menu opens to the left of the pointer; above it when the taskbar is at the bottom
    let x = (cx as i32 - pw).clamp(ax + 4, ax + aw - pw - 4);
    let y = if (cy as i32) > ay + ah / 2 { cy as i32 - ph } else { cy as i32 };
    let y = y.clamp(ay + 4, (ay + ah - ph - 4).max(ay + 4));
    let _ = w.set_position(PhysicalPosition::new(x, y));
    let _ = w.show();
    let _ = w.set_focus();
    let w2 = w.clone();
    std::thread::spawn(move || { std::thread::sleep(std::time::Duration::from_millis(30)); let _ = w2.set_size(tauri::LogicalSize::new(MENU_WIDTH, height)); });
}

/// A choice from the tray menu.
#[tauri::command]
fn menu_pick(app: AppHandle, id: String) {
    hide(&app, "menu");
    match id.as_str() {
        "full" => { hide(&app, "board"); show_full(&app); }
        "copy" | "copy-number" => {
            use tauri_plugin_clipboard_manager::ClipboardExt;
            let st = app.state::<State>();
            let text = st.engine.lock().unwrap().date_label(roozpod_core::PERSIAN, roozpod_core::today(), id == "copy-number");
            let _ = app.clipboard().write_text(text);
        }
        "quit" => app.exit(0),
        "" => {}
        page => { hide(&app, "board"); let _ = app.emit_to("full", "goto", page.to_string()); show_full(&app); }
    }
}

// ---------- the hover card ----------

/// Whether the pointer is on the tray icon now (Windows does not always tell when it leaves).
fn pointer_on_icon(app: &AppHandle) -> bool {
    let Some(r) = *app.state::<State>().tray_rect.lock().unwrap() else { return true };   // not known yet (only in the --hover check)
    let Ok(c) = app.cursor_position() else { return false };
    let (p, s) = (r.position.to_physical::<f64>(1.0), r.size.to_physical::<f64>(1.0));
    c.x >= p.x - 2.0 && c.x <= p.x + s.width + 2.0 && c.y >= p.y - 2.0 && c.y <= p.y + s.height + 2.0
}

/// The pointer rests on the tray icon: after a moment the card with today's summary shows,
/// unless the menu is open (the small and large windows may be: the card shows over them). Every movement on the icon starts the wait again.
fn rest_on_icon(app: &AppHandle) {
    if app.get_webview_window("hover").is_some_and(|w| w.is_visible().unwrap_or(false)) { return; }
    let gen = {
        let st = app.state::<State>();
        let mut h = st.hover.lock().unwrap();
        h.0 = true;
        h.1 += 1;
        h.1
    };
    let app = app.clone();
    std::thread::spawn(move || {
        // how long, as the settings say (half a second to ten)
        let delay = app.state::<State>().settings.lock().unwrap().hover_delay.clamp(0.5, 10.0);
        std::thread::sleep(std::time::Duration::from_millis((delay * 1000.0) as u64));
        let h = *app.state::<State>().hover.lock().unwrap();
        if !h.0 || h.1 != gen { return; }
        if !pointer_on_icon(&app) { app.state::<State>().hover.lock().unwrap().0 = false; return; }
        let open = app.get_webview_window("menu").is_some_and(|w| w.is_visible().unwrap_or(false));
        if !open { let _ = app.emit_to("hover", "hover-show", ()); }
    });
}

fn hide_hover(app: &AppHandle) {
    app.state::<State>().hover.lock().unwrap().0 = false;
    if let Some(w) = app.get_webview_window("hover") { let _ = w.hide(); }
}

/// The hover card has drawn itself: show it at its height, if the pointer is still on the icon,
/// and hide it once the pointer has gone.
#[tauri::command]
fn show_hover(app: AppHandle, height: f64) {
    if !app.state::<State>().hover.lock().unwrap().0 { return; }
    if let Some(w) = app.get_webview_window("hover") {
        let z = small_zoom(&app, &w);
        let (width, height) = (BOARD_WIDTH * z, height.clamp(80.0, 600.0) * z);
        let _ = w.set_size(tauri::LogicalSize::new(width, height));
        place_near_tray(&app, &w, Some((width, height)));
        let was = w.is_visible().unwrap_or(false);
        let _ = w.show();
        // some systems size a hidden window only once it has shown
        let w2 = w.clone();
        std::thread::spawn(move || {
            std::thread::sleep(std::time::Duration::from_millis(30));
            let _ = w2.set_size(tauri::LogicalSize::new(width, height));
        });
        if was { return; }
        let app2 = app.clone();
        std::thread::spawn(move || {
            let mut away = 0;
            loop {
                std::thread::sleep(std::time::Duration::from_millis(150));
                if !app2.get_webview_window("hover").is_some_and(|w| w.is_visible().unwrap_or(false)) { break; }
                away = if pointer_on_icon(&app2) { 0 } else { away + 1 };
                if away >= 2 { hide_hover(&app2); break; }
            }
        });
    }
}

/// A date as text or numbers («۲۵ آذر ۱۴۰۵» or «۱۴۰۵/۰۹/۲۵»), to copy.
#[tauri::command]
fn date_text(state: tauri::State<State>, day: i32, cal: usize, numeric: bool) -> String {
    state.engine.lock().unwrap().date_label(cal.min(2), day, numeric)
}

// ---------- shortcuts ----------

fn shortcuts() -> (Shortcut, Shortcut) {
    let m = Modifiers::CONTROL | Modifiers::ALT;
    (Shortcut::new(Some(m), Code::KeyR), Shortcut::new(Some(m | Modifiers::SHIFT), Code::KeyR))
}

/// Ctrl+Alt+R opens the small window, Ctrl+Alt+Shift+R the full one (as in RoozPod 1).
fn register_hotkeys(app: &AppHandle) {
    let gs = app.global_shortcut();
    let _ = gs.unregister_all();
    if !app.state::<State>().settings.lock().unwrap().hotkeys { return; }
    let (board, full) = shortcuts();
    let _ = gs.register(board);
    let _ = gs.register(full);
}

/// `--open` shows the small window, `--full` the full one. Starting RoozPod again
/// while it runs shows the small window.
fn open_from_args(app: &AppHandle, args: &[String], again: bool) {
    if args.iter().any(|a| a == "--menu") {
        // opens the tray menu near the top right (for checking it without a tray)
        *app.state::<State>().menu_at.lock().unwrap() = Some((1500.0, 40.0));
        let app = app.clone();
        std::thread::spawn(move || { std::thread::sleep(std::time::Duration::from_secs(3)); let a = app.clone(); let _ = app.run_on_main_thread(move || show_menu(&a)); });
    }
    if args.iter().any(|a| a == "--hover") {
        // shows the hover card as if the pointer rested on the icon (for checking it without a tray)
        app.state::<State>().hover.lock().unwrap().0 = true;
        let app = app.clone();
        std::thread::spawn(move || { std::thread::sleep(std::time::Duration::from_secs(3)); let _ = app.emit_to("hover", "hover-show", ()); });
    }
    if args.iter().any(|a| a == "--notice") {
        // shows a reminder card (for checking it)
        let app = app.clone();
        std::thread::spawn(move || { std::thread::sleep(std::time::Duration::from_secs(3)); notice::show(&app, "یادآور", "تمدید بیمهٔ ماشین", "۲۵ آذر ۱۴۰۵ ـ ساعت ۰۹:۰۰ ـ یک‌بار"); });
    }
    if args.iter().any(|a| a == "--full") { show_full(app); }
    else if again || args.iter().any(|a| a == "--open") { show_board(app); }
}

fn main() {
    tauri::Builder::default()
        .plugin(tauri_plugin_single_instance::init(|app, args, _| open_from_args(app, &args, true)))
        .plugin(tauri_plugin_autostart::init(tauri_plugin_autostart::MacosLauncher::LaunchAgent, None))
        .plugin(tauri_plugin_notification::init())
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_opener::init())
        .plugin(tauri_plugin_clipboard_manager::init())
        .plugin(
            tauri_plugin_global_shortcut::Builder::new()
                .with_handler(|app, shortcut, e| {
                    if e.state() != ShortcutState::Pressed { return; }
                    let full = shortcut.mods.contains(Modifiers::SHIFT);
                    toggle(app, if full { "full" } else { "board" });
                })
                .build(),
        )
        .setup(|app| {
            #[cfg(target_os = "macos")]
            app.set_activation_policy(tauri::ActivationPolicy::Accessory);
            let handle = app.handle().clone();
            let mut settings = Settings::load(&handle);
            // After every install or update the welcome shows again (settings are kept): the
            // program file's time changes with each one.
            let stamp = std::env::current_exe().ok().and_then(|e| e.metadata().ok()).and_then(|m| m.modified().ok())
                .and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map(|d| d.as_secs().to_string()).unwrap_or_default();
            if !stamp.is_empty() && settings.installed != stamp {
                settings.onboarded = false;
                settings.installed = stamp;
                settings.save(&handle);
            }
            weather::FAHRENHEIT.store(settings.fahrenheit, std::sync::atomic::Ordering::Relaxed);
            roozpod_core::HOUR12.store(settings.hour12, std::sync::atomic::Ordering::Relaxed);
            let mut engine = roozpod_core::Engine::new();
            engine.display_mask = settings.mask;
            engine.muted = settings.muted.clone();
            let (data, migrated) = reminders::load(&handle);
            engine.reminders = data.engine_reminders();
            app.manage(State { settings: Mutex::new(settings), engine: Mutex::new(engine), data: Mutex::new(data), fun: Mutex::new(Default::default()), weather: Mutex::new(Default::default()), others: Mutex::new(Default::default()), tray_rect: Mutex::new(None), menu_at: Mutex::new(None), hover: Mutex::new((false, 0)), closed_outside: Mutex::new(None) });
            if migrated { reminders::save(&handle); }
            online::load_fun_cache(&handle);
            weather::load_cache(&handle);
            online::maybe_fetch_fun(&handle, false);
            weather::maybe_fetch(&handle);
            build_tray(&handle)?;
            register_hotkeys(&handle);
            // Only the small window and the hover card are made at the start, hidden, so they show at
            // once. Each window is a web view of its own and costs memory: the large window is made
            // the first time the small one opens (a moment later), the menu and the notice card
            // when they are first needed.
            window(&handle, "board");
            window(&handle, "hover");
            desk::sync_stickies(&handle);
            desk::sync_widgets(&handle);
            open_from_args(&handle, &std::env::args().collect::<Vec<_>>(), false);
            // the first start: the small window opens with the setup
            if !handle.state::<State>().settings.lock().unwrap().onboarded { show_board(&handle); }
            // The date on the tray icon changes at midnight.
            std::thread::spawn(move || {
                background_thread();
                let mut shown = roozpod_core::today();
                let mut last_minute = -1;
                loop {
                    std::thread::sleep(std::time::Duration::from_secs(20));
                    reminders::tick(&handle);
                    notice::tick(&handle);
                    sync::read(&handle, false);
                    feeds::maybe_fetch(&handle, false);
                    feeds::alert_tick(&handle);
                    weather::adhan_tick(&handle);
                    extras::maybe_check(&handle);
                    widgetkit::write(&handle);
                    messages::tick(&handle);
                    wallpaper::tick(&handle);
                    let minute = now_minute();
                    if minute != last_minute {
                        last_minute = minute;
                        let h = handle.clone();
                        #[cfg(target_os = "macos")]
                        let _ = handle.run_on_main_thread(move || bar_title(&h));
                        #[cfg(not(target_os = "macos"))]
                        let _ = h;
                    }
                    online::maybe_fetch_fun(&handle, false);
                    weather::maybe_fetch(&handle);
                    offline_tick(&handle);
                    let now = roozpod_core::today();
                    if now != shown {
                        shown = now;
                        let h = handle.clone();
                        let _ = handle.run_on_main_thread(move || { refresh_tray(&h); let _ = h.emit("new-day", now); });
                    }
                }
            });
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![full_zoom, full_zoomed, today, month, window_theme, keyboard_rtl, settings::settings_info, settings::set_autostart, settings::refresh_fun, tools::convert_date, tools::distance, tools::age, tools::shift, tools::world_time, tools::loan, tools::fix_text, tools::check_number, tools::cities, tools::clocks, weather::weather, weather::weather_city, weather::sky, offline::offline_info, offline::offline_refresh, weather::prayers, day, upcoming, search, soon, get_settings, set_settings, switch_window, reveal, ymd, from_ymd, hide_window, fit_board, quit, show_hover, tray_menu, menu_ready, menu_wanted, menu_pick, date_text, notice::notice_ready, wallpaper::wall_info, wallpaper::wall_next, wallpaper::wall_back, wallpaper::wall_lock, wallpaper::wall_like, wallpaper::wall_save, wallpaper::wall_reveal, wallpaper::wall_open_folder, wallpaper::wall_delete, wallpaper::wall_clear, wallpaper::wall_samples, wallpaper::wall_dated, wallpaper::wall_stamp_text, notice::notice_done, notice::notice_current, sync::sync_info, sync::set_sync, sync::choose_sync_folder, feeds::feeds_info, feeds::save_feeds, desk::desk_ready, extras::update_info, extras::check_update, extras::install_update, extras::uninstall_app, extras::qibla, desk::unpin_note, desk::open_note, desk::open_calendar,
            reminders::reminders, reminders::add_reminder, reminders::delete_reminder, reminders::toggle_countdown, reminders::quick_reminder, reminders::countdown_options, reminders::add_countdown,
            reminders::export_reminders, reminders::import_reminders, reminders::reminder_to_calendar,
            notes::notes, notes::save_note, notes::delete_note, notes::pin_note, notes::toggle_check])
        .run(tauri::generate_context!())
        .expect("RoozPod");
}
