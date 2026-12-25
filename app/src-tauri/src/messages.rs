//! Short messages from RoozPod's maker («یلداتون مبارک»), shown once with the notice card.
//!
//! They are read from one public file, messages.json on the repository's `messages` branch, every
//! two hours (nothing about the computer is sent). Each message:
//!   {"id": "yalda-1405", "title": "یلدا مبارک", "text": "…", "at": "2026-12-21T19:00:00+03:30",
//!    "until": "2026-12-22T06:00:00+03:30", "os": "all"}
//! `at` (optional): not before then, so a message written ahead shows at that moment; `until`
//! (optional, three days after `at` when left out): not after then; `os`: "all", "windows" or
//! "macos". A message shows once per computer; the ids already shown are kept in messages-seen.json.
//! «پیام‌های روزپاد» in the settings turns them off.
use crate::State;
use serde::Deserialize;
use std::sync::Mutex;
use std::time::{Duration, Instant};
use tauri::{AppHandle, Manager};

const URL: &str = "https://raw.githubusercontent.com/da3m0nz/RoozPod/messages/messages.json";

#[derive(Clone, Deserialize)]
struct Message {
    id: String,
    #[serde(default)] title: String,
    #[serde(default)] text: String,
    #[serde(default)] at: Option<String>,
    #[serde(default)] until: Option<String>,
    #[serde(default)] os: Option<String>,
}

#[derive(Deserialize)]
struct File { #[serde(default)] messages: Vec<Message> }

static LIST: Mutex<Vec<Message>> = Mutex::new(Vec::new());

fn time(s: &Option<String>) -> Option<i64> { s.as_deref().and_then(|t| chrono::DateTime::parse_from_rfc3339(t).ok()).map(|t| t.timestamp()) }

/// Whether a message is for this computer and due at `now` (seconds).
fn due(m: &Message, now: i64) -> bool {
    let os = m.os.as_deref().unwrap_or("all");
    let here = if cfg!(windows) { "windows" } else { "macos" };
    if os != "all" && os != here { return false; }
    let at = time(&m.at);
    let until = time(&m.until).or(at.map(|a| a + 3 * 86400));
    at.is_none_or(|a| now >= a) && until.is_none_or(|u| now < u) && !(m.title.is_empty() && m.text.is_empty())
}

fn seen_path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_data_dir().ok().map(|d| d.join("messages-seen.json")) }
fn seen(app: &AppHandle) -> Vec<String> {
    seen_path(app).and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default()
}

/// Called every 20 seconds: reads the file every two hours, and shows what is due.
pub fn tick(app: &AppHandle) {
    static LAST: Mutex<Option<Instant>> = Mutex::new(None);
    static STARTED: Mutex<Option<Instant>> = Mutex::new(None);
    if !app.state::<State>().settings.lock().unwrap().messages { return; }
    let started = *STARTED.lock().unwrap().get_or_insert_with(Instant::now);
    if started.elapsed() >= Duration::from_secs(45) {
        let mut last = LAST.lock().unwrap();
        if last.is_none_or(|t| t.elapsed() >= Duration::from_secs(2 * 3600)) {
            *last = Some(Instant::now());
            let h = app.clone();
            std::thread::spawn(move || {
                // ROOZPOD_MESSAGES_URL: another file, for checking a message before it is sent
                let url = std::env::var("ROOZPOD_MESSAGES_URL").unwrap_or_else(|_| URL.to_string());
                let text = crate::online::agent().get(&url).call().ok().and_then(|r| r.into_string().ok()).filter(|t| serde_json::from_str::<File>(t).is_ok());
                // kept on disk, so a message written ahead still shows on a day without internet
                let path = h.path().app_local_data_dir().ok().map(|d| d.join("messages.json"));
                match (&text, &path) {
                    (Some(t), Some(p)) => { let _ = std::fs::create_dir_all(p.parent().unwrap()); let _ = std::fs::write(p, t); }
                    _ => {}
                }
                let text = text.or_else(|| std::fs::read_to_string(path?).ok());
                if let Some(f) = text.and_then(|t| serde_json::from_str::<File>(&t).ok()) { *LIST.lock().unwrap() = f.messages; }
            });
        }
    }
    let now = chrono::Utc::now().timestamp();
    let list = LIST.lock().unwrap().clone();
    if list.is_empty() { return; }
    let mut shown = seen(app);
    let mut changed = false;
    let fresh: Vec<&Message> = list.iter().filter(|m| due(m, now) && !shown.contains(&m.id)).collect();
    for m in fresh {
        crate::notice::show(app, "پیام روزپاد", &m.title, &m.text);
        shown.push(m.id.clone());
        changed = true;
    }
    if changed {
        // only the ids still in the file are worth keeping
        shown.retain(|id| list.iter().any(|m| &m.id == id));
        if let Some(p) = seen_path(app) {
            let _ = std::fs::create_dir_all(p.parent().unwrap());
            let _ = std::fs::write(p, serde_json::to_vec(&shown).unwrap_or_default());
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn m(at: Option<&str>, until: Option<&str>, os: &str) -> Message {
        Message { id: "x".into(), title: "t".into(), text: String::new(), at: at.map(Into::into), until: until.map(Into::into), os: Some(os.into()) }
    }
    #[test]
    fn when_a_message_shows() {
        let at = chrono::DateTime::parse_from_rfc3339("2026-12-21T19:00:00+03:30").unwrap().timestamp();
        let yalda = m(Some("2026-12-21T19:00:00+03:30"), Some("2026-12-22T06:00:00+03:30"), "all");
        assert!(!due(&yalda, at - 60));
        assert!(due(&yalda, at));
        assert!(!due(&yalda, at + 12 * 3600));
        // no end: three days
        let open = m(Some("2026-12-21T19:00:00+03:30"), None, "all");
        assert!(due(&open, at + 2 * 86400) && !due(&open, at + 4 * 86400));
        // another system's message
        let other = m(None, None, if cfg!(windows) { "macos" } else { "windows" });
        assert!(!due(&other, at));
        assert!(due(&m(None, None, "all"), at));
    }
}
