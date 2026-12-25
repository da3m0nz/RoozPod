//! Personal calendars: up to five read-only iCal addresses (Google Calendar's private address,
//! Outlook, iCloud). Their events for the coming week show on the day card, and, if turned on,
//! a card comes ten minutes before each meeting. The addresses are private, so they are kept
//! where RoozPod 1 kept them: sealed with Windows' DPAPI in the registry, or in the Mac's keychain.
use crate::ical::{self, Event};
use crate::State;
use roozpod_core::persian_text;
use serde::Serialize;
use std::sync::Mutex;
use std::time::Instant;
use tauri::{AppHandle, Emitter, Manager};

pub const MAX_FEEDS: usize = 5;
const LIMIT: u64 = 4 * 1024 * 1024;

#[derive(Default)]
struct Feeds { urls: Vec<String>, events: Vec<Event>, from_day: i32, busy: bool, failed: bool, ok: bool, last: Option<Instant>, alerted: Vec<(i64, String)> }
static FEEDS: Mutex<Option<Feeds>> = Mutex::new(None);

fn with<R>(f: impl FnOnce(&mut Feeds) -> R) -> R {
    let mut g = FEEDS.lock().unwrap();
    if g.is_none() { *g = Some(Feeds { urls: parse(&load()).unwrap_or_default(), ..Default::default() }); }
    f(g.as_mut().unwrap())
}

/// The addresses in a text, one per line: HTTPS only, no password in them, at most five, no repeats.
pub fn parse(text: &str) -> Result<Vec<String>, String> {
    let mut out: Vec<String> = Vec::new();
    for line in text.lines().map(str::trim).filter(|l| !l.is_empty()) {
        let line = match line.strip_prefix("webcal://") { Some(r) => format!("https://{r}"), None => line.to_string() };
        let Some(rest) = line.strip_prefix("https://") else { return Err("هر نشانی باید با https:// شروع شود.".into()) };
        let host = rest.split(['/', '?', '#']).next().unwrap_or("");
        if host.is_empty() || host.contains('@') || line.len() > 2047 || line.chars().any(|c| c.is_whitespace() || c == '"' || c == '\\') {
            return Err("نشانی درست نیست.".into());
        }
        if out.len() == MAX_FEEDS { return Err("حداکثر پنج تقویم.".into()); }
        if !out.contains(&line) { out.push(line); }
    }
    Ok(out)
}

// ---------- keeping the addresses ----------

#[cfg(windows)]
mod store {
    use windows_sys::Win32::Foundation::LocalFree;
    use windows_sys::Win32::Security::Cryptography::{CryptProtectData, CryptUnprotectData, CRYPTPROTECT_UI_FORBIDDEN, CRYPT_INTEGER_BLOB};
    use winreg::{enums::*, RegKey};
    const KEY: &str = r"Software\RoozPod";
    pub fn load() -> String {
        let Ok(k) = RegKey::predef(HKEY_CURRENT_USER).open_subkey(KEY) else { return String::new() };
        let Ok(v) = k.get_raw_value("Subscriptions") else { return String::new() };
        let mut sealed = CRYPT_INTEGER_BLOB { cbData: v.bytes.len() as u32, pbData: v.bytes.as_ptr() as *mut u8 };
        let mut plain = CRYPT_INTEGER_BLOB { cbData: 0, pbData: std::ptr::null_mut() };
        unsafe {
            if CryptUnprotectData(&mut sealed, std::ptr::null_mut(), std::ptr::null_mut(), std::ptr::null_mut(), std::ptr::null_mut(), CRYPTPROTECT_UI_FORBIDDEN, &mut plain) == 0 { return String::new(); }
            let bytes = std::slice::from_raw_parts(plain.pbData, plain.cbData as usize);
            let text = String::from_utf8_lossy(bytes.strip_suffix(&[0]).unwrap_or(bytes)).into_owned();
            LocalFree(plain.pbData as _);
            text
        }
    }
    pub fn save(text: &str) -> bool {
        let Ok((k, _)) = RegKey::predef(HKEY_CURRENT_USER).create_subkey(KEY) else { return false };
        if text.is_empty() { let _ = k.delete_value("Subscriptions"); return true; }
        let mut bytes = text.as_bytes().to_vec();
        bytes.push(0);   // as RoozPod 1 wrote it
        let mut plain = CRYPT_INTEGER_BLOB { cbData: bytes.len() as u32, pbData: bytes.as_mut_ptr() };
        let mut sealed = CRYPT_INTEGER_BLOB { cbData: 0, pbData: std::ptr::null_mut() };
        let name: Vec<u16> = "RoozPod\0".encode_utf16().collect();
        unsafe {
            if CryptProtectData(&mut plain, name.as_ptr(), std::ptr::null_mut(), std::ptr::null_mut(), std::ptr::null_mut(), CRYPTPROTECT_UI_FORBIDDEN, &mut sealed) == 0 { return false; }
            let out = std::slice::from_raw_parts(sealed.pbData, sealed.cbData as usize).to_vec();
            LocalFree(sealed.pbData as _);
            k.set_raw_value("Subscriptions", &winreg::RegValue { bytes: out, vtype: REG_BINARY }).is_ok()
        }
    }
}

#[cfg(target_os = "macos")]
mod store {
    use security_framework::passwords::{delete_generic_password, get_generic_password, set_generic_password};
    const SERVICE: &str = "io.github.da3m0nz.RoozPod.ical";
    const ACCOUNT: &str = "subscriptions";
    pub fn load() -> String { get_generic_password(SERVICE, ACCOUNT).map(|b| String::from_utf8_lossy(&b).into_owned()).unwrap_or_default() }
    pub fn save(text: &str) -> bool {
        if text.is_empty() { let _ = delete_generic_password(SERVICE, ACCOUNT); return true; }
        set_generic_password(SERVICE, ACCOUNT, text.as_bytes()).is_ok()
    }
}

// There is no Linux version; a plain file is enough to try the app while building it.
#[cfg(not(any(windows, target_os = "macos")))]
mod store {
    fn path() -> std::path::PathBuf { std::env::temp_dir().join("roozpod-feeds.txt") }
    pub fn load() -> String { std::fs::read_to_string(path()).unwrap_or_default() }
    pub fn save(text: &str) -> bool { std::fs::write(path(), text).is_ok() }
}

fn load() -> String { store::load() }

// ---------- fetching ----------

/// Fetches the calendars in the background: every 15 minutes (5 after a failure), and when the day changes.
pub fn maybe_fetch(app: &AppHandle, now: bool) {
    let mask = app.state::<State>().settings.lock().unwrap().mask;
    let today = roozpod_core::today();
    let urls = with(|f| {
        if f.urls.is_empty() || f.busy || mask & 8 == 0 || mask & (1 << 8) == 0 { return None; }
        let wait = if f.failed { 300 } else { 900 };
        if !now && f.from_day == today && f.last.is_some_and(|t| t.elapsed().as_secs() < wait) { return None; }
        f.busy = true;
        f.last = Some(Instant::now());
        Some(f.urls.clone())
    });
    let Some(urls) = urls else { return };
    let app = app.clone();
    std::thread::spawn(move || {
        let (from, until) = (ical::local_midnight(today), ical::local_midnight(today + AHEAD_DAYS));
        let agent = ureq::AgentBuilder::new().timeout(std::time::Duration::from_secs(20)).redirects(5).build();
        let mut events = Vec::new();
        let mut failed = false;
        for u in &urls {
            let body = agent.get(u).call().ok().and_then(|r| {
                // only HTTPS, even after a redirect
                if !r.get_url().starts_with("https://") { return None; }
                let mut body = String::new();
                std::io::Read::read_to_string(&mut std::io::Read::take(r.into_reader(), LIMIT), &mut body).ok()?;
                Some(body)
            });
            let parsed = body.as_deref().and_then(|b| ical::events(b, from, until));
            if parsed.is_some() { if let Some(b) = &body { keep(&app, u, b); } } else { failed = true; }
            // without internet: the calendar as it was last read
            match parsed.or_else(|| kept(&app, u).and_then(|b| ical::events(&b, from, until))) { Some(e) => events.extend(e), None => {} }
        }
        events.sort_by_key(|e| e.start);
        with(|f| {
            f.busy = false;
            f.failed = failed;
            f.ok = !failed;
            if f.urls == urls { f.events = events; f.from_day = today; }
        });
        let _ = app.emit("data", ());
    });
}

/// How many days of events are read from each calendar.
const AHEAD_DAYS: i32 = 90;

/// Each calendar's last file is kept on this computer, so its events still show without internet.
fn kept_path(app: &AppHandle, url: &str) -> Option<std::path::PathBuf> {
    use std::hash::{Hash, Hasher};
    let mut h = std::collections::hash_map::DefaultHasher::new();
    url.hash(&mut h);
    app.path().app_local_data_dir().ok().map(|d| d.join("feeds").join(format!("{:016x}.ics", h.finish())))
}
fn keep(app: &AppHandle, url: &str, body: &str) {
    let Some(p) = kept_path(app, url) else { return };
    if let Some(d) = p.parent() { let _ = std::fs::create_dir_all(d); }
    let _ = std::fs::write(p, body);
}
fn kept(app: &AppHandle, url: &str) -> Option<String> { std::fs::read_to_string(kept_path(app, url)?).ok() }
/// Removes the files of calendars no longer listed.
fn forget_others(app: &AppHandle, urls: &[String]) {
    let Some(dir) = app.path().app_local_data_dir().ok().map(|d| d.join("feeds")) else { return };
    let keep: Vec<_> = urls.iter().filter_map(|u| kept_path(app, u)).collect();
    for e in std::fs::read_dir(dir).into_iter().flatten().flatten() { if !keep.contains(&e.path()) { let _ = std::fs::remove_file(e.path()); } }
}
/// The size of the calendars kept on disk, in bytes.
pub fn kept_size(app: &AppHandle) -> u64 {
    let Some(dir) = app.path().app_local_data_dir().ok().map(|d| d.join("feeds")) else { return 0 };
    std::fs::read_dir(dir).into_iter().flatten().flatten().filter_map(|e| e.metadata().ok()).map(|m| m.len()).sum()
}

fn hhmm(t: i64) -> String {
    use chrono::TimeZone;
    chrono::Local.timestamp_opt(t, 0).single().map(|d| { use chrono::Timelike; persian_text(&roozpod_core::hm(d.hour() as i64, d.minute() as i64)) }).unwrap_or_default()
}

/// The personal events of a day, as lines for the day card: «۰۹:۳۰ جلسهٔ تیم».
pub fn day_lines(j: i32) -> Vec<String> {
    let (a, b) = (ical::local_midnight(j), ical::local_midnight(j + 1));
    with(|f| f.events.iter().filter(|e| e.start < b && (if e.end > e.start { e.end > a } else { e.start >= a }))
        .map(|e| if e.all_day || e.start < a { e.title.clone() } else { format!("{} {}", hhmm(e.start), e.title) }).collect())
}

/// Called every 20 seconds: a card ten minutes before each meeting, if turned on.
pub fn alert_tick(app: &AppHandle) {
    if !app.state::<State>().settings.lock().unwrap().meeting_alert { return; }
    let now = chrono::Utc::now().timestamp();
    let due: Vec<Event> = with(|f| {
        let due: Vec<Event> = f.events.iter().filter(|e| !e.all_day && e.start > now && e.start - now <= 600 && !f.alerted.contains(&(e.start, e.title.clone()))).cloned().collect();
        f.alerted.extend(due.iter().map(|e| (e.start, e.title.clone())));
        f.alerted.retain(|(s, _)| *s > now - 86400);
        due
    });
    for e in due {
        let mins = ((e.start - now + 59) / 60).max(1);
        crate::notice::show(app, "قرار", &e.title, &persian_text(&format!("{mins} دقیقهٔ دیگر ـ ساعت {}", hhmm(e.start))));
    }
}

// ---------- the settings page ----------

#[derive(Serialize)]
pub struct FeedsInfo { text: String, status: String, count: usize }

#[tauri::command]
pub fn feeds_info() -> FeedsInfo {
    with(|f| FeedsInfo {
        text: f.urls.join("\n"),
        count: f.urls.len(),
        status: if f.urls.is_empty() { "تقویمی متصل نیست".into() } else if f.busy { "در حال دریافت رویدادها…".into() }
            else if f.failed { "دریافت بعضی تقویم‌ها ناموفق بود".into() } else if f.ok { "آخرین دریافت موفق بود".into() } else { "آمادهٔ دریافت".into() },
    })
}

/// Saves the addresses (an empty text disconnects them all) and fetches the calendars.
#[tauri::command]
pub fn save_feeds(app: AppHandle, text: String) -> Result<(), String> {
    let urls = parse(&text)?;
    if !store::save(&urls.join("\n")) { return Err("ذخیرهٔ نشانی‌ها انجام نشد.".into()); }
    forget_others(&app, &urls);
    with(|f| *f = Feeds { urls, ..Default::default() });
    maybe_fetch(&app, true);
    let _ = app.emit("data", ());
    Ok(())
}

#[cfg(test)]
mod tests {
    #[test]
    fn addresses() {
        assert_eq!(super::parse(" https://calendar.google.com/x/basic.ics \n\nwebcal://p01.icloud.com/a").unwrap(),
            vec!["https://calendar.google.com/x/basic.ics", "https://p01.icloud.com/a"]);
        assert!(super::parse("http://example.com/a.ics").is_err());
        assert!(super::parse("https://user:pw@example.com/a.ics").is_err());
    }
}
