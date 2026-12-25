//! Reminders and notes shared through a cloud folder (iCloud Drive, OneDrive, Dropbox):
//! RoozPod-sync.txt in RoozPod 1's format, so 1.x and 2 computers can share it. The newer file wins;
//! turning sync on where a file already is puts the two sets together, so nothing is lost.
use crate::data::{Note, Rem, MAX_REMINDERS};
use crate::State;
use roozpod_core::{from_day, persian_text, to_day, Date, PERSIAN, REMINDER_COUNTDOWN};
use serde::Serialize;
use std::path::PathBuf;
use std::sync::Mutex;
use std::time::SystemTime;
use tauri::{AppHandle, Emitter, Manager};

const HEADER: &str = "RoozPod sync 1";
const FILE: &str = "RoozPod-sync.txt";

/// What was last written or read (so a change of our own is not read back), the file's time, and the last sync in words.
struct Seen { text: String, modified: Option<SystemTime>, words: String }
static SEEN: Mutex<Seen> = Mutex::new(Seen { text: String::new(), modified: None, words: String::new() });

fn file(app: &AppHandle) -> Option<PathBuf> {
    let s = app.state::<State>().settings.lock().unwrap().clone();
    if !s.sync || s.sync_path.is_empty() { return None; }
    Some(PathBuf::from(s.sync_path).join(FILE))
}

fn ymd(j: i32) -> String {
    if j == 0 { return "0000/00/00".into(); }
    let d = from_day(PERSIAN, j);
    format!("{:04}/{:02}/{:02}", d.y, d.m, d.d)
}
fn day_of(s: &str) -> Option<i32> {
    let mut p = s.split('/').map(|x| x.parse::<i32>().ok());
    let (y, m, d) = (p.next()??, p.next()??, p.next()??);
    Some(if y == 0 { 0 } else { to_day(PERSIAN, Date { y, m, d }) })
}

pub fn to_text(reminders: &[Rem], notes: &[Note]) -> String {
    let mut out = format!("{HEADER}\n");
    for r in reminders.iter().filter(|r| !r.title.is_empty()) {
        let lead = (r.lead & 3).min(2) | (r.lead & REMINDER_COUNTDOWN);
        out += &format!("R\t{}\t{:02}:{:02}\t{}\t{}\t{}", ymd(r.day), r.minute / 60, r.minute % 60, r.repeat, lead, r.title.replace(['\t', '\n'], " "));
        if !r.note.is_empty() { out += "\t"; out += &r.note.replace(['\t', '\n'], " "); }
        out += "\n";
    }
    for n in notes.iter().filter(|n| !n.text.is_empty()) {
        let text = n.text.replace('\\', "\\\\").replace('\n', "\\n").replace('\t', "\\t");
        out += &format!("N\t{}\t{}\t{}\t{text}\n", n.color & 3, n.pinned as i32, ymd(n.day));
    }
    out
}

/// The reminders and notes in a sync file, or None if it is not one.
pub fn from_text(text: &str) -> Option<(Vec<Rem>, Vec<Note>)> {
    let mut lines = text.lines();
    if !lines.next()?.starts_with(HEADER) { return None; }
    let (mut rs, mut ns) = (Vec::new(), Vec::new());
    for row in lines {
        let f: Vec<&str> = row.trim_end_matches('\r').split('\t').collect();
        match f.first() {
            Some(&"R") if f.len() >= 6 && rs.len() < MAX_REMINDERS => {
                let Some(day) = day_of(f[1]).filter(|&d| d != 0) else { continue };
                let (h, m) = f[2].split_once(':').and_then(|(h, m)| Some((h.parse::<i32>().ok()?, m.parse::<i32>().ok()?))).unwrap_or((9, 0));
                let repeat = f[3].parse().unwrap_or(0);
                let lead: i32 = f[4].parse().unwrap_or(0);
                if f[5].is_empty() { continue; }
                rs.push(Rem { day, minute: h * 60 + m, repeat: if (0..5).contains(&repeat) { repeat } else { 0 },
                    lead: if (lead & 3) < 3 && lead <= (2 | REMINDER_COUNTDOWN) { lead } else { 0 },
                    title: f[5].to_string(), note: f.get(6).unwrap_or(&"").to_string(), ..Default::default() });
            }
            Some(&"N") if f.len() >= 5 => {
                let rest = f[4..].join("\t");
                let mut text = String::new();
                let mut it = rest.chars();
                while let Some(c) = it.next() {
                    if c == '\\' { match it.next() { Some('n') => text.push('\n'), Some('t') => text.push('\t'), Some(o) => text.push(o), None => {} } }
                    else { text.push(c); }
                }
                if text.is_empty() { continue; }
                ns.push(Note { text, color: f[1].parse::<i32>().unwrap_or(0) & 3, pinned: f[2] != "0", day: day_of(f[3]).unwrap_or(0), ..Default::default() });
            }
            _ => {}
        }
    }
    Some((rs, ns))
}

fn stamp(what: &str) -> String {
    use chrono::Timelike;
    let t = chrono::Local::now();
    persian_text(&format!("{what} ساعت {}", roozpod_core::hm(t.hour() as i64, t.minute() as i64)))
}

/// Writes the sync file after a change, if sync is on.
pub fn write(app: &AppHandle) {
    let Some(path) = file(app) else { return };
    let text = { let st = app.state::<State>(); let d = st.data.lock().unwrap(); to_text(&d.reminders, &d.notes) };
    let mut seen = SEEN.lock().unwrap();
    if seen.text == text { return; }
    match std::fs::write(&path, &text) {
        Ok(()) => { seen.text = text; seen.modified = std::fs::metadata(&path).and_then(|m| m.modified()).ok(); seen.words = stamp("ذخیره شد"); }
        Err(_) => seen.words = "نوشتن در پوشه انجام نشد.".into(),
    }
    drop(seen);
    let _ = app.emit("sync", ());
}

/// Reads the file if another computer changed it (every 20 seconds); with `merge`, keeps what is here too.
pub fn read(app: &AppHandle, merge: bool) {
    let Some(path) = file(app) else { return };
    let Ok(modified) = std::fs::metadata(&path).and_then(|m| m.modified()) else { return };
    if !merge && SEEN.lock().unwrap().modified == Some(modified) { return; }
    let Ok(text) = std::fs::read_to_string(&path) else { return };
    SEEN.lock().unwrap().modified = Some(modified);
    if !merge && SEEN.lock().unwrap().text == text { return; }
    let Some((mut rs, mut ns)) = from_text(&text) else { return };
    {
        let st = app.state::<State>();
        let mut d = st.data.lock().unwrap();
        // what this computer already knew: when a reminder last rang, where a note sat on the desktop
        for r in rs.iter_mut() {
            if let Some(o) = d.reminders.iter().find(|o| o.day == r.day && o.minute == r.minute && o.title == r.title) { r.last = o.last; r.lead_last = o.lead_last; }
        }
        for n in ns.iter_mut() {
            if let Some(o) = d.notes.iter().find(|o| o.text == n.text) { n.x = o.x; n.y = o.y; }
        }
        if merge {
            for o in d.reminders.iter() {
                if !rs.iter().any(|r| r.day == o.day && r.minute == o.minute && r.title == o.title) && rs.len() < MAX_REMINDERS { rs.push(o.clone()); }
            }
            for o in d.notes.iter() { if !ns.iter().any(|n| n.text == o.text) { ns.push(o.clone()); } }
        }
        d.reminders = rs;
        d.notes = ns;
        let mut seen = SEEN.lock().unwrap();
        // after a merge the file is written again with both sets; otherwise it already matches
        seen.text = if merge { String::new() } else { to_text(&d.reminders, &d.notes) };
        seen.words = stamp("به‌روز شد");
    }
    crate::reminders::changed(app);
    let _ = app.emit("sync", ());
}

/// The folder RoozPod suggests: iCloud Drive, then OneDrive, then Documents.
fn default_folder(app: &AppHandle) -> String {
    let home = app.path().home_dir().unwrap_or_default();
    let icloud = home.join("Library/Mobile Documents/com~apple~CloudDocs");
    let onedrive = std::env::var_os("OneDrive").map(PathBuf::from).unwrap_or_else(|| home.join("OneDrive"));
    let docs = app.path().document_dir().unwrap_or(home);
    [icloud, onedrive].into_iter().find(|p| p.is_dir()).unwrap_or(docs).to_string_lossy().into_owned()
}

#[derive(Serialize)]
pub struct SyncInfo { on: bool, path: String, words: String }

#[tauri::command]
pub fn sync_info(state: tauri::State<State>) -> SyncInfo {
    let s = state.settings.lock().unwrap();
    SyncInfo { on: s.sync, path: s.sync_path.clone(), words: SEEN.lock().unwrap().words.clone() }
}

/// Turns sync on (in the chosen or suggested folder, putting both sets together) or off.
#[tauri::command]
pub fn set_sync(app: AppHandle, on: bool) {
    {
        let st = app.state::<State>();
        let mut s = st.settings.lock().unwrap();
        s.sync = on;
        if on && s.sync_path.is_empty() { drop(s); let f = default_folder(&app); st.settings.lock().unwrap().sync_path = f; }
        st.settings.lock().unwrap().save(&app);
    }
    *SEEN.lock().unwrap() = Seen { text: String::new(), modified: None, words: String::new() };
    if on { read(&app, true); write(&app); }
    let _ = app.emit("settings", ());   // the windows keep a copy of the settings
}

/// Asks for another folder, then syncs there.
#[tauri::command]
pub async fn choose_sync_folder(app: AppHandle) {
    use tauri_plugin_dialog::DialogExt;
    let Some(dir) = app.dialog().file().set_title("پوشهٔ همگام‌سازی").blocking_pick_folder() else { return };
    let Ok(dir) = dir.into_path() else { return };
    {
        let st = app.state::<State>();
        st.settings.lock().unwrap().sync_path = dir.to_string_lossy().into_owned();
    }
    set_sync(app, true);
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn round_trip() {
        let rs = vec![Rem { day: to_day(PERSIAN, Date { y: 1405, m: 9, d: 25 }), minute: 545, repeat: 2, lead: 1 | REMINDER_COUNTDOWN, title: "تولد مریم".into(), note: "کیک".into(), ..Default::default() }];
        let ns = vec![Note { text: "خرید\n[ ] نان\tو \\ شیر".into(), color: 2, pinned: true, day: 0, ..Default::default() }];
        let t = to_text(&rs, &ns);
        assert!(t.starts_with("RoozPod sync 1\nR\t1405/09/25\t09:05\t2\t5\tتولد مریم\tکیک\nN\t2\t1\t0000/00/00\t"));
        let (r2, n2) = from_text(&t).unwrap();
        assert_eq!((r2[0].day, r2[0].minute, r2[0].repeat, r2[0].lead, r2[0].title.as_str(), r2[0].note.as_str()), (rs[0].day, 545, 2, 5, "تولد مریم", "کیک"));
        assert_eq!((n2[0].text.as_str(), n2[0].color, n2[0].pinned, n2[0].day), (ns[0].text.as_str(), 2, true, 0));
        assert!(from_text("something else").is_none());
    }
}
