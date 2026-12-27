//! On the desktop: a sticky note for each pinned note, and the three widgets
//! (the month, today, prayer times). Each is a small window of its own that draws
//! itself (ui/desk.js) and asks for its height; you move it by dragging, and its
//! place is kept (a note's in the note, a widget's in the settings).
use crate::State;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::Mutex;
use tauri::{AppHandle, Emitter, Manager, PhysicalPosition, WebviewUrl, WebviewWindow, WebviewWindowBuilder};

pub const STICKY_WIDTH: f64 = 230.0;
/// The widgets, by their window labels, and their widths.
pub const WIDGETS: [(&str, f64); 3] = [("widget-month", 272.0), ("widget-today", 232.0), ("widget-prayer", 262.0)];

/// The number of notes when the sticky notes were last laid out: when it changes, the
/// notes moved up or down the list and every sticky window is made again for its new note.
static NOTE_COUNT: Mutex<Option<usize>> = Mutex::new(None);
/// Moves come many to a second while dragging: the place is saved once they stop.
static MOVES: AtomicU64 = AtomicU64::new(0);

fn width_of(label: &str) -> f64 {
    WIDGETS.iter().find(|w| w.0 == label).map(|w| w.1).unwrap_or(STICKY_WIDTH)
}

fn make(app: &AppHandle, label: &str, place: Option<(i32, i32)>) -> Option<WebviewWindow> {
    if let Some(w) = app.get_webview_window(label) { return Some(w); }
    let w = WebviewWindowBuilder::new(app, label, WebviewUrl::App(format!("index.html?window={label}").into()))
        .title("روزپاد")
        .decorations(false)
        .visible(false)
        // GTK ignores a new size on a window that cannot be resized (Linux is only for testing)
        .resizable(cfg!(target_os = "linux"))
        .skip_taskbar(true)
        .focused(false)
        .always_on_bottom(label.starts_with("widget-"))
        .transparent(true)   // the page draws the round corners; the window itself stays see-through
        .shadow(!cfg!(windows))   // on Windows the shadow's frame brings a grey edge line
        .inner_size(width_of(label), 60.0)
        .build()
        .ok()?;
    #[cfg(windows)]
    crate::edge(&w);
    let (x, y) = place.unwrap_or_else(|| first_place(app, &w, label));
    let _ = w.set_position(PhysicalPosition::new(x, y));
    let app2 = app.clone();
    let label2 = label.to_string();
    w.on_window_event(move |e| {
        if let tauri::WindowEvent::Moved(p) = e { moved(&app2, &label2, p.x, p.y); }
    });
    Some(w)
}

/// Where a window goes the first time: notes down the right of the screen, each a little
/// lower than the one before; widgets along the top on the left (as in RoozPod 1).
fn first_place(app: &AppHandle, w: &WebviewWindow, label: &str) -> (i32, i32) {
    let Some(m) = w.current_monitor().ok().flatten().or_else(|| w.primary_monitor().ok().flatten()).or_else(|| app.primary_monitor().ok().flatten()) else { return (40, 40) };
    let s = m.scale_factor();
    let (mp, ms) = (m.position(), m.size());
    let px = |v: f64| (v * s) as i32;
    if let Some(i) = label.strip_prefix("sticky-").and_then(|i| i.parse::<i32>().ok()) {
        let k = i % 8;
        return (mp.x + ms.width as i32 - px(STICKY_WIDTH + 32.0) - px(18.0) * k, mp.y + px(72.0) + px(28.0) * k);
    }
    let k = WIDGETS.iter().position(|w| w.0 == label).unwrap_or(0);
    let x = WIDGETS[..k].iter().map(|w| px(w.1 + 16.0)).sum::<i32>();
    (mp.x + px(24.0) + x, mp.y + px(48.0))
}

/// A window was moved (by you, or by RoozPod placing it): keep its place, and save soon.
fn moved(app: &AppHandle, label: &str, x: i32, y: i32) {
    let st = app.state::<State>();
    if let Some(i) = label.strip_prefix("sticky-").and_then(|i| i.parse::<usize>().ok()) {
        let mut d = st.data.lock().unwrap();
        match d.notes.get_mut(i) { Some(n) if n.pinned => { if (n.x, n.y) == (x, y) { return; } n.x = x; n.y = y; } _ => return }
    } else if let Some(k) = WIDGETS.iter().position(|w| w.0 == label) {
        let mut s = st.settings.lock().unwrap();
        if s.widget_places[k] == Some((x, y)) { return; }
        s.widget_places[k] = Some((x, y));
    } else { return; }
    let gen = MOVES.fetch_add(1, Ordering::SeqCst) + 1;
    let app = app.clone();
    std::thread::spawn(move || {
        std::thread::sleep(std::time::Duration::from_millis(700));
        if MOVES.load(Ordering::SeqCst) != gen { return; }
        crate::reminders::save(&app);
        let st = app.state::<State>();
        let s = st.settings.lock().unwrap().clone();
        s.save(&app);
    });
}

/// A note's place, if it has one on a screen that is still there.
fn note_place(app: &AppHandle, x: i32, y: i32) -> Option<(i32, i32)> {
    if (x, y) == (0, 0) { return None; }
    on_screen(app, x, y).then_some((x, y))
}

fn on_screen(app: &AppHandle, x: i32, y: i32) -> bool {
    app.available_monitors().map(|ms| ms.iter().any(|m| {
        let (p, s) = (m.position(), m.size());
        x >= p.x - 40 && y >= p.y - 10 && x < p.x + s.width as i32 - 40 && y < p.y + s.height as i32 - 40
    })).unwrap_or(true)
}

/// Makes, keeps or closes the sticky windows to match the pinned notes, and asks them to draw again.
/// (On a thread of its own: making a window inside a command that is not async can hang on Windows.)
pub fn sync_stickies(app: &AppHandle) { let app = app.clone(); std::thread::spawn(move || stickies(&app)); }

fn stickies(app: &AppHandle) {
    let _one = BUSY.lock().unwrap();
    let (pinned, count): (Vec<(usize, i32, i32)>, usize) = {
        let st = app.state::<State>();
        let d = st.data.lock().unwrap();
        (d.notes.iter().enumerate().filter(|(_, n)| n.pinned).map(|(i, n)| (i, n.x, n.y)).collect(), d.notes.len())
    };
    let shifted = {
        let mut c = NOTE_COUNT.lock().unwrap();
        let was = *c;
        *c = Some(count);
        was.is_some_and(|w| w != count)
    };
    for (label, w) in app.webview_windows() {
        let Some(i) = label.strip_prefix("sticky-").and_then(|i| i.parse::<usize>().ok()) else { continue };
        if shifted || !pinned.iter().any(|p| p.0 == i) { let _ = w.destroy(); }
    }
    for (i, x, y) in pinned {
        let label = format!("sticky-{i}");
        if app.get_webview_window(&label).is_some() { let _ = app.emit_to(label.as_str(), "desk", ()); continue; }
        make(app, &label, note_place(app, x, y));
    }
}

/// Opens or closes the widgets that are switched on or off in the settings.
pub fn sync_widgets(app: &AppHandle) { let app = app.clone(); std::thread::spawn(move || widgets(&app)); }

static BUSY: Mutex<()> = Mutex::new(());

fn widgets(app: &AppHandle) {
    let _one = BUSY.lock().unwrap();
    let (on, places) = { let st = app.state::<State>(); let s = st.settings.lock().unwrap(); (s.widgets, s.widget_places) };
    for (k, (label, _)) in WIDGETS.iter().enumerate() {
        let open = app.get_webview_window(label);
        match (on[k], open) {
            (true, None) => { make(app, label, places[k].filter(|&(x, y)| on_screen(app, x, y))); }
            (true, Some(_)) => { let _ = app.emit_to(*label, "desk", ()); }
            (false, Some(w)) => { let _ = w.destroy(); }
            (false, None) => {}
        }
    }
}

/// A desktop window has drawn itself: show it at the height it needs.
#[tauri::command]
pub fn desk_ready(window: WebviewWindow, height: f64) {
    let label = window.label().to_string();
    let width = width_of(&label);
    let height = if label.starts_with("sticky-") { height.clamp(120.0, 460.0) } else { height.clamp(60.0, 600.0) };
    let _ = window.set_size(tauri::LogicalSize::new(width, height));
    if !window.is_visible().unwrap_or(false) {
        let _ = window.show();
        let w2 = window.clone();
        std::thread::spawn(move || {
            std::thread::sleep(std::time::Duration::from_millis(30));
            let _ = w2.set_size(tauri::LogicalSize::new(width, height));
        });
    }
}

/// A sticky note's «×»: it comes off the desktop (the note stays in the notes).
#[tauri::command]
pub fn unpin_note(app: AppHandle, state: tauri::State<State>, index: usize) {
    { let mut d = state.data.lock().unwrap(); if let Some(n) = d.notes.get_mut(index) { n.pinned = false; } }
    crate::reminders::changed(&app);
}

/// A double click on a sticky note opens it in the full window.
#[tauri::command]
pub fn open_note(app: AppHandle, index: usize) {
    let _ = app.emit_to("full", "open-note", index);
    crate::open_full(&app);
}

/// A double click on a widget opens the small window.
#[tauri::command]
pub fn open_calendar(app: AppHandle) { crate::open_board(&app); }
