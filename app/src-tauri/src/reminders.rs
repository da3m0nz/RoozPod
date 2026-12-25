//! The reminders page's commands, and the alerts.
use crate::data::{Data, Rem, MAX_REMINDERS};
use crate::State;
use roozpod_core::{persian_text, PERSIAN, REMINDER_COUNTDOWN};
use serde::Serialize;
use tauri::{AppHandle, Emitter, Manager};
use tauri_plugin_dialog::DialogExt;

pub const REPEATS: [&str; 5] = ["یک‌بار", "هر ماه", "هر سال", "هر روز", "هر هفته"];
pub const LEADS: [&str; 3] = ["سر وقت", "۱ ساعت قبل", "۱ روز قبل"];

// ---------- saving ----------

fn path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_data_dir().ok().map(|d| d.join("data.json")) }

/// The saved reminders and notes; on the first start, RoozPod 1's.
pub fn load(app: &AppHandle) -> (Data, bool) {
    if let Some(p) = path(app) {
        if let Ok(b) = std::fs::read(&p) {
            if let Ok(d) = serde_json::from_slice(&b) { return (d, false); }
        }
    }
    match crate::v1::Old::open() { Some(old) => (old.data(), true), None => (Data::default(), false) }
}

pub fn save(app: &AppHandle) {
    let st = app.state::<State>();
    let data = st.data.lock().unwrap();
    st.engine.lock().unwrap().reminders = data.engine_reminders();
    let Some(p) = path(app) else { return };
    if let Some(d) = p.parent() { let _ = std::fs::create_dir_all(d); }
    if let Ok(b) = serde_json::to_vec_pretty(&*data) {
        let tmp = p.with_extension("tmp");
        if std::fs::write(&tmp, b).is_ok() { let _ = std::fs::rename(tmp, p); }
    }
    drop(data);
    crate::sync::write(app);
}

/// Saves, then tells both windows and the tray.
pub fn changed(app: &AppHandle) {
    save(app);
    let _ = app.emit("data", ());
    crate::desk::sync_stickies(app);
}

// ---------- the page ----------

fn years_since(r: &Rem, j: i32) -> i32 {
    if r.repeat != 2 { return 0; }
    let (a, b) = (roozpod_core::from_day(PERSIAN, r.day), roozpod_core::from_day(PERSIAN, j));
    if b.y > a.y { b.y - a.y } else { 0 }
}

fn next_day(r: &Rem) -> i32 {
    let e = r.engine();
    let now = roozpod_core::today();
    (now..now + 370).find(|&j| e.matches(j)).unwrap_or(r.day)
}

#[derive(Serialize)]
pub struct Row { pub index: usize, pub title: String, pub when: String, pub note: String, pub countdown: bool, pub next: i32 }

#[tauri::command]
pub fn reminders(state: tauri::State<State>) -> Vec<Row> { rows(&state) }

/// The saved reminders, each with when it comes, how it repeats and its alert.
pub fn rows(state: &State) -> Vec<Row> {
    let data = state.data.lock().unwrap();
    let engine = state.engine.lock().unwrap();
    let date_label_with = |cal, j| engine.date_label(cal, j, false);
    data.reminders.iter().enumerate().map(|(i, r)| {
        let next = next_day(r);
        let years = years_since(r, next);
        let lead = (r.lead & 3).min(2) as usize;
        let mut when = format!("{} ـ {} ـ {}", date_label_with(PERSIAN, r.day), roozpod_core::hm(r.minute as i64 / 60, r.minute as i64 % 60), REPEATS[r.repeat.clamp(0, 4) as usize]);
        if years > 0 { when += &format!(" ـ {} سال", years); }
        if lead > 0 { when += &format!(" ـ هشدار {}", LEADS[lead]); }
        Row { index: i, title: r.title.clone(), when: persian_text(&when), note: r.note.clone(), countdown: r.lead & REMINDER_COUNTDOWN != 0, next }
    }).collect()
}

#[tauri::command]
pub fn add_reminder(app: AppHandle, state: tauri::State<State>, day: i32, minute: i32, repeat: i32, lead: i32, title: String, note: String) -> Result<(), String> {
    let title = title.trim().to_string();
    if title.is_empty() { return Err("عنوان یادآور را بنویسید.".into()); }
    if roozpod_core::from_day(PERSIAN, day).y == 0 { return Err("تاریخ درست نیست.".into()); }
    {
        let mut data = state.data.lock().unwrap();
        if data.reminders.len() >= MAX_REMINDERS { return Err(persian_text(&format!("بیش از {} یادآور نمی‌شود. یکی را حذف کنید.", MAX_REMINDERS))); }
        let r = Rem {
            day, minute: minute.clamp(0, 1439), repeat: repeat.clamp(0, 4), lead: lead.clamp(0, 2),
            title: title.chars().take(117).collect(), note: note.trim().chars().take(119).collect(),
            // a reminder for a time already past today is not announced at once
            last: if day == roozpod_core::today() && minute <= crate::now_minute() { day } else { 0 },
            ..Default::default()
        };
        if data.reminders.iter().any(|o| o.same(&r)) { return Err("این یادآور را قبلاً ذخیره کرده‌اید.".into()); }
        data.reminders.push(r);
    }
    changed(&app);
    Ok(())
}

#[tauri::command]
pub fn delete_reminder(app: AppHandle, state: tauri::State<State>, index: usize) {
    { let mut d = state.data.lock().unwrap(); if index < d.reminders.len() { d.reminders.remove(index); } }
    changed(&app);
}

#[tauri::command]
pub fn toggle_countdown(app: AppHandle, state: tauri::State<State>, index: usize) {
    { let mut d = state.data.lock().unwrap(); if let Some(r) = d.reminders.get_mut(index) { r.lead ^= REMINDER_COUNTDOWN; } }
    changed(&app);
}

/// A reminder for a day of «پیش رو» with one click (9 a.m.), or taking it away.
#[tauri::command]
pub fn quick_reminder(app: AppHandle, state: tauri::State<State>, day: i32, title: String) -> bool {
    let on = {
        let mut d = state.data.lock().unwrap();
        if let Some(i) = d.reminders.iter().position(|r| r.day == day && r.title == title) { d.reminders.remove(i); false }
        else if d.reminders.len() < MAX_REMINDERS { d.reminders.push(Rem { day, minute: 540, title, ..Default::default() }); true }
        else { false }
    };
    changed(&app);
    on
}

/// All reminders to a text file (RoozPod 1's backup format).
#[tauri::command]
pub async fn export_reminders(app: AppHandle) -> Result<bool, String> {
    let text = app.state::<State>().data.lock().unwrap().backup();
    let Some(path) = app.dialog().file().set_file_name("RoozPod-reminders.txt").add_filter("Text", &["txt"]).blocking_save_file() else { return Ok(false) };
    let path = path.into_path().map_err(|e| e.to_string())?;
    std::fs::write(path, text).map_err(|_| "ذخیره نشد.".to_string())?;
    Ok(true)
}

/// Adds the reminders of a backup file; returns how many.
#[tauri::command]
pub async fn import_reminders(app: AppHandle) -> Result<Option<usize>, String> {
    let Some(path) = app.dialog().file().add_filter("Text", &["txt"]).blocking_pick_file() else { return Ok(None) };
    let path = path.into_path().map_err(|e| e.to_string())?;
    let text = std::fs::read_to_string(path).map_err(|_| "فایل خوانده نشد.".to_string())?;
    let added = app.state::<State>().data.lock().unwrap().restore(&text).ok_or("این فایل پشتیبان روزپاد نیست.".to_string())?;
    changed(&app);
    Ok(Some(added))
}

/// A reminder into the system's calendar (Calendar on the Mac, Outlook on Windows), as an .ics file.
#[tauri::command]
pub fn reminder_to_calendar(app: AppHandle, state: tauri::State<State>, index: usize) -> Result<(), String> {
    let r = state.data.lock().unwrap().reminders.get(index).cloned().ok_or("")?;
    let j = next_day(&r);
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, j);
    let (h, m, e) = (r.minute / 60, r.minute % 60, r.minute + 30);
    let start = format!("{:04}{:02}{:02}T{:02}{:02}00", g.y, g.m, g.d, h, m);
    let end = format!("{:04}{:02}{:02}T{:02}{:02}00", g.y, g.m, g.d, e / 60 % 24, e % 60);
    let stamp = chrono::Utc::now().format("%Y%m%dT%H%M%SZ");
    let rule = match r.repeat { 1 => "RRULE:FREQ=MONTHLY\r\n", 2 => "RRULE:FREQ=YEARLY\r\n", 3 => "RRULE:FREQ=DAILY\r\n", 4 => "RRULE:FREQ=WEEKLY\r\n", _ => "" };
    let ics = format!("BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//RoozPod//FA\r\nBEGIN:VEVENT\r\nUID:{j}-{}@roozpod\r\nDTSTAMP:{stamp}\r\nDTSTART:{start}\r\nDTEND:{end}\r\nSUMMARY:{}\r\n{rule}BEGIN:VALARM\r\nTRIGGER:-PT10M\r\nACTION:DISPLAY\r\nDESCRIPTION:{}\r\nEND:VALARM\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n", r.minute, r.title, r.title);
    let path = std::env::temp_dir().join("RoozPod-reminder.ics");
    std::fs::write(&path, ics).map_err(|e| e.to_string())?;
    use tauri_plugin_opener::OpenerExt;
    app.opener().open_path(path.to_string_lossy(), None::<&str>).map_err(|e| e.to_string())
}

// ---------- alerts ----------

/// Called every 20 seconds: early alerts (an hour or a day before, within the first half hour
/// of that moment) and the reminders themselves, each once.
pub fn tick(app: &AppHandle) {
    let j = roozpod_core::today();
    let minute = crate::now_minute();
    let mut notices = Vec::new();
    {
        let st = app.state::<State>();
        let mut data = st.data.lock().unwrap();
        let engine = st.engine.lock().unwrap();
        let date_label_with = |cal, j| engine.date_label(cal, j, false);
        let mut dirty = false;
        for r in data.reminders.iter_mut() {
            let e = r.engine();
            let lead = (r.lead & 3).min(2);
            if lead > 0 {
                let before = if lead == 1 { 60 } else { 1440 };
                let now_m = j as i64 * 1440 + minute as i64;
                for o in j..=j + 1 {
                    let at = o as i64 * 1440 + r.minute as i64;
                    if e.matches(o) && r.lead_last != o && now_m >= at - before && now_m < at - before + 30 && now_m < at {
                        r.lead_last = o;
                        dirty = true;
                        let detail = persian_text(&format!("{} ـ ساعت {}", date_label_with(PERSIAN, o), roozpod_core::hm(r.minute as i64 / 60, r.minute as i64 % 60)));
                        notices.push((if lead == 1 { "یادآور ـ یک ساعت دیگر" } else { "یادآور ـ فردا" }.to_string(), r.title.clone(), detail));
                    }
                }
            }
            if e.matches(j) && r.last != j && minute >= r.minute {
                r.last = j;
                dirty = true;
                let years = years_since(r, j);
                let mut detail = format!("{} ـ ساعت {} ـ {}", date_label_with(PERSIAN, j), roozpod_core::hm(r.minute as i64 / 60, r.minute as i64 % 60), REPEATS[r.repeat.clamp(0, 4) as usize]);
                if years > 0 { detail += &format!(" ـ {} سال", years); }
                let mut detail = persian_text(&detail);
                if !r.note.is_empty() { detail += "\n"; detail += &r.note; }
                notices.push(("یادآور".to_string(), r.title.clone(), detail));
            }
        }
        drop(engine);
        drop(data);
        if dirty { save(app); }
    }
    for (kind, title, detail) in notices { crate::notice::show(app, &kind, &title, &detail); }
}

/// What «شمارش معکوس» can follow: the built-in events (key, name, on) and the reminders marked for it (index, title).
#[derive(Serialize)]
pub struct CountdownOptions { pub events: Vec<(String, String, bool)>, pub custom: Vec<(usize, String)> }

#[tauri::command]
pub fn countdown_options(state: tauri::State<State>) -> CountdownOptions {
    let picked = state.settings.lock().unwrap().countdowns.clone();
    let data = state.data.lock().unwrap();
    CountdownOptions {
        events: crate::views::COUNTDOWN_EVENTS.iter().enumerate().map(|(i, c)| (i, c.0.to_string(), c.1.to_string(), picked.iter().any(|p| p == c.0)))
            .filter(|(i, _, _, on)| *i < 8 || *on).map(|(_, k, n, on)| (k, n, on)).collect(),
        custom: data.reminders.iter().enumerate().filter(|(_, r)| r.lead & REMINDER_COUNTDOWN != 0).map(|(i, r)| (i, r.title.clone())).collect(),
    }
}

/// A countdown of your own: a yearly reminder at 9:00, shown in the countdowns.
#[tauri::command]
pub fn add_countdown(app: AppHandle, state: tauri::State<State>, day: i32, title: String) -> Result<(), String> {
    let title = title.trim().to_string();
    if title.is_empty() { return Err("نام رویداد را بنویسید.".into()); }
    {
        let mut data = state.data.lock().unwrap();
        if let Some(r) = data.reminders.iter_mut().find(|r| r.title == title && r.day == day) { r.lead |= REMINDER_COUNTDOWN; }
        else {
            if data.reminders.len() >= MAX_REMINDERS { return Err(persian_text(&format!("بیش از {} یادآور نمی‌شود. یکی را حذف کنید.", MAX_REMINDERS))); }
            data.reminders.push(Rem { day, minute: 540, repeat: 2, lead: REMINDER_COUNTDOWN, title: title.chars().take(117).collect(), last: if day == roozpod_core::today() && 540 <= crate::now_minute() { day } else { 0 }, ..Default::default() });
        }
    }
    changed(&app);
    Ok(())
}
