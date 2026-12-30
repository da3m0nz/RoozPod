//! «امروز در تاریخ» from the Persian Wikipedia, new releases of RoozPod (and installing them),
//! and the qibla.
use crate::State;
use serde::Serialize;
use std::collections::HashMap;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Mutex;
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter, Manager};

// ---------- this day in history ----------

/// The Gregorian months as Persian Wikipedia names its date pages.
const WIKI_MONTHS: [&str; 12] = ["ژانویه", "فوریه", "مارس", "آوریل", "مه", "ژوئن", "ژوئیه", "اوت", "سپتامبر", "اکتبر", "نوامبر", "دسامبر"];
/// Wikipedia's date pages read so far, by title («۳_دی», «۲۴_دسامبر»): their newest lines and when
/// they were read (Unix time). The same every year, so they are kept on disk (`history.json`)
/// and the next three months are read ahead, for days without internet.
static PAGES: Mutex<Option<HashMap<String, (Vec<String>, i64)>>> = Mutex::new(None);
static ASKED: Mutex<Vec<(i32, Instant)>> = Mutex::new(Vec::new());
static AHEAD: AtomicBool = AtomicBool::new(false);
/// How many days are read ahead, and after how long a page is read again.
const AHEAD_DAYS: i32 = 90;
const PAGE_DAYS: i64 = 60;

fn unix_now() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0) }
fn pages_path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_local_data_dir().ok().map(|d| d.join("history.json")) }
fn with_pages<R>(app: &AppHandle, f: impl FnOnce(&mut HashMap<String, (Vec<String>, i64)>) -> R) -> R {
    let mut p = PAGES.lock().unwrap();
    let map = p.get_or_insert_with(|| pages_path(app).and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default());
    f(map)
}
fn save_pages(app: &AppHandle) {
    let Some(path) = pages_path(app) else { return };
    let bytes = with_pages(app, |m| serde_json::to_vec(m).unwrap_or_default());
    if let Some(d) = path.parent() { let _ = std::fs::create_dir_all(d); }
    let tmp = path.with_extension("tmp");
    if std::fs::write(&tmp, bytes).is_ok() { let _ = std::fs::rename(tmp, path); }
}
/// The size of the pages kept on disk, in bytes, and how many days ahead are ready.
pub fn history_kept(app: &AppHandle) -> (u64, i32) {
    let size = pages_path(app).and_then(|p| std::fs::metadata(p).ok()).map_or(0, |m| m.len());
    let today = roozpod_core::today();
    let ready = with_pages(app, |m| (today..today + AHEAD_DAYS).take_while(|&j| { let (a, b) = titles(j); m.contains_key(&a) && m.contains_key(&b) }).count());
    (size, ready as i32)
}

/// Iran's events are on the Persian date's page («۳_دی»), the world's on the Gregorian one («۲۴_دسامبر»).
fn titles(day: i32) -> (String, String) {
    let d = roozpod_core::from_day(roozpod_core::PERSIAN, day);
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, day);
    (roozpod_core::persian_text(&format!("{}_{}", d.d, roozpod_core::MONTHS[roozpod_core::PERSIAN][(d.m as usize + 11) % 12])),
     roozpod_core::persian_text(&format!("{}_{}", g.d, WIKI_MONTHS[(g.m as usize + 11) % 12])))
}

/// A page's newest lines; None when Wikipedia could not be reached.
fn read_page(title: &str) -> Option<Vec<String>> {
    let body = crate::online::agent().get("https://fa.wikipedia.org/w/api.php")
        .query("action", "parse").query("page", title).query("prop", "wikitext").query("section", "1")
        .query("format", "json").query("formatversion", "2").query("utf8", "1")
        .timeout(Duration::from_secs(20)).call();
    let body = match body { Ok(r) => r.into_string().ok()?, Err(ureq::Error::Status(..)) => return Some(Vec::new()), Err(_) => return None };
    let v = serde_json::from_str::<serde_json::Value>(&body).ok()?;
    Some(v["parse"]["wikitext"].as_str().map(|w| parse_history(w, 3)).unwrap_or_default())
}

/// Two of each page's lines when both have some, otherwise up to three of the one that does.
fn combine(a: &[String], b: &[String]) -> Vec<String> {
    if !a.is_empty() && !b.is_empty() { a.iter().take(2).chain(b.iter().take(2)).cloned().collect() } else { a.iter().chain(b).take(3).cloned().collect() }
}

/// A day's events in past years, newest first. From the pages kept on disk, or asks Wikipedia;
/// the day card draws again when the answer comes ("weather").
pub fn history(app: &AppHandle, day: i32) -> Vec<String> {
    let (iran, world) = titles(day);
    if let Some(l) = with_pages(app, |m| Some(combine(&m.get(&iran)?.0, &m.get(&world)?.0))) { return l; }
    {
        let mut asked = ASKED.lock().unwrap();
        if asked.iter().any(|a| a.0 == day && a.1.elapsed() < Duration::from_secs(600)) { return Vec::new(); }
        asked.retain(|a| a.0 != day);
        asked.push((day, Instant::now()));
        if asked.len() > 12 { asked.remove(0); }
    }
    let app = app.clone();
    std::thread::spawn(move || {
        let mut got = false;
        for t in [iran, world] {
            if with_pages(&app, |m| m.contains_key(&t)) { continue; }
            if let Some(l) = read_page(&t) { with_pages(&app, |m| m.insert(t, (l, unix_now()))); got = true; }
        }
        if got { save_pages(&app); let _ = app.emit("weather", ()); }
    });
    Vec::new()
}

/// Reads the pages of the next three months that are missing or old, slowly, in the background;
/// stops when Wikipedia cannot be reached. Once at a time.
pub fn read_ahead(app: &AppHandle) {
    if !app.state::<State>().settings.lock().unwrap().history { return; }
    if AHEAD.swap(true, Ordering::SeqCst) { return; }
    let app = app.clone();
    std::thread::spawn(move || {
        let today = roozpod_core::today();
        let now = unix_now();
        let mut want: Vec<String> = Vec::new();
        with_pages(&app, |m| for j in today..today + AHEAD_DAYS {
            let (a, b) = titles(j);
            for t in [a, b] { if !want.contains(&t) && m.get(&t).map_or(true, |p| now - p.1 > PAGE_DAYS * 86400) { want.push(t); } }
        });
        let (mut failed, mut done) = (0, 0);
        for t in want {
            match read_page(&t) {
                Some(l) => { with_pages(&app, |m| m.insert(t, (l, unix_now()))); failed = 0; done += 1; if done % 20 == 0 { save_pages(&app); } }
                None => { failed += 1; if failed >= 3 { break; } }
            }
            std::thread::sleep(Duration::from_millis(1500));
        }
        if done > 0 { save_pages(&app); let _ = app.emit("weather", ()); }
        AHEAD.store(false, Ordering::SeqCst);
    });
}

/// The bulleted lines of a «رویدادها» section in plain words: links keep their words,
/// templates, references and tags go. The last ones are the newest.
pub fn parse_history(wiki: &str, keep: usize) -> Vec<String> {
    let mut out = Vec::new();
    for line in wiki.lines() {
        let Some(line) = line.strip_prefix('*') else { continue };
        let mut s = line.trim_start_matches(['*', ' ']);
        let mut o = String::new();
        while !s.is_empty() {
            if let Some(r) = s.strip_prefix("[[") {
                let Some(end) = r.find("]]") else { break };
                let inner = &r[..end];
                o.push_str(inner.rsplit('|').next().unwrap_or(inner));
                s = &r[end + 2..];
            } else if s.starts_with("[http") {
                // an outside link: its words if it has some, otherwise nothing
                let end = s.find(']').unwrap_or(s.len());
                if let Some((_, words)) = s[1..end].split_once(' ') { o.push_str(words); }
                s = s.get(end + 1..).unwrap_or("");
            } else if let Some(r) = s.strip_prefix("{{") {
                s = r.find("}}").map(|e| &r[e + 2..]).unwrap_or("");
            } else if s.starts_with("<ref") {
                let gt = s.find('>');
                s = match gt {
                    Some(g) if s[..g].ends_with('/') => &s[g + 1..],
                    _ => s.find("</ref>").map(|e| &s[e + 6..]).unwrap_or(""),
                };
            } else if s.starts_with('<') {
                s = s.find('>').map(|g| &s[g + 1..]).unwrap_or("");
            } else if let Some(r) = s.strip_prefix("''") {
                s = r;
            } else if let Some(r) = s.strip_prefix("&nbsp;") {
                o.push(' ');
                s = r;
            } else {
                let c = s.chars().next().unwrap();
                o.push(c);
                s = &s[c.len_utf8()..];
            }
        }
        let o = o.split_whitespace().collect::<Vec<_>>().join(" ");
        if o.chars().count() > 4 { out.push(roozpod_core::persian_text(&o)); }
    }
    out.into_iter().rev().take(keep).collect()
}

// ---------- new releases ----------

#[derive(Clone, Default, Serialize)]
pub struct Update {
    /// 0 not checked, 1 checking, 2 up to date, 3 the check failed, 4 downloading, 5 the download
    /// failed, 6 the installer is open, 7 a new version is out
    pub state: u8,
    /// The newest version ("2.1.0"), and how much of it has come (0–100).
    pub latest: String,
    pub percent: u8,
}
static UPDATE: Mutex<Update> = Mutex::new(Update { state: 0, latest: String::new(), percent: 0 });
/// The last version a card was shown for, so each new one is announced once.
static TOLD: Mutex<String> = Mutex::new(String::new());

fn set(app: &AppHandle, f: impl FnOnce(&mut Update)) {
    f(&mut UPDATE.lock().unwrap());
    let _ = app.emit("update", ());
}

/// "2.10.1" is newer than "2.9.3".
pub fn newer(latest: &str, current: &str) -> bool {
    let parts = |v: &str| v.trim_start_matches('v').split(['.', '-']).take(3).map(|p| p.parse::<u32>().unwrap_or(0)).collect::<Vec<_>>();
    parts(latest) > parts(current)
}

/// Asks GitHub for the latest release. `quiet`: the daily check, which shows a card for a new version.
pub fn check(app: &AppHandle, quiet: bool) {
    if UPDATE.lock().unwrap().state == 1 { return; }
    set(app, |u| u.state = 1);
    let app = app.clone();
    std::thread::spawn(move || {
        let tag = crate::online::agent().get("https://api.github.com/repos/da3m0nz/RoozPod/releases/latest")
            .set("Accept", "application/vnd.github+json").call().ok()
            .and_then(|r| r.into_string().ok()).and_then(|b| serde_json::from_str::<serde_json::Value>(&b).ok())
            .and_then(|v| v["tag_name"].as_str().map(|t| t.trim_start_matches('v').to_string()))
            .or_else(latest_from_page);
        match tag {
            Some(t) if newer(&t, env!("CARGO_PKG_VERSION")) => {
                set(&app, |u| { u.state = 7; u.latest = t.clone(); });
                let mut told = TOLD.lock().unwrap();
                if quiet && *told != t {
                    *told = t.clone();
                    crate::notice::show(&app, "به‌روزرسانی", &roozpod_core::persian_text(&format!("روزپاد {t} منتشر شد")), "از تنظیمات ← درباره نصبش کنید.");
                }
            }
            Some(_) => set(&app, |u| u.state = 2),
            None => set(&app, |u| u.state = 3),
        }
    });
}

/// The latest version from where github.com/…/releases/latest sends you (…/releases/tag/v2.0.2),
/// for when the API refuses (it answers 60 times an hour for each address, and many people can
/// share one behind a VPN).
fn latest_from_page() -> Option<String> {
    let agent = ureq::AgentBuilder::new().try_proxy_from_env(true).redirects(0).timeout(Duration::from_secs(30))
        .user_agent(concat!("RoozPod/", env!("CARGO_PKG_VERSION"))).build();
    let r = match agent.get("https://github.com/da3m0nz/RoozPod/releases/latest").call() {
        Ok(r) => r,
        Err(ureq::Error::Status(_, r)) => r,
        Err(_) => return None,
    };
    let to = r.header("Location")?;
    let tag = to.rsplit_once("/tag/")?.1.trim_start_matches('v');
    (!tag.is_empty() && tag.chars().next()?.is_ascii_digit()).then(|| tag.to_string())
}

/// Once a day, a while after starting, if the check is on.
pub fn maybe_check(app: &AppHandle) {
    static LAST: Mutex<Option<Instant>> = Mutex::new(None);
    static STARTED: Mutex<Option<Instant>> = Mutex::new(None);
    let started = *STARTED.lock().unwrap().get_or_insert_with(Instant::now);
    if started.elapsed() < Duration::from_secs(60) { return; }
    if !app.state::<State>().settings.lock().unwrap().update_check { return; }
    let mut last = LAST.lock().unwrap();
    if last.is_some_and(|t| t.elapsed() < Duration::from_secs(86400)) { return; }
    *last = Some(Instant::now());
    drop(last);
    check(app, true);
}

#[tauri::command]
pub fn update_info() -> Update { UPDATE.lock().unwrap().clone() }

#[tauri::command]
pub fn check_update(app: AppHandle) { check(&app, false); }

/// Downloads the installer of the latest release (its name never changes) and opens it.
/// The installer closes RoozPod, puts the new one in its place and starts it again.
#[tauri::command]
pub fn install_update(app: AppHandle) {
    if matches!(UPDATE.lock().unwrap().state, 4) { return; }
    let file = if cfg!(windows) { "RoozPod-Windows-Setup.exe" } else if cfg!(target_os = "macos") { "RoozPod-macOS.pkg" } else { return };
    set(&app, |u| { u.state = 4; u.percent = 0; });
    std::thread::spawn(move || {
        let path = std::env::temp_dir().join(file);
        let part = path.with_extension("part");
        let ok = (|| -> Option<()> {
            // no limit on the whole download (a slow connection takes minutes for a few megabytes),
            // only on connecting and on each wait for more of it
            let agent = ureq::AgentBuilder::new().try_proxy_from_env(true)
                .timeout_connect(Duration::from_secs(30)).timeout_read(Duration::from_secs(60))
                .user_agent(concat!("RoozPod/", env!("CARGO_PKG_VERSION"))).build();
            let r = agent.get(&format!("https://github.com/da3m0nz/RoozPod/releases/latest/download/{file}")).call().ok()?;
            let size: u64 = r.header("Content-Length").and_then(|s| s.parse().ok()).unwrap_or(0);
            let mut read = r.into_reader();
            let mut f = std::fs::File::create(&part).ok()?;
            let (mut total, mut buf, mut shown) = (0u64, vec![0u8; 65536], 0u8);
            loop {
                use std::io::{Read, Write};
                let n = read.read(&mut buf).ok()?;
                if n == 0 { break; }
                f.write_all(&buf[..n]).ok()?;
                total += n as u64;
                let p = if size > 0 { (total * 100 / size) as u8 } else { 0 };
                if p != shown { shown = p; set(&app, |u| u.percent = p); }
            }
            drop(f);
            // only a whole file is opened
            if total < 100_000 || (size > 0 && total != size) { return None; }
            let _ = std::fs::remove_file(&path);
            std::fs::rename(&part, &path).ok()
        })();
        if ok.is_none() { let _ = std::fs::remove_file(&part); set(&app, |u| u.state = 5); return; }
        // The installer asks for administrator rights, which a plain CreateProcess refuses
        // (error 740); the shell starts it and shows the UAC prompt.
        #[cfg(windows)]
        let opened = {
            use tauri_plugin_opener::OpenerExt;
            app.opener().open_path(path.to_string_lossy(), None::<&str>).is_ok()
        };
        #[cfg(target_os = "macos")]
        let opened = std::process::Command::new("/usr/bin/open").arg(&path).spawn().is_ok();
        #[cfg(not(any(windows, target_os = "macos")))]
        let opened = false;
        set(&app, |u| u.state = if opened { 6 } else { 5 });
        // RoozPod closes so the installer can replace it (the new copy starts from the installer)
        if opened { std::thread::sleep(Duration::from_millis(1500)); app.exit(0); }
    });
}

// ---------- removing RoozPod ----------

/// «حذف روزپاد»: on Windows the uninstaller opens (it asks what to remove); on the Mac, which
/// has no uninstaller, RoozPod asks, then removes itself (macOS asks for the password) and,
/// if chosen, the person's data.
#[tauri::command]
pub async fn uninstall_app(app: AppHandle) -> Result<(), String> {
    #[cfg(windows)]
    {
        use tauri_plugin_opener::OpenerExt;
        let exe = std::env::current_exe().map_err(|e| e.to_string())?;
        let un = exe.parent().ok_or("no folder")?.join("Uninstall.exe");
        if !un.exists() { return Err("Uninstall.exe was not found".into()); }
        app.opener().open_path(un.to_string_lossy(), None::<&str>).map_err(|e| e.to_string())?;
        std::thread::sleep(Duration::from_millis(800));
        app.exit(0);
        return Ok(());
    }
    #[cfg(target_os = "macos")]
    {
        use tauri_plugin_dialog::{DialogExt, MessageDialogButtons, MessageDialogKind};
        let ok = app.dialog().message("روزپاد از این مک حذف می‌شود. macOS برای این کار رمز عبور را می‌پرسد.").title("حذف روزپاد")
            .kind(MessageDialogKind::Warning).buttons(MessageDialogButtons::OkCancelCustom("حذف".into(), "انصراف".into())).blocking_show();
        if !ok { return Ok(()); }
        let data = app.dialog().message("تنظیمات، یادآورها، یادداشت‌ها و والپیپرهای دریافت‌شده هم پاک شوند؟").title("حذف روزپاد")
            .buttons(MessageDialogButtons::OkCancelCustom("پاک شوند".into(), "بمانند".into())).blocking_show();
        let exe = std::env::current_exe().map_err(|e| e.to_string())?;
        let bundle = exe.ancestors().find(|p| p.extension().is_some_and(|e| e == "app")).ok_or("not in an app bundle")?.to_path_buf();
        let quote = |p: &std::path::Path| p.to_string_lossy().replace('\\', "\\\\").replace('"', "\\\"").replace('\'', "'\\\\''");
        let script = format!("do shell script \"rm -rf '{}'; rmdir '/Applications/YoRHa Software' 2>/dev/null; pkgutil --forget io.github.da3m0nz.RoozPod.pkg 2>/dev/null; true\" with administrator privileges", quote(&bundle));
        let done = std::process::Command::new("/usr/bin/osascript").arg("-e").arg(&script).status().map_err(|e| e.to_string())?;
        if !done.success() { return Ok(()); }   // the password was not given
        {
            use tauri_plugin_autostart::ManagerExt;
            let _ = app.autolaunch().disable();
        }
        if data {
            for d in [app.path().app_data_dir(), app.path().app_config_dir(), app.path().app_cache_dir(), app.path().app_local_data_dir()].into_iter().flatten() {
                let _ = std::fs::remove_dir_all(d);
            }
        }
        app.exit(0);
        return Ok(());
    }
    #[allow(unreachable_code)]
    { let _ = app; Err("not on this system".into()) }
}

// ---------- the qibla ----------

#[derive(Serialize)]
pub struct Qibla { degrees: f64, toward: &'static str, city: &'static str }

/// The bearing to the Kaaba from your city, clockwise from north.
pub fn bearing(lat: f64, lon: f64) -> f64 {
    let (p1, p2, dl) = (lat.to_radians(), 21.4225f64.to_radians(), (39.8262 - lon).to_radians());
    let b = (dl.sin() * p2.cos()).atan2(p1.cos() * p2.sin() - p1.sin() * p2.cos() * dl.cos()).to_degrees();
    if b < 0.0 { b + 360.0 } else { b }
}

#[tauri::command]
pub fn qibla(state: tauri::State<State>) -> Qibla {
    let s = state.settings.lock().unwrap();
    let c = &roozpod_core::CITIES[if s.prayer_city > 0 { s.prayer_city - 1 } else { s.city }];
    let q = bearing(c.lat, c.lon);
    const DIRS: [&str; 8] = ["شمال", "شمال‌شرق", "شرق", "جنوب‌شرق", "جنوب", "جنوب‌غرب", "غرب", "شمال‌غرب"];
    Qibla { degrees: q, toward: DIRS[((q / 45.0).round() as usize) % 8], city: c.fa }
}

#[cfg(test)]
mod tests {
    #[test]
    #[ignore] // needs the internet
    fn latest_version_from_the_release_page() {
        let v = super::latest_from_page().expect("a version");
        assert!(super::newer(&v, "1.0.0"), "{v}");
    }

    use super::*;
    #[test]
    fn history_lines() {
        let w = "== رویدادها ==\n* [[۱۳۰۰ (خورشیدی)|۱۳۰۰]] – ''رویداد'' [[الف|ب]] رخ داد.<ref name=\"a\">x</ref>\n* ۱۳۵۰ – دوم {{سخ}}<ref name=\"b\"/>&nbsp;خبر\n* اه\nمتن";
        assert_eq!(parse_history(w, 3), vec!["۱۳۵۰ – دوم خبر", "۱۳۰۰ – رویداد ب رخ داد."]);
        let w = "* ۱۴۰۱ – خبر تازه [https://example.com/a-1]\n* ۱۳۶۵ – آغاز [https://example.com/b عملیات] کربلا";
        assert_eq!(parse_history(w, 3), vec!["۱۳۶۵ – آغاز عملیات کربلا", "۱۴۰۱ – خبر تازه"]);
        assert!(newer("2.1.0", "2.0.0") && newer("v2.10.0", "2.9.9") && !newer("1.7.0", "2.0.0"));
        let tehran = bearing(35.6892, 51.389);
        assert!((tehran - 218.4).abs() < 0.5, "{tehran}");
    }
}

// ---------- beside the date in the macOS menu bar ----------

/// «لندن ۱۵:۳۷» (the second clock, or your city's) or «مغرب ۱۷:۱۲» (the next call to prayer), or nothing.
#[cfg_attr(not(target_os = "macos"), allow(dead_code))]
pub fn bar_extra(app: &AppHandle) -> String {
    use roozpod_core::{geo, CITIES};
    let s = app.state::<State>().settings.lock().unwrap().clone();
    let now = crate::tools::now_unix();
    let local = |c: &geo::City, t: i64| crate::tools::hhmm((t + geo::city_offset(c, t) as i64 * 60).rem_euclid(86400) / 60);
    match s.bar_extra {
        1 => {
            let c = &CITIES[if s.clocks[0] > 0 { s.clocks[0] - 1 } else { s.city }];
            format!("{} {}", c.fa, local(c, now))
        }
        2 => {
            let c = &CITIES[if s.prayer_city > 0 { s.prayer_city - 1 } else { s.city }];
            let shia = geo::METHODS[s.method].shia;
            let rows: &[(usize, &str)] = if shia { &[(geo::FAJR, "صبح"), (geo::DHUHR, "ظهر"), (geo::MAGHRIB, "مغرب")] }
                else { &[(geo::FAJR, "فجر"), (geo::DHUHR, "ظهر"), (geo::ASR, "عصر"), (geo::MAGHRIB, "مغرب"), (geo::ISHA, "عشا")] };
            let today = roozpod_core::today();
            for d in 0..2 {
                let g = roozpod_core::from_day(roozpod_core::GREGORIAN, today + d);
                let t = geo::prayer_times(g.y, g.m, g.d, c.lat, c.lon, s.method, if s.hanafi { 2 } else { 1 });
                if let Some((k, name)) = rows.iter().find(|(k, _)| t[*k] > now) { return format!("{name} {}", local(c, t[*k])); }
            }
            String::new()
        }
        _ => String::new(),
    }
}
