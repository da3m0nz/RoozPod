//! RoozPod's own notification cards, as in RoozPod 1: a small card at the corner of the screen
//! (above the taskbar on Windows, under the menu bar on the Mac) that stays for a few seconds,
//! longer while the pointer is on it. A reminder's card has «۱۰ دقیقهٔ بعد», which brings it back.
use serde::Serialize;
use std::collections::VecDeque;
use std::sync::Mutex;
use tauri::{AppHandle, Emitter, Manager, PhysicalPosition};

pub const WIDTH: f64 = 340.0;
const SNOOZE_SECONDS: u64 = 600;

#[derive(Clone, Serialize)]
pub struct Notice {
    /// «یادآور», «یادآور ـ فردا», «اذان», «آب‌وهوا», …
    pub kind: String,
    pub title: String,
    pub detail: String,
    /// Offers «۱۰ دقیقهٔ بعد».
    pub snooze: bool,
}

struct Queue { waiting: VecDeque<Notice>, showing: Option<Notice>, snoozed: Vec<(std::time::Instant, Notice)> }
static QUEUE: Mutex<Queue> = Mutex::new(Queue { waiting: VecDeque::new(), showing: None, snoozed: Vec::new() });

/// Shows a card now, or after the ones already showing.
pub fn show(app: &AppHandle, kind: &str, title: &str, detail: &str) {
    let n = Notice { kind: kind.into(), title: title.into(), detail: detail.into(), snooze: kind.starts_with("یادآور") };
    QUEUE.lock().unwrap().waiting.push_back(n);
    next(app);
}

/// Shows the next waiting card, if none is showing.
fn next(app: &AppHandle) {
    let n = {
        let mut q = QUEUE.lock().unwrap();
        if q.showing.is_some() { return; }
        let Some(n) = q.waiting.pop_front() else { return };
        q.showing = Some(n.clone());
        n
    };
    let app = app.clone();
    // the card's window is made when a card comes and closed when the last one goes; a just-made
    // window asks for its card with notice_current once it is listening
    let _ = app.clone().run_on_main_thread(move || {
        if app.get_webview_window("notice").is_none() { crate::window(&app, "notice"); } else { let _ = app.emit_to("notice", "notice", n); }
    });
}

/// The card waiting to be shown, for a notice window that has just started.
#[tauri::command]
pub fn notice_current() -> Option<Notice> { QUEUE.lock().unwrap().showing.clone() }

/// Called every 20 seconds: snoozed cards come back after ten minutes.
pub fn tick(app: &AppHandle) {
    let due: Vec<Notice> = {
        let mut q = QUEUE.lock().unwrap();
        let (due, wait): (Vec<_>, Vec<_>) = q.snoozed.drain(..).partition(|(at, _)| at.elapsed().as_secs() >= SNOOZE_SECONDS);
        q.snoozed = wait;
        due.into_iter().map(|(_, n)| n).collect()
    };
    if due.is_empty() { return; }
    QUEUE.lock().unwrap().waiting.extend(due);
    next(app);
}

/// The card has drawn itself: show it at its height, in the corner of the screen.
#[tauri::command]
pub fn notice_ready(app: AppHandle, height: f64) {
    let Some(w) = app.get_webview_window("notice") else { return };
    let height = height.clamp(60.0, 400.0);
    let _ = w.set_size(tauri::LogicalSize::new(WIDTH, height));
    if let Some(m) = w.primary_monitor().ok().flatten() {
        let s = m.scale_factor();
        let area = m.work_area();
        let (ww, wh) = ((WIDTH * s) as i32, (height * s) as i32);
        let gap = (16.0 * s) as i32;
        // Windows keeps an invisible frame around the window (for its shadow): place the
        // visible card, not the frame, the gap away from the screen's edge
        let (left, top) = match (w.outer_position(), w.inner_position()) {
            (Ok(o), Ok(i)) => (i.x - o.x, i.y - o.y),
            _ => (0, 0),
        };
        let x = area.position.x + area.size.width as i32 - ww - gap - left;
        // under the menu bar on the Mac, above the taskbar elsewhere
        let y = if cfg!(target_os = "macos") { area.position.y + gap } else { area.position.y + area.size.height as i32 - wh - gap - top };
        let _ = w.set_position(PhysicalPosition::new(x, y));
    }
    let _ = w.show();
    let w2 = w.clone();
    std::thread::spawn(move || {
        std::thread::sleep(std::time::Duration::from_millis(30));
        let _ = w2.set_size(tauri::LogicalSize::new(WIDTH, height));
    });
}

/// The card has gone: after a click (to open the calendar, or to snooze) or by itself.
#[tauri::command]
pub fn notice_done(app: AppHandle, action: String) {
    if let Some(w) = app.get_webview_window("notice") { let _ = w.hide(); }
    let shown = QUEUE.lock().unwrap().showing.take();
    match action.as_str() {
        "snooze" => if let Some(n) = shown { QUEUE.lock().unwrap().snoozed.push((std::time::Instant::now(), n)); },
        "open" => crate::open_board(&app),
        _ => {}
    }
    next(&app);
    // nothing more to show: close the window, it is made again for the next card
    if QUEUE.lock().unwrap().showing.is_none() {
        if let Some(w) = app.get_webview_window("notice") { let _ = w.destroy(); }
    }
}
