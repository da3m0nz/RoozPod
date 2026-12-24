//! «والپیپر روزانه»: a new desktop picture from the kinds the person chose, every day (or every six
//! hours, or every hour). Pictures come from Wallhaven (wallhaven.cc, safe-for-work only) and, for
//! «هنر کلاسیک», from the Art Institute of Chicago's public-domain collection. Nothing about the
//! computer is sent: only the search (a kind or a title, a size).
//!
//! Files live in the app's data folder, `wallpapers/`: the picture, a small copy for the settings
//! page, and, when the date is shown, a copy with today's date drawn on it. The page draws that
//! copy (it has the fonts), so the date looks like the rest of RoozPod.

use crate::State;
use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Mutex;
use std::time::{Duration, Instant};
use tauri::{AppHandle, Emitter, Manager};

/// The kinds, with what is searched for each (an empty search is Wallhaven's anime category).
pub const KINDS: [(&str, &str); 12] = [("nature", "طبیعت"), ("city", "شهر و معماری"), ("space", "فضا و نجوم"), ("iran", "ایران"),
    ("season", "فصل جاری"), ("minimal", "مینیمال"), ("abstract", "انتزاعی و رنگی"), ("neon", "شب و نئون"),
    ("games", "بازی‌های ویدیویی"), ("film", "فیلم و سریال"), ("anime", "انیمه و تصویرسازی"), ("art", "هنر کلاسیک")];
/// The sizes offered, after «اندازهٔ صفحهٔ من».
pub const SIZES: [(u32, u32); 4] = [(1920, 1080), (2560, 1440), (3840, 2160), (5120, 2880)];

#[derive(Serialize, Deserialize, Clone, Default)]
#[serde(default)]
pub struct Item {
    pub id: String,
    /// «Wallhaven» or «موزهٔ هنر شیکاگو»
    pub source: String,
    pub title: String,
    /// the artist, when known
    pub credit: String,
    pub w: u32,
    pub h: u32,
    /// the picture's page
    pub link: String,
    pub file: String,
    pub thumb: String,
    /// the copy with the date on it, and the day it was drawn for
    pub dated: String,
    pub dated_day: i32,
    pub at: i64,
}

#[derive(Serialize, Deserialize, Default)]
#[serde(default)]
struct Store {
    current: Option<Item>,
    /// when the picture last changed, and on which day
    changed: i64,
    day: i32,
    /// kept until the person changes their mind
    locked: bool,
    liked: Vec<String>,
    /// the pictures still on disk, oldest first
    history: Vec<Item>,
    /// ids shown already, so they don't come back soon
    seen: Vec<String>,
}

static STORE: Mutex<Option<Store>> = Mutex::new(None);
static BUSY: AtomicBool = AtomicBool::new(false);
/// 0 nothing to say, 1 fetching, 2 the last try failed
static STATUS: Mutex<u8> = Mutex::new(0);
static LAST_TRY: Mutex<Option<Instant>> = Mutex::new(None);
static SCREEN: Mutex<(u32, u32)> = Mutex::new((0, 0));

pub fn folder(app: &AppHandle) -> Option<PathBuf> { app.path().app_data_dir().ok().map(|d| d.join("wallpapers")) }

fn with_store<R>(app: &AppHandle, f: impl FnOnce(&mut Store) -> R) -> R {
    let mut g = STORE.lock().unwrap();
    if g.is_none() {
        let s = folder(app).and_then(|d| std::fs::read(d.join("state.json")).ok()).and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        *g = Some(s);
    }
    let r = f(g.as_mut().unwrap());
    if let (Some(d), Some(s)) = (folder(app), g.as_ref()) {
        let _ = std::fs::create_dir_all(&d);
        let _ = std::fs::write(d.join("state.json"), serde_json::to_vec_pretty(s).unwrap_or_default());
    }
    r
}

/// A small random number generator, seeded from the clock (no dependency needed for this).
fn random(n: usize) -> usize {
    use std::sync::atomic::AtomicU64;
    static SEED: AtomicU64 = AtomicU64::new(0);
    let mut x = SEED.load(Ordering::Relaxed);
    if x == 0 { x = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_nanos() as u64).unwrap_or(7) | 1; }
    x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    SEED.store(x, Ordering::Relaxed);
    if n == 0 { 0 } else { (x % n as u64) as usize }
}

fn now() -> i64 { chrono::Utc::now().timestamp() }

/// The size searched for: the chosen one, or the main screen's.
fn wanted(app: &AppHandle, res: u8) -> (u32, u32) {
    if res > 0 { return SIZES[(res as usize - 1).min(3)]; }
    let mut s = *SCREEN.lock().unwrap();
    if s.0 == 0 {
        if let Ok(Some(m)) = app.primary_monitor() { s = (m.size().width, m.size().height); }
        if s.0 < 800 { s = (1920, 1080); }
        *SCREEN.lock().unwrap() = s;
    }
    s
}

/// The season by the Persian month: 0 spring … 3 winter.
fn season() -> usize { ((roozpod_core::from_day(roozpod_core::PERSIAN, roozpod_core::today()).m - 1) / 3).clamp(0, 3) as usize }

/// Whether the system shows dark windows (for «همراه سیستم»).
fn system_dark(app: &AppHandle) -> bool {
    app.get_webview_window("board").and_then(|w| w.theme().ok()).map(|t| t == tauri::Theme::Dark).unwrap_or(false)
}

/// How light a colour is, 0 to 1.
fn lightness(hex: &str) -> Option<f32> {
    let h = hex.trim_start_matches('#');
    if h.len() != 6 { return None; }
    let c = |i: usize| u8::from_str_radix(&h[i..i + 2], 16).ok().map(|v| v as f32 / 255.0);
    Some(0.2126 * c(0)? + 0.7152 * c(2)? + 0.0722 * c(4)?)
}

struct Found { item: Item, full: String, small: String, light: Option<f32> }

/// What is searched on Wallhaven for a kind: (query, categories).
fn wallhaven_query(kind: &str, games: &[String], films: &[String]) -> (String, &'static str) {
    let pick = |list: &[String], all: &str| if list.is_empty() { all.to_string() } else { list[random(list.len())].clone() };
    match kind {
        "nature" => (["nature", "landscape", "mountains", "forest", "sea"][random(5)].into(), "100"),
        "city" => (["cityscape", "architecture", "city"][random(3)].into(), "100"),
        "space" => (["space", "galaxy", "planet", "nebula"][random(4)].into(), "100"),
        "iran" => ("Iran".into(), "100"),
        "season" => (["spring", "summer", "autumn", "winter"][season()].into(), "100"),
        "minimal" => ("minimalism".into(), "100"),
        "abstract" => ("abstract".into(), "100"),
        "neon" => (["neon", "cyberpunk", "night city"][random(3)].into(), "110"),
        "games" => (pick(games, "video games"), "110"),
        "film" => (pick(films, "movies"), "110"),
        "anime" => (String::new(), "010"),
        _ => ("landscape".into(), "100"),
    }
}

fn wallhaven(kind: &str, label: &str, games: &[String], films: &[String], size: (u32, u32), fit: bool) -> Result<Vec<Found>, String> {
    let (q, cats) = wallhaven_query(kind, games, films);
    let named = matches!(kind, "games" | "film") && !q.is_empty() && q != "video games" && q != "movies";
    let agent = crate::online::agent();
    let get = |page: usize| -> Result<Value, String> {
        let mut r = agent.get("https://wallhaven.cc/api/v1/search").query("purity", "100").query("categories", cats)
            .query("sorting", "favorites").query("ratios", "landscape").query("page", &page.to_string());
        if !q.is_empty() { r = r.query("q", &q); }
        if fit { r = r.query("atleast", &format!("{}x{}", size.0, size.1)); }
        let t = r.call().map_err(|e| e.to_string())?.into_string().map_err(|e| e.to_string())?;
        serde_json::from_str(&t).map_err(|e| e.to_string())
    };
    let mut v = get(1 + random(4))?;
    if v["data"].as_array().is_none_or(|a| a.is_empty()) { v = get(1)?; }
    Ok(v["data"].as_array().cloned().unwrap_or_default().iter().filter_map(|x| {
        let id = x["id"].as_str()?.to_string();
        let colors: Vec<f32> = x["colors"].as_array().map(|c| c.iter().filter_map(|c| c.as_str().and_then(lightness)).take(2).collect()).unwrap_or_default();
        Some(Found {
            item: Item { id: format!("wh-{id}"), source: "Wallhaven".into(), title: if named { q.clone() } else { label.to_string() },
                w: x["dimension_x"].as_u64()? as u32, h: x["dimension_y"].as_u64()? as u32, link: x["url"].as_str().unwrap_or_default().into(), ..Default::default() },
            full: x["path"].as_str()?.into(), small: x["thumbs"]["large"].as_str()?.into(),
            light: if colors.is_empty() { None } else { Some(colors.iter().sum::<f32>() / colors.len() as f32) },
        })
    }).collect())
}

fn art(size: (u32, u32), fit: bool) -> Result<Vec<Found>, String> {
    let q = ["landscape", "sea", "garden", "mountain", "river", "city", "harbor"][random(7)];
    let v: Value = crate::online::agent().get("https://api.artic.edu/api/v1/artworks/search").set("AIC-User-Agent", "RoozPod (https://github.com/da3m0nz/RoozPod)")
        .query("q", q).query("query[bool][must][][term][is_public_domain]", "true").query("query[bool][must][][term][artwork_type_id]", "1").query("fields", "id,title,artist_title,image_id,thumbnail")
        .query("limit", "60").query("page", &(1 + random(5)).to_string())
        .call().map_err(|e| e.to_string())?.into_string().map_err(|e| e.to_string()).and_then(|t| serde_json::from_str(&t).map_err(|e| e.to_string()))?;
    Ok(v["data"].as_array().cloned().unwrap_or_default().iter().filter_map(|x| {
        let (w, h) = (x["thumbnail"]["width"].as_u64()? as u32, x["thumbnail"]["height"].as_u64()? as u32);
        // a wide painting, big enough
        if (w as f32) < h as f32 * 1.25 || (fit && w < size.0.min(3000)) || w < 1600 { return None; }
        let image = x["image_id"].as_str()?;
        let width = w.min(size.0.max(1920)).min(4000);
        Some(Found {
            item: Item { id: format!("aic-{}", x["id"]), source: "موزهٔ هنر شیکاگو".into(), title: x["title"].as_str().unwrap_or_default().into(),
                credit: x["artist_title"].as_str().unwrap_or_default().into(), w: width, h: (h as u64 * width as u64 / w as u64) as u32,
                link: format!("https://www.artic.edu/artworks/{}", x["id"]), ..Default::default() },
            full: format!("https://www.artic.edu/iiif/2/{image}/full/{width},/0/default.jpg"),
            small: format!("https://www.artic.edu/iiif/2/{image}/full/600,/0/default.jpg"), light: None,
        })
    }).collect())
}

fn download(url: &str, to: &Path, least: usize) -> Result<(), String> {
    let r = crate::online::agent().get(url).set("AIC-User-Agent", "RoozPod (https://github.com/da3m0nz/RoozPod)").call().map_err(|e| e.to_string())?;
    if !r.content_type().starts_with("image/") { return Err("not a picture".into()); }
    let mut bytes = Vec::new();
    use std::io::Read;
    r.into_reader().take(60 << 20).read_to_end(&mut bytes).map_err(|e| e.to_string())?;
    if bytes.len() < least { return Err("too small".into()); }
    std::fs::write(to, bytes).map_err(|e| e.to_string())
}

fn ext(url: &str) -> &str { if url.ends_with(".png") { "png" } else { "jpg" } }

/// Finds, downloads and sets a new picture. Runs on its own thread; one at a time.
pub fn change(app: &AppHandle) {
    if BUSY.swap(true, Ordering::SeqCst) { return; }
    *STATUS.lock().unwrap() = 1;
    let _ = app.emit("wall", ());
    let app = app.clone();
    std::thread::spawn(move || {
        let ok = fetch(&app);
        *STATUS.lock().unwrap() = if ok.is_ok() { 0 } else { 2 };
        if let Err(e) = ok { eprintln!("wallpaper: {e}"); }
        *LAST_TRY.lock().unwrap() = Some(Instant::now());
        BUSY.store(false, Ordering::SeqCst);
        let _ = app.emit("wall", ());
    });
}

fn fetch(app: &AppHandle) -> Result<(), String> {
    let s = app.state::<State>().settings.lock().unwrap().clone();
    let dir = folder(app).ok_or("no folder")?;
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let kinds: Vec<&str> = KINDS.iter().map(|k| k.0).filter(|k| s.wall_kinds.is_empty() || s.wall_kinds.iter().any(|w| w == k)).collect();
    let size = wanted(app, s.wall_res);
    let dark = match s.wall_tone { 1 => Some(false), 2 => Some(true), _ => Some(system_dark(app)) };
    let seen = with_store(app, |st| st.seen.clone());
    let mut last = String::from("nothing found");
    for _ in 0..3 {
        let kind = kinds[random(kinds.len())];
        let label = KINDS.iter().find(|k| k.0 == kind).map(|k| k.1).unwrap_or_default();
        let found = if kind == "art" { art(size, s.wall_fit) } else { wallhaven(kind, label, &s.wall_games, &s.wall_films, size, s.wall_fit) };
        let mut found = match found { Ok(f) => f, Err(e) => { last = e; continue } };
        found.retain(|f| !seen.contains(&f.item.id));
        // the tone, from the colours Wallhaven lists (only a preference: never left with nothing)
        if let Some(dark) = dark {
            let (toned, rest): (Vec<Found>, Vec<Found>) = found.into_iter().partition(|f| f.light.is_none_or(|l| if dark { l < 0.42 } else { l > 0.55 }));
            found = if toned.is_empty() { rest } else { toned };
        }
        // close to the screen's shape and not many times its size (a 10000-pixel panorama is cropped
        // and slow); only a preference, like the tone
        let ratio = size.0 as f32 / size.1 as f32;
        let (near, far): (Vec<Found>, Vec<Found>) = found.into_iter().partition(|f| {
            let r = f.item.w as f32 / f.item.h.max(1) as f32;
            (r - ratio).abs() < 0.2 && f.item.w <= size.0 * 5 / 2
        });
        found = if near.is_empty() { far } else { near };
        if found.is_empty() { continue; }
        let f = found.swap_remove(random(found.len()));
        let mut item = f.item;
        item.file = format!("{}.{}", item.id, ext(&f.full));
        item.thumb = format!("{}-small.jpg", item.id);
        if let Err(e) = download(&f.full, &dir.join(&item.file), 20_000) { last = e; continue; }
        let _ = download(&f.small, &dir.join(&item.thumb), 500);
        item.at = now();
        set_desktop(app, &dir.join(&item.file));
        let keep = s.wall_keep;
        let old = with_store(app, |st| {
            st.seen.push(item.id.clone());
            if st.seen.len() > 500 { st.seen.drain(..st.seen.len() - 500); }
            st.history.retain(|h| h.id != item.id);
            st.history.push(item.clone());
            st.current = Some(item.clone());
            st.changed = now();
            st.day = roozpod_core::today();
            tidy(st, keep)
        });
        for f in old { let _ = std::fs::remove_file(dir.join(f)); }
        if s.wall_date { ask_for_date(app, &item); }
        return Ok(());
    }
    Err(last)
}

/// Which files can go: by «نگه داشتن عکس‌ها» (0 today only, 1 thirty days, 2 all); liked
/// pictures and the current one always stay.
fn tidy(st: &mut Store, keep: u8) -> Vec<String> {
    let cur = st.current.as_ref().map(|c| c.id.clone()).unwrap_or_default();
    let limit = match keep { 0 => now() - 86_400, 1 => now() - 30 * 86_400, _ => i64::MIN };
    let mut gone = Vec::new();
    st.history.retain(|h| {
        let stay = h.id == cur || st.liked.contains(&h.id) || h.at >= limit && keep != 0;
        if !stay { gone.extend([h.file.clone(), h.thumb.clone(), h.dated.clone()].into_iter().filter(|f| !f.is_empty())); }
        stay
    });
    gone
}

// ---------- the date on the picture ----------

const EN_WEEK: [&str; 7] = ["Saturday", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday"];
const EN_MONTHS: [&str; 12] = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];

/// Today's date as drawn, in two lines (the second may be empty), by the chosen style:
/// 0 «پنجشنبه، ۳ دی» over «۱۴۰۵», 1 «پنجشنبه», 2 «پنجشنبه، ۳ دی», 3 «۳ دی ۱۴۰۵», 4 «پنجشنبه، ۳ دی ۱۴۰۵»;
/// in the Solar Hijri calendar and Persian (cal 0) or the Gregorian one and English (cal 1).
pub fn date_lines(j: i32, style: u8, cal: u8) -> (String, String) {
    let wd = roozpod_core::weekday(j);
    let (week, day, year) = if cal == 1 {
        let d = roozpod_core::from_day(roozpod_core::GREGORIAN, j);
        (EN_WEEK[wd].to_string(), format!("{} {}", EN_MONTHS[(d.m - 1).clamp(0, 11) as usize], d.d), d.y.to_string())
    } else {
        let d = roozpod_core::from_day(roozpod_core::PERSIAN, j);
        let p = roozpod_core::persian_text;
        (roozpod_core::WEEK[wd].to_string(), format!("{} {}", p(&d.d.to_string()), roozpod_core::MONTHS[0][(d.m - 1).clamp(0, 11) as usize]), p(&d.y.to_string()))
    };
    let comma = if cal == 1 { ", " } else { "، " };
    let year_after = |d: &str| if cal == 1 { format!("{d}, {year}") } else { format!("{d} {year}") };
    match style {
        1 => (week, String::new()),
        2 => (format!("{week}{comma}{day}"), String::new()),
        3 => (year_after(&day), String::new()),
        4 => (year_after(&format!("{week}{comma}{day}")), String::new()),
        _ => (format!("{week}{comma}{day}"), year),
    }
}

/// The two lines drawn on the picture, for the settings page's preview.
#[tauri::command]
pub fn wall_stamp_text(style: u8, cal: u8) -> Vec<(String, String)> {
    // every style, so the page can show them as choices; `style` and `cal` pick the first
    let j = roozpod_core::today();
    std::iter::once(date_lines(j, style, cal)).chain((0..5).map(|k| date_lines(j, k, cal))).collect()
}

#[derive(Serialize, Clone)]
struct DateJob { file: String, data: String, day: String, year: String, id: String, j: i32, w: u32, h: u32, latin: bool, pos: u8, size: u8 }

/// Asks the small window's page to draw today's date on the picture (it has the fonts); it sends
/// the result back to `wall_dated`.
fn ask_for_date(app: &AppHandle, item: &Item) {
    let Some(dir) = folder(app) else { return };
    let Ok(bytes) = std::fs::read(dir.join(&item.file)) else { return };
    let j = roozpod_core::today();
    let (style, cal, pos, size) = { let st = app.state::<State>(); let s = st.settings.lock().unwrap(); (s.wall_date_style, s.wall_date_cal, s.wall_date_pos, s.wall_date_size) };
    let (day, year) = date_lines(j, style, cal);
    let mime = if item.file.ends_with(".png") { "image/png" } else { "image/jpeg" };
    // drawn at the screen's size (or the chosen one), so the date is never cropped away
    let res = app.state::<State>().settings.lock().unwrap().wall_res;
    let (w, h) = wanted(app, res);
    let job = DateJob { file: item.file.clone(), data: format!("data:{mime};base64,{}", b64(&bytes)), day, year, id: item.id.clone(), j, w, h, latin: cal == 1, pos, size };
    let _ = app.emit_to("board", "wall-date", job);
}

#[tauri::command]
pub fn wall_dated(app: AppHandle, id: String, j: i32, data: String) -> Result<(), String> {
    let dir = folder(&app).ok_or("no folder")?;
    let bytes = unb64(data.split_once(',').map(|x| x.1).unwrap_or(&data)).ok_or("bad picture")?;
    let name = format!("{id}-date-{j}.jpg");
    std::fs::write(dir.join(&name), bytes).map_err(|e| e.to_string())?;
    let old = with_store(&app, |st| {
        let mut old = String::new();
        for it in st.history.iter_mut().chain(st.current.iter_mut()).filter(|h| h.id == id) {
            if it.dated != name { old = std::mem::replace(&mut it.dated, name.clone()); }
            it.dated_day = j;
        }
        old
    });
    let current = with_store(&app, |st| st.current.as_ref().is_some_and(|c| c.id == id));
    if current { set_desktop(&app, &dir.join(&name)); }
    if !old.is_empty() && old != name { let _ = std::fs::remove_file(dir.join(old)); }
    Ok(())
}

// ---------- the desktop ----------

#[cfg(windows)]
fn set_desktop(_app: &AppHandle, path: &Path) {
    use std::os::windows::ffi::OsStrExt;
    use windows_sys::Win32::UI::WindowsAndMessaging::{SystemParametersInfoW, SPIF_SENDCHANGE, SPIF_UPDATEINIFILE, SPI_SETDESKWALLPAPER};
    use winreg::{enums::HKEY_CURRENT_USER, RegKey};
    // fill the screen, cropping what doesn't fit
    if let Ok((k, _)) = RegKey::predef(HKEY_CURRENT_USER).create_subkey(r"Control Panel\Desktop") {
        let _ = k.set_value("WallpaperStyle", &"10");
        let _ = k.set_value("TileWallpaper", &"0");
    }
    let wide: Vec<u16> = path.as_os_str().encode_wide().chain(Some(0)).collect();
    unsafe { SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, wide.as_ptr() as *mut _, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE); }
}

#[cfg(target_os = "macos")]
fn set_desktop(app: &AppHandle, path: &Path) {
    let path = path.to_string_lossy().to_string();
    let _ = app.run_on_main_thread(move || {
        use objc2::MainThreadMarker;
        use objc2_app_kit::{NSScreen, NSWorkspace};
        use objc2_foundation::{NSDictionary, NSString, NSURL};
        let Some(mtm) = MainThreadMarker::new() else { return };
        let url = NSURL::fileURLWithPath(&NSString::from_str(&path));
        let ws = NSWorkspace::sharedWorkspace();
        let options = NSDictionary::new();
        for screen in NSScreen::screens(mtm).iter() {
            #[allow(unused_unsafe)]
            let _ = unsafe { ws.setDesktopImageURL_forScreen_options_error(&url, &screen, &options) };
        }
    });
}

#[cfg(not(any(windows, target_os = "macos")))]
fn set_desktop(_app: &AppHandle, path: &Path) {
    // no Linux version; the path is printed for checking
    if std::env::var_os("ROOZPOD_WALL_TEST").is_some() { println!("wallpaper: {}", path.display()); }
}

// ---------- every 20 seconds ----------

pub fn tick(app: &AppHandle) {
    let (on, every, date) = { let st = app.state::<State>(); let s = st.settings.lock().unwrap(); (s.wall, s.wall_every, s.wall_date) };
    if !on || BUSY.load(Ordering::SeqCst) { return; }
    // after a failure, wait ten minutes
    if *STATUS.lock().unwrap() == 2 && LAST_TRY.lock().unwrap().is_some_and(|t| t.elapsed() < Duration::from_secs(600)) { return; }
    let today = roozpod_core::today();
    let (due, redate) = with_store(app, |st| {
        let due = !st.locked && (st.current.is_none() || match every { 1 => now() - st.changed >= 6 * 3600, 2 => now() - st.changed >= 3600, _ => st.day != today });
        (due, st.current.clone().filter(|c| date && c.dated_day != today))
    });
    if due { change(app); }
    else if let Some(c) = redate { ask_for_date(app, &c); with_store(app, |st| if let Some(c) = st.current.as_mut() { c.dated_day = today; }); }
}

/// The settings changed: the date switched on or off, or the feature turned on.
pub fn settings_changed(app: &AppHandle, before: &crate::settings::Settings, after: &crate::settings::Settings) {
    if !after.wall { return; }
    let Some(dir) = folder(app) else { return };
    let cur = with_store(app, |st| st.current.clone());
    match cur {
        None => change(app),
        Some(c) if !before.wall || before.wall_date != after.wall_date || before.wall_date_style != after.wall_date_style || before.wall_date_cal != after.wall_date_cal
            || before.wall_date_pos != after.wall_date_pos || before.wall_date_size != after.wall_date_size => {
            if after.wall_date { ask_for_date(app, &c); } else { set_desktop(app, &dir.join(&c.file)); }
        }
        _ => {}
    }
}

// ---------- the settings page ----------

#[derive(Serialize)]
pub struct Info {
    status: u8,
    current: Option<Item>,
    liked: bool,
    locked: bool,
    /// the small copy, as a data: address
    thumb: String,
    count: usize,
    bytes: u64,
    screen: (u32, u32),
}

#[tauri::command]
pub fn wall_info(app: AppHandle) -> Info {
    let dir = folder(&app);
    let (current, liked, locked) = with_store(&app, |st| (st.current.clone(), st.current.as_ref().is_some_and(|c| st.liked.contains(&c.id)), st.locked));
    let thumb = current.as_ref().zip(dir.as_ref()).and_then(|(c, d)| std::fs::read(d.join(&c.thumb)).ok()).map(|b| format!("data:image/jpeg;base64,{}", b64(&b))).unwrap_or_default();
    let (mut count, mut bytes) = (0, 0);
    if let Some(d) = &dir { for e in std::fs::read_dir(d).into_iter().flatten().flatten() {
        let n = e.file_name().to_string_lossy().to_string();
        if n.ends_with(".json") || n.contains("-small") || e.path().is_dir() { continue; }
        if !n.contains("-date-") { count += 1; }
        bytes += e.metadata().map(|m| m.len()).unwrap_or(0);
    } }
    let res = app.state::<State>().settings.lock().unwrap().wall_res;
    let _ = wanted(&app, res);
    Info { status: *STATUS.lock().unwrap(), current, liked, locked, thumb, count, bytes, screen: *SCREEN.lock().unwrap() }
}

#[tauri::command]
pub fn wall_next(app: AppHandle) { with_store(&app, |st| st.locked = false); change(&app); }

#[tauri::command]
pub fn wall_lock(app: AppHandle) -> bool {
    let locked = with_store(&app, |st| {
        st.locked = !st.locked;
        // unlocked: the day's change comes at the next tick, as if it had waited
        if !st.locked { st.day = 0; st.changed = 0; }
        st.locked
    });
    let _ = app.emit("wall", ());
    locked
}

#[tauri::command]
pub fn wall_like(app: AppHandle) -> bool {
    with_store(&app, |st| {
        let Some(id) = st.current.as_ref().map(|c| c.id.clone()) else { return false };
        if let Some(i) = st.liked.iter().position(|l| *l == id) { st.liked.remove(i); false } else { st.liked.push(id); true }
    })
}

fn current_file(app: &AppHandle) -> Option<PathBuf> {
    let dir = folder(app)?;
    with_store(app, |st| st.current.clone()).map(|c| dir.join(if c.dated.is_empty() { &c.file } else { &c.dated }))
}

/// Copies the picture (without the date) to Pictures/RoozPod.
#[tauri::command]
pub fn wall_save(app: AppHandle) -> Result<String, String> {
    let dir = folder(&app).ok_or("no folder")?;
    let c = with_store(&app, |st| st.current.clone()).ok_or("no picture")?;
    let to = app.path().picture_dir().map_err(|e| e.to_string())?.join("RoozPod");
    std::fs::create_dir_all(&to).map_err(|e| e.to_string())?;
    let name = to.join(&c.file);
    std::fs::copy(dir.join(&c.file), &name).map_err(|e| e.to_string())?;
    Ok(name.to_string_lossy().into())
}

#[tauri::command]
pub fn wall_reveal(app: AppHandle) -> Result<(), String> {
    use tauri_plugin_opener::OpenerExt;
    let f = current_file(&app).ok_or("no picture")?;
    app.opener().reveal_item_in_dir(f).map_err(|e| e.to_string())
}

#[tauri::command]
pub fn wall_open_folder(app: AppHandle) -> Result<(), String> {
    use tauri_plugin_opener::OpenerExt;
    let d = folder(&app).ok_or("no folder")?;
    let _ = std::fs::create_dir_all(&d);
    app.opener().open_path(d.to_string_lossy(), None::<&str>).map_err(|e| e.to_string())
}

/// Deletes the current picture from the computer and brings the next one.
#[tauri::command]
pub fn wall_delete(app: AppHandle) {
    let Some(dir) = folder(&app) else { return };
    let gone = with_store(&app, |st| {
        let Some(c) = st.current.take() else { return Vec::new() };
        st.history.retain(|h| h.id != c.id);
        st.liked.retain(|l| *l != c.id);
        st.locked = false;
        vec![c.file, c.thumb, c.dated]
    });
    for f in gone.into_iter().filter(|f| !f.is_empty()) { let _ = std::fs::remove_file(dir.join(f)); }
    if app.state::<State>().settings.lock().unwrap().wall { change(&app); } else { let _ = app.emit("wall", ()); }
}

/// Deletes every picture but the current one and the liked ones.
#[tauri::command]
pub fn wall_clear(app: AppHandle) {
    let Some(dir) = folder(&app) else { return };
    let keep: Vec<String> = with_store(&app, |st| {
        let cur = st.current.as_ref().map(|c| c.id.clone()).unwrap_or_default();
        st.history.retain(|h| h.id == cur || st.liked.contains(&h.id));
        st.history.iter().flat_map(|h| [h.file.clone(), h.thumb.clone(), h.dated.clone()]).collect()
    });
    for e in std::fs::read_dir(&dir).into_iter().flatten().flatten() {
        let n = e.file_name().to_string_lossy().to_string();
        if n == "state.json" || e.path().is_dir() || keep.contains(&n) { continue; }
        let _ = std::fs::remove_file(e.path());
    }
    let _ = app.emit("wall", ());
}

/// A small picture for each kind on the settings page, fetched once and kept for a month.
#[tauri::command]
pub fn wall_samples(app: AppHandle) -> std::collections::HashMap<String, String> {
    let Some(dir) = folder(&app).map(|d| d.join("samples")) else { return Default::default() };
    let mut out = std::collections::HashMap::new();
    let mut missing = Vec::new();
    for (k, _) in KINDS {
        let p = dir.join(format!("{k}.jpg"));
        let fresh = std::fs::metadata(&p).and_then(|m| m.modified()).is_ok_and(|t| t.elapsed().is_ok_and(|e| e < Duration::from_secs(30 * 86_400)));
        match std::fs::read(&p) { Ok(b) => { out.insert(k.to_string(), format!("data:image/jpeg;base64,{}", b64(&b))); if !fresh { missing.push(k); } } Err(_) => missing.push(k) }
    }
    static FETCHING: AtomicBool = AtomicBool::new(false);
    if !missing.is_empty() && !FETCHING.swap(true, Ordering::SeqCst) {
        let app = app.clone();
        std::thread::spawn(move || {
            let _ = std::fs::create_dir_all(&dir);
            for k in missing {
                let found = if k == "art" { art((1920, 1080), false) } else { wallhaven(k, "", &[], &[], (1920, 1080), false) };
                // the first few are the best liked; one of them, so the tiles differ from the wallpaper
                if let Some(f) = found.ok().and_then(|f| f.into_iter().take(3).last()) { let _ = download(&f.small, &dir.join(format!("{k}.jpg")), 500); }
                std::thread::sleep(Duration::from_millis(1500));   // Wallhaven allows 45 searches a minute
            }
            FETCHING.store(false, Ordering::SeqCst);
            let _ = app.emit("wall-samples", ());
        });
    }
    out
}

// ---------- base64 ----------

const B64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn b64(data: &[u8]) -> String {
    let mut out = String::with_capacity(data.len().div_ceil(3) * 4);
    for c in data.chunks(3) {
        let n = (c[0] as u32) << 16 | (*c.get(1).unwrap_or(&0) as u32) << 8 | *c.get(2).unwrap_or(&0) as u32;
        for i in 0..4 { out.push(if i <= c.len() { B64[(n >> (18 - 6 * i) & 63) as usize] as char } else { '=' }); }
    }
    out
}

fn unb64(s: &str) -> Option<Vec<u8>> {
    let mut out = Vec::with_capacity(s.len() / 4 * 3);
    let (mut acc, mut bits) = (0u32, 0);
    for ch in s.bytes().filter(|b| !b.is_ascii_whitespace() && *b != b'=') {
        let v = B64.iter().position(|&b| b == ch)? as u32;
        acc = acc << 6 | v; bits += 6;
        if bits >= 8 { bits -= 8; out.push((acc >> bits) as u8); acc &= (1 << bits) - 1; }
    }
    Some(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn base64_round_trip() {
        for s in ["", "a", "ab", "abc", "abcd", "روزپاد"] {
            assert_eq!(unb64(&b64(s.as_bytes())).unwrap(), s.as_bytes());
        }
        assert_eq!(b64(b"Man"), "TWFu");
        assert_eq!(b64(b"Ma"), "TWE=");
    }

    #[test]
    fn what_stays_on_disk() {
        let item = |id: &str, at: i64| Item { id: id.into(), file: format!("{id}.jpg"), at, ..Default::default() };
        let mut st = Store { current: Some(item("c", now())), liked: vec!["l".into()], ..Default::default() };
        st.history = vec![item("old", now() - 40 * 86_400), item("l", now() - 40 * 86_400), item("week", now() - 7 * 86_400), item("c", now())];
        let gone = tidy(&mut st, 1);
        assert_eq!(gone, vec!["old.jpg".to_string()]);
        let gone = tidy(&mut st, 0);
        assert_eq!(gone, vec!["week.jpg".to_string()]);
        assert_eq!(st.history.iter().map(|h| h.id.as_str()).collect::<Vec<_>>(), ["l", "c"]);
    }

    #[test]
    fn the_date_styles() {
        let j = roozpod_core::to_day(roozpod_core::PERSIAN, roozpod_core::Date { y: 1405, m: 10, d: 3 });
        assert_eq!(date_lines(j, 0, 0), ("پنجشنبه، ۳ دی".to_string(), "۱۴۰۵".to_string()));
        assert_eq!(date_lines(j, 1, 0).0, "پنجشنبه");
        assert_eq!(date_lines(j, 3, 0).0, "۳ دی ۱۴۰۵");
        assert_eq!(date_lines(j, 4, 0).0, "پنجشنبه، ۳ دی ۱۴۰۵");
        assert_eq!(date_lines(j, 0, 1), ("Thursday, December 24".to_string(), "2026".to_string()));
        assert_eq!(date_lines(j, 4, 1).0, "Thursday, December 24, 2026");
    }

    #[test]
    fn lightness_of_colours() {
        assert!(lightness("#000000").unwrap() < 0.01);
        assert!(lightness("#ffffff").unwrap() > 0.99);
        assert!(lightness("bad").is_none());
    }
}
