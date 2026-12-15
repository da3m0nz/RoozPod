//! The notes page's commands.
use crate::data::{Note, MAX_NOTES};
use crate::reminders::changed;
use crate::State;
use serde::Serialize;
use tauri::AppHandle;

/// A note's text without its marks, checklist boxes as ☐ and ☑, for the day card and the tray.
pub fn plain(text: &str) -> String {
    let mut out = String::new();
    for (k, line) in text.lines().enumerate() {
        if k > 0 { out.push('\n'); }
        let line = if let Some(r) = line.strip_prefix("[ ] ") { out.push_str("☐ "); r }
            else if let Some(r) = line.strip_prefix("[x] ").or_else(|| line.strip_prefix("[X] ")) { out.push_str("☑ "); r }
            else if let Some(r) = line.strip_prefix("- ") { out.push_str("• "); r }
            else { line };
        let mut rest = line;
        while !rest.is_empty() {
            // [words](https://…) keeps its words
            if rest.starts_with('[') {
                if let Some(close) = rest.find("](") {
                    let after = &rest[close + 2..];
                    if (after.starts_with("http://") || after.starts_with("https://") || after.starts_with("www.")) && !rest[1..close].contains('\n') {
                        if let Some(end) = after.find(')') {
                            if !after[..end].contains(' ') { out.push_str(&strip_marks(&rest[1..close])); rest = &after[end + 1..]; continue; }
                        }
                    }
                }
            }
            let c = rest.chars().next().unwrap();
            if ["**", "__", "~~", "''"].iter().any(|m| rest.starts_with(m)) { rest = &rest[2..]; continue; }
            out.push(c);
            rest = &rest[c.len_utf8()..];
        }
    }
    out
}
fn strip_marks(s: &str) -> String { let mut s = s.to_string(); for m in ["**", "__", "~~", "''"] { s = s.replace(m, ""); } s }

/// The first `keep` characters, on whole words, with "…" when cut.
pub fn excerpt(s: &str, keep: usize) -> String {
    let flat: String = s.split('\n').filter(|l| !l.trim().is_empty()).collect::<Vec<_>>().join(" ـ ");
    if flat.chars().count() <= keep { return flat; }
    let cut: String = flat.chars().take(keep).collect();
    let cut = cut.rsplit_once(' ').map(|(a, _)| a.to_string()).unwrap_or(cut);
    format!("{}…", cut.trim_end())
}

#[derive(Serialize)]
pub struct Row { pub index: usize, pub text: String, pub color: i32, pub pinned: bool, pub day: i32, pub date: String }

#[tauri::command]
pub fn notes(state: tauri::State<State>) -> Vec<Row> {
    let data = state.data.lock().unwrap();
    let engine = state.engine.lock().unwrap();
    data.notes.iter().enumerate().map(|(i, n)| Row {
        index: i, text: n.text.clone(), color: n.color, pinned: n.pinned, day: n.day,
        date: if n.day != 0 { engine.date_label(roozpod_core::PERSIAN, n.day, false) } else { String::new() },
    }).collect()
}

/// Adds a note, or replaces note `index`.
#[tauri::command]
pub fn save_note(app: AppHandle, state: tauri::State<State>, index: Option<usize>, text: String, color: i32, day: i32) -> Result<(), String> {
    let text = text.trim_end().to_string();
    if plain(&text).trim().is_empty() { return Err("یادداشت خالی است.".into()); }
    if text.len() >= 1000 { return Err("یادداشت بلند است. کوتاه‌ترش کنید.".into()); }
    {
        let mut data = state.data.lock().unwrap();
        match index.and_then(|i| data.notes.get_mut(i)) {
            Some(n) => { n.text = text; n.color = color & 3; n.day = day; }
            None => {
                if data.notes.len() >= MAX_NOTES { return Err(roozpod_core::persian_text(&format!("بیش از {} یادداشت نمی‌شود. یکی را حذف کنید.", MAX_NOTES))); }
                data.notes.insert(0, Note { text, color: color & 3, day, ..Default::default() });
            }
        }
    }
    changed(&app);
    Ok(())
}

#[tauri::command]
pub fn delete_note(app: AppHandle, state: tauri::State<State>, index: usize) {
    { let mut d = state.data.lock().unwrap(); if index < d.notes.len() { d.notes.remove(index); } }
    changed(&app);
}

#[tauri::command]
pub fn pin_note(app: AppHandle, state: tauri::State<State>, index: usize) {
    { let mut d = state.data.lock().unwrap(); if let Some(n) = d.notes.get_mut(index) { n.pinned = !n.pinned; } }
    changed(&app);
}

/// Ticks or unticks line `line` of a checklist.
#[tauri::command]
pub fn toggle_check(app: AppHandle, state: tauri::State<State>, index: usize, line: usize) {
    {
        let mut d = state.data.lock().unwrap();
        let Some(n) = d.notes.get_mut(index) else { return };
        let lines: Vec<String> = n.text.split('\n').enumerate().map(|(k, l)| {
            if k != line { l.to_string() }
            else if let Some(r) = l.strip_prefix("[ ] ") { format!("[x] {r}") }
            else if let Some(r) = l.strip_prefix("[x] ").or_else(|| l.strip_prefix("[X] ")) { format!("[ ] {r}") }
            else { l.to_string() }
        }).collect();
        n.text = lines.join("\n");
    }
    changed(&app);
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn plain_text() {
        assert_eq!(plain("**خرید** از [فروشگاه](https://a.ir/x)\n[ ] نان\n[x] شیر\n- یک"), "خرید از فروشگاه\n☐ نان\n☑ شیر\n• یک");
        assert_eq!(plain("[not a link](ftp://x)"), "[not a link](ftp://x)");
        assert_eq!(excerpt("یک دو سه چهار", 8), "یک دو…");
    }
}
