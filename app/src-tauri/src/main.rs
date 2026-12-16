// RoozPod 2: the tray (Windows) and menu bar (macOS) app around roozpod-core.
//
// Two windows show the same page (ui/index.html): "board", the small window
// that opens from the tray icon, and "full", the large resizable window.
// The interface asks the Rust side for whole views (a month, a day) and
// draws them; all calendar logic stays in roozpod-core.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod data;
mod notes;
mod online;
mod reminders;
mod settings;
mod sync;
mod tools;
mod v1;
mod views;
mod weather;

use settings::Settings;
use std::sync::Mutex;
use tauri::{
    menu::{Menu, MenuItem},
    tray::{MouseButton, MouseButtonState, TrayIconBuilder, TrayIconEvent},
    AppHandle, Emitter, Manager, PhysicalPosition, Rect, WebviewUrl, WebviewWindow, WebviewWindowBuilder,
};
use tauri_plugin_global_shortcut::{Code, GlobalShortcutExt, Modifiers, Shortcut, ShortcutState};

pub const BOARD_WIDTH: f64 = 472.0;
pub const BOARD_HEIGHT: f64 = 640.0;
pub const FULL_WIDTH: f64 = 1120.0;
pub const FULL_HEIGHT: f64 = 700.0;

pub struct State {
    pub settings: Mutex<Settings>,
    pub engine: Mutex<roozpod_core::Engine>,
    pub data: Mutex<data::Data>,
    pub fun: Mutex<online::FunState>,
    pub weather: Mutex<weather::Weather>,
    /// Where the tray icon was last clicked, to place the small window beside it.
    tray_rect: Mutex<Option<Rect>>,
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
fn day(state: tauri::State<State>, day: i32) -> views::Day {
    let mask = state.settings.lock().unwrap().mask;
    let mut v = views::day(&state.engine.lock().unwrap(), day, mask);
    // the notes put on this day, before the sky
    let items: Vec<views::Item> = state.data.lock().unwrap().notes.iter().filter(|n| n.day == day)
        .map(|n| views::Item { text: notes::excerpt(&notes::plain(&n.text), 140), phase: None }).collect();
    if !items.is_empty() {
        let at = v.groups.iter().position(|g| g.title == "آسمان").unwrap_or(v.groups.len());
        v.groups.insert(at, views::Group { title: "یادداشت‌ها".into(), items });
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
fn set_settings(app: AppHandle, state: tauri::State<State>, value: Settings) {
    let hotkeys_changed = state.settings.lock().unwrap().hotkeys != value.hotkeys;
    weather::FAHRENHEIT.store(value.fahrenheit, std::sync::atomic::Ordering::Relaxed);
    value.save(&app);
    *state.settings.lock().unwrap() = value;
    if hotkeys_changed { register_hotkeys(&app); }
    state.engine.lock().unwrap().display_mask = state.settings.lock().unwrap().mask;
    online::maybe_fetch_fun(&app, false);
    weather::maybe_fetch(&app);
    let _ = app.emit("settings", ());
    refresh_tray(&app);
}

/// Opens the full window from the small one (or the small one from the full one).
#[tauri::command]
fn switch_window(app: AppHandle, to_full: bool, page: Option<String>) {
    // The other window draws its page while hidden and calls reveal when it is ready, so it
    // never shows the last page first; if it does not answer soon, it is shown anyway.
    let (to, from) = if to_full { ("full", "board") } else { ("board", "full") };
    let w = window(&app, to);
    if !to_full { place_board(&app, &w); }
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

fn show_now(app: &AppHandle, to: &str, from: &str) {
    if let Some(w) = app.get_webview_window(to) {
        let _ = w.unminimize();
        let _ = w.show();
        let _ = w.set_focus();
    }
    hide(app, from);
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
        let _ = w.set_size(tauri::LogicalSize::new(BOARD_WIDTH, height.clamp(300.0, 900.0)));
        place_board(&app, &w);
    }
}

#[tauri::command]
fn quit(app: AppHandle) { app.exit(0); }

// ---------- windows ----------

fn window(app: &AppHandle, label: &str) -> WebviewWindow {
    if let Some(w) = app.get_webview_window(label) { return w; }
    let full = label == "full";
    let size = app.state::<State>().settings.lock().unwrap().full_size;
    let b = WebviewWindowBuilder::new(app, label, WebviewUrl::App(format!("index.html?window={label}").into()))
        .title("روزپاد")
        .decorations(false)
        .visible(false)
        .resizable(full)
        .skip_taskbar(!full)
        .always_on_top(!full)
        .shadow(true);
    let b = if full {
        b.inner_size(size.0.max(960.0), size.1.max(600.0)).min_inner_size(960.0, 600.0).center()
    } else {
        b.inner_size(BOARD_WIDTH, BOARD_HEIGHT)
    };
    let w = b.build().expect("window");
    if full {
        let app2 = app.clone();
        w.on_window_event(move |e| match e {
            tauri::WindowEvent::Resized(_) => {
                if let Some(w) = app2.get_webview_window("full") {
                    if let (Ok(s), Ok(f)) = (w.inner_size(), w.scale_factor()) {
                        let st = app2.state::<State>();
                        let mut set = st.settings.lock().unwrap();
                        set.full_size = (s.width as f64 / f, s.height as f64 / f);
                    }
                }
            }
            tauri::WindowEvent::CloseRequested { api, .. } => {
                api.prevent_close();
                hide(&app2, "full");
            }
            _ => {}
        });
    }
    w
}

fn hide(app: &AppHandle, label: &str) {
    if let Some(w) = app.get_webview_window(label) {
        if label == "full" { let st = app.state::<State>(); st.settings.lock().unwrap().save(app); }
        let _ = w.hide();
    }
}

/// Places the small window next to the tray icon, inside the screen.
fn place_board(app: &AppHandle, w: &WebviewWindow) {
    let rect = *app.state::<State>().tray_rect.lock().unwrap();
    let Ok(size) = w.outer_size() else { return };
    let monitor = w.current_monitor().ok().flatten().or_else(|| w.primary_monitor().ok().flatten());
    let Some(m) = monitor else { return };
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
        None => (mp.x + ms.width as i32 - size.width as i32 - gap * 2, mp.y + gap * 6),
    };
    let x = x.clamp(mp.x + gap, mp.x + ms.width as i32 - size.width as i32 - gap);
    let y = y.clamp(mp.y + gap, (mp.y + ms.height as i32 - size.height as i32 - gap).max(mp.y + gap));
    let _ = w.set_position(PhysicalPosition::new(x, y));
}

fn show_board(app: &AppHandle) {
    let w = window(app, "board");
    place_board(app, &w);
    let _ = w.show();
    let _ = w.set_focus();
    let _ = w.emit_to(w.label(), "shown", ());
}

fn show_full(app: &AppHandle) {
    let w = window(app, "full");
    let _ = w.unminimize();
    let _ = w.show();
    let _ = w.set_focus();
    let _ = w.emit_to(w.label(), "shown", ());
}

fn toggle(app: &AppHandle, label: &str) {
    let open = app.get_webview_window(label).map(|w| w.is_visible().unwrap_or(false)).unwrap_or(false);
    if open { hide(app, label); } else if label == "full" { hide(app, "board"); show_full(app); } else { show_board(app); }
}

// ---------- tray ----------

fn tray_icon(day: i32, dark: bool) -> tauri::image::Image<'static> {
    macro_rules! icons { ($d:literal) => { [
        include_bytes!(concat!("../tray/", $d, "-1.png")).as_slice(), include_bytes!(concat!("../tray/", $d, "-2.png")), include_bytes!(concat!("../tray/", $d, "-3.png")),
        include_bytes!(concat!("../tray/", $d, "-4.png")), include_bytes!(concat!("../tray/", $d, "-5.png")), include_bytes!(concat!("../tray/", $d, "-6.png")),
        include_bytes!(concat!("../tray/", $d, "-7.png")), include_bytes!(concat!("../tray/", $d, "-8.png")), include_bytes!(concat!("../tray/", $d, "-9.png")),
        include_bytes!(concat!("../tray/", $d, "-10.png")), include_bytes!(concat!("../tray/", $d, "-11.png")), include_bytes!(concat!("../tray/", $d, "-12.png")),
        include_bytes!(concat!("../tray/", $d, "-13.png")), include_bytes!(concat!("../tray/", $d, "-14.png")), include_bytes!(concat!("../tray/", $d, "-15.png")),
        include_bytes!(concat!("../tray/", $d, "-16.png")), include_bytes!(concat!("../tray/", $d, "-17.png")), include_bytes!(concat!("../tray/", $d, "-18.png")),
        include_bytes!(concat!("../tray/", $d, "-19.png")), include_bytes!(concat!("../tray/", $d, "-20.png")), include_bytes!(concat!("../tray/", $d, "-21.png")),
        include_bytes!(concat!("../tray/", $d, "-22.png")), include_bytes!(concat!("../tray/", $d, "-23.png")), include_bytes!(concat!("../tray/", $d, "-24.png")),
        include_bytes!(concat!("../tray/", $d, "-25.png")), include_bytes!(concat!("../tray/", $d, "-26.png")), include_bytes!(concat!("../tray/", $d, "-27.png")),
        include_bytes!(concat!("../tray/", $d, "-28.png")), include_bytes!(concat!("../tray/", $d, "-29.png")), include_bytes!(concat!("../tray/", $d, "-30.png")),
        include_bytes!(concat!("../tray/", $d, "-31.png"))] } }
    static LIGHT: [&[u8]; 31] = icons!("0");
    static DARK: [&[u8]; 31] = icons!("1");
    let d = roozpod_core::from_day(roozpod_core::PERSIAN, day).d.clamp(1, 31) as usize;
    tauri::image::Image::from_bytes(if dark { DARK[d - 1] } else { LIGHT[d - 1] }).expect("tray icon")
}

/// Today's date on the tray icon and in its tooltip (and as the menu bar title on macOS).
fn refresh_tray(app: &AppHandle) {
    let Some(tray) = app.tray_by_id("main") else { return };
    let j = roozpod_core::today();
    let label = {
        let st = app.state::<State>();
        let e = st.engine.lock().unwrap();
        format!("{} {}", roozpod_core::WEEK[roozpod_core::weekday(j)], e.date_label(roozpod_core::PERSIAN, j, false))
    };
    let _ = tray.set_tooltip(Some(&label));
    #[cfg(target_os = "macos")]
    {
        let _ = tray.set_icon(None);
        let _ = tray.set_title(Some(&label));
    }
    #[cfg(not(target_os = "macos"))]
    {
        let dark = app.state::<State>().settings.lock().unwrap().taskbar_dark();
        let _ = tray.set_icon(Some(tray_icon(j, dark)));
    }
}

fn build_tray(app: &AppHandle) -> tauri::Result<()> {
    let open = MenuItem::with_id(app, "open", "باز کردن روزپاد", true, None::<&str>)?;
    let full = MenuItem::with_id(app, "full", "پنجرهٔ بزرگ", true, None::<&str>)?;
    let quit = MenuItem::with_id(app, "quit", "خروج", true, None::<&str>)?;
    let menu = Menu::with_items(app, &[&open, &full, &quit])?;
    TrayIconBuilder::with_id("main")
        .icon(tray_icon(roozpod_core::today(), false))
        .menu(&menu)
        .show_menu_on_left_click(false)
        .on_menu_event(|app, e| match e.id.as_ref() {
            "open" => show_board(app),
            "full" => { hide(app, "board"); show_full(app); }
            "quit" => app.exit(0),
            _ => {}
        })
        .on_tray_icon_event(|tray, e| {
            if let TrayIconEvent::Click { button: MouseButton::Left, button_state: MouseButtonState::Up, rect, .. } = e {
                let app = tray.app_handle();
                *app.state::<State>().tray_rect.lock().unwrap() = Some(rect);
                toggle(app, "board");
            }
        })
        .build(app)?;
    refresh_tray(app);
    Ok(())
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
            let settings = Settings::load(&handle);
            weather::FAHRENHEIT.store(settings.fahrenheit, std::sync::atomic::Ordering::Relaxed);
            let mut engine = roozpod_core::Engine::new();
            engine.display_mask = settings.mask;
            let (data, migrated) = reminders::load(&handle);
            engine.reminders = data.engine_reminders();
            app.manage(State { settings: Mutex::new(settings), engine: Mutex::new(engine), data: Mutex::new(data), fun: Mutex::new(Default::default()), weather: Mutex::new(Default::default()), tray_rect: Mutex::new(None) });
            if migrated { reminders::save(&handle); }
            online::load_fun_cache(&handle);
            online::maybe_fetch_fun(&handle, false);
            weather::maybe_fetch(&handle);
            build_tray(&handle)?;
            register_hotkeys(&handle);
            // Both windows are made now, hidden, so the first switch between them is instant.
            window(&handle, "board");
            window(&handle, "full");
            open_from_args(&handle, &std::env::args().collect::<Vec<_>>(), false);
            // The date on the tray icon changes at midnight.
            std::thread::spawn(move || {
                let mut shown = roozpod_core::today();
                loop {
                    std::thread::sleep(std::time::Duration::from_secs(20));
                    reminders::tick(&handle);
                    online::maybe_fetch_fun(&handle, false);
                    weather::maybe_fetch(&handle);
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
        .invoke_handler(tauri::generate_handler![today, month, settings::settings_info, settings::set_autostart, settings::refresh_fun, tools::convert_date, tools::distance, tools::age, tools::shift, tools::world_time, tools::loan, tools::fix_text, tools::check_number, tools::cities, tools::clocks, weather::weather, weather::prayers, day, upcoming, search, soon, get_settings, set_settings, switch_window, reveal, ymd, from_ymd, hide_window, fit_board, quit,
            reminders::reminders, reminders::add_reminder, reminders::delete_reminder, reminders::toggle_countdown, reminders::quick_reminder, reminders::countdown_options, reminders::add_countdown,
            reminders::export_reminders, reminders::import_reminders, reminders::reminder_to_calendar,
            notes::notes, notes::save_note, notes::delete_note, notes::pin_note, notes::toggle_check])
        .run(tauri::generate_context!())
        .expect("RoozPod");
}
