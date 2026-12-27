//! «والپیپر روزانه»: a new desktop picture from the kinds the person chose, every day (or more
//! often, down to every five minutes). Pictures come from Wallhaven (wallhaven.cc, safe-for-work
//! only), Bing's photo of the day (nature and cities) and, for «هنر کلاسیک», the public-domain
//! paintings of the Art Institute of Chicago and the Metropolitan Museum of Art. Nothing about the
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
    /// the kind it was found for (KINDS), so a ready picture can wait for its kind to be chosen
    pub kind: String,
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
    /// the date settings the dated copy was drawn with (date_key), so a ready copy is used only if it still fits
    pub dated_key: String,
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
    /// pictures downloaded ahead and not shown yet: the next change takes the first, so the
    /// picture still changes on days without internet
    ahead: Vec<Item>,
    /// SPARES pictures of each kind not chosen, so choosing a kind shows one of its pictures at once
    spare: Vec<Item>,
}

/// How many pictures of each kind not chosen wait in `spare`.
const SPARES: usize = 2;
fn chosen(s: &crate::settings::Settings, kind: &str) -> bool { s.wall_kinds.is_empty() || s.wall_kinds.iter().any(|k| k == kind) }

static STORE: Mutex<Option<Store>> = Mutex::new(None);
static BUSY: AtomicBool = AtomicBool::new(false);
/// downloading pictures ahead: kept apart from BUSY so a click on «بعدی» never waits for it
static FILLING: AtomicBool = AtomicBool::new(false);
/// the ready picture whose date was last asked for (id, key, day), so it is asked once
static PREPARED: Mutex<(String, String, i32)> = Mutex::new((String::new(), String::new(), 0));
/// 0 nothing to say, 1 fetching, 2 the last try failed
static STATUS: Mutex<u8> = Mutex::new(0);
static LAST_TRY: Mutex<Option<Instant>> = Mutex::new(None);
static SCREEN: Mutex<(u32, u32)> = Mutex::new((0, 0));
/// The kind (and a game or film) to show next: one the person has just added
static PREFER: Mutex<Option<(String, Option<String>)>> = Mutex::new(None);
/// a change asked for while another picture was being fetched
static PENDING: AtomicBool = AtomicBool::new(false);
/// the system's light or dark the date was last drawn for (0 not yet, 1 light, 2 dark)
static DRAWN_DARK: std::sync::atomic::AtomicU8 = std::sync::atomic::AtomicU8::new(0);

/// «عوض شدن», in seconds (0 = once a day). The numbers are stored: 1 and 2 came first.
fn every_secs(every: u8) -> i64 {
    match every { 1 => 6 * 3600, 2 => 3600, 3 => 12 * 3600, 4 => 30 * 60, 5 => 15 * 60, 6 => 5 * 60, _ => 0 }
}

pub fn folder(app: &AppHandle) -> Option<PathBuf> { app.path().app_data_dir().ok().map(|d| d.join("wallpapers")) }

fn with_store<R>(app: &AppHandle, f: impl FnOnce(&mut Store) -> R) -> R {
    let mut g = STORE.lock().unwrap();
    if g.is_none() {
        let s = folder(app).and_then(|d| std::fs::read(d.join("state.json")).ok()).and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
        *g = Some(s);
    }
    let r = f(g.as_mut().unwrap());
    // written only when something changed (this runs several times every 20 seconds)
    static WRITTEN: Mutex<Vec<u8>> = Mutex::new(Vec::new());
    if let (Some(d), Some(s)) = (folder(app), g.as_ref()) {
        let bytes = serde_json::to_vec_pretty(s).unwrap_or_default();
        let mut last = WRITTEN.lock().unwrap();
        if *last != bytes {
            let _ = std::fs::create_dir_all(&d);
            if std::fs::write(d.join("state.json"), &bytes).is_ok() { *last = bytes; }
        }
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
        "art" => (["classic art", "classical art"][random(2)].into(), "100"),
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
        if (w as f32) < h as f32 * 1.25 || (fit && w < size.0.min(3000)) || w < 1686 { return None; }
        let image = x["image_id"].as_str()?;
        // the museum serves only a few widths (843, 1686, 3000); any other is refused
        let width = if w >= 3000 && size.0 > 1920 { 3000 } else { 1686 };
        Some(Found {
            item: Item { id: format!("aic-{}", x["id"]), source: "موزهٔ هنر شیکاگو".into(), title: x["title"].as_str().unwrap_or_default().into(),
                credit: x["artist_title"].as_str().unwrap_or_default().into(), w: width, h: (h as u64 * width as u64 / w as u64) as u32,
                link: format!("https://www.artic.edu/artworks/{}", x["id"]), ..Default::default() },
            full: format!("https://www.artic.edu/iiif/2/{image}/full/{width},/0/default.jpg"),
            small: format!("https://www.artic.edu/iiif/2/{image}/full/600,/0/default.jpg"), light: None,
        })
    }).collect())
}

/// Paintings from the Metropolitan Museum of Art (public domain, CC0). The museum doesn't list
/// sizes, so the shape is read from the smaller copy.
fn met(size: (u32, u32), fit: bool) -> Result<Vec<Found>, String> {
    let q = ["landscape", "sea", "garden", "mountain", "river", "harbor", "view"][random(7)];
    let agent = crate::online::agent();
    let get = |url: &str| -> Result<Value, String> {
        let t = agent.get(url).call().map_err(|e| e.to_string())?.into_string().map_err(|e| e.to_string())?;
        serde_json::from_str(&t).map_err(|e| e.to_string())
    };
    let base = "https://collectionapi.metmuseum.org/public/collection";
    let first = get(&format!("{base}/v1.1/search?hasImages=true&isPublicDomain=true&medium=Paintings&q={q}&limit=1&offset=0"))?;
    let total = first["total"].as_u64().unwrap_or(0).min(2000) as usize;
    if total == 0 { return Ok(Vec::new()); }
    let ids = get(&format!("{base}/v1.1/search?hasImages=true&isPublicDomain=true&medium=Paintings&q={q}&limit=40&offset={}", random(total.saturating_sub(40).max(1))))?;
    let mut ids: Vec<u64> = ids["objectIDs"].as_array().map(|a| a.iter().filter_map(|x| x.as_u64()).collect()).unwrap_or_default();
    let mut out = Vec::new();
    // a few at a time: each one is a request
    for _ in 0..8 {
        if ids.is_empty() || !out.is_empty() { break; }
        let id = ids.swap_remove(random(ids.len()));
        let Ok(x) = get(&format!("{base}/v1/objects/{id}")) else { continue };
        let (Some(full), Some(small)) = (x["primaryImage"].as_str().filter(|u| !u.is_empty()), x["primaryImageSmall"].as_str().filter(|u| !u.is_empty())) else { continue };
        if x["isPublicDomain"].as_bool() != Some(true) { continue; }
        let Ok(bytes) = get_bytes(small) else { continue };
        let Some((w, h)) = image_size(&bytes) else { continue };
        if (w as f32) < h as f32 * 1.25 { continue; }
        // the full copy is usually several times the small one; its real size is read once downloaded
        let (fw, fh) = (w * 4, h * 4);
        if fit && fw < size.0.min(3000) { continue; }
        out.push(Found {
            item: Item { id: format!("met-{id}"), source: "موزهٔ متروپولیتن".into(), title: x["title"].as_str().unwrap_or_default().into(),
                credit: x["artistDisplayName"].as_str().unwrap_or_default().into(), w: fw, h: fh,
                link: x["objectURL"].as_str().unwrap_or_default().into(), ..Default::default() },
            full: full.into(), small: small.into(), light: None,
        });
    }
    Ok(out)
}

/// Bing's photo of the day, the last eight days, at 4K.
fn bing(label: &str) -> Result<Vec<Found>, String> {
    let t = crate::online::agent().get("https://www.bing.com/HPImageArchive.aspx").query("format", "js").query("idx", &random(8).to_string()).query("n", "8").query("mkt", "en-US")
        .call().map_err(|e| e.to_string())?.into_string().map_err(|e| e.to_string())?;
    let v: Value = serde_json::from_str(&t).map_err(|e| e.to_string())?;
    Ok(v["images"].as_array().cloned().unwrap_or_default().iter().filter_map(|x| {
        let base = x["urlbase"].as_str()?;
        let id = base.split("OHR.").nth(1).unwrap_or(base).split('_').next().unwrap_or(base).to_string();
        let about = x["copyright"].as_str().unwrap_or_default();
        let (title, credit) = about.split_once(" (©").map(|(a, b)| (a.trim().to_string(), b.trim_end_matches(')').trim().to_string())).unwrap_or((label.to_string(), String::new()));
        Some(Found {
            item: Item { id: format!("bing-{id}"), source: "Bing".into(), title, credit, w: 3840, h: 2160,
                link: x["copyrightlink"].as_str().unwrap_or_default().into(), ..Default::default() },
            full: format!("https://www.bing.com{base}_UHD.jpg"), small: format!("https://www.bing.com{base}_800x480.jpg"), light: None,
        })
    }).collect())
}

/// Where a kind's pictures can come from, tried from a random one onward until one has something.
fn search(kind: &str, label: &str, games: &[String], films: &[String], size: (u32, u32), fit: bool) -> Result<Vec<Found>, String> {
    // the first ones in a random order; the last one only when they find nothing
    let (first, last_resort): (&[&str], Option<&str>) = match kind { "art" => (&["aic", "met"], Some("wallhaven")), "nature" | "city" => (&["wallhaven", "wallhaven", "bing"], None), _ => (&["wallhaven"], None) };
    let start = random(first.len());
    let order: Vec<&str> = (0..first.len()).map(|i| first[(start + i) % first.len()]).chain(last_resort).collect();
    let mut last = String::from("nothing found");
    for source in order {
        let got = match source {
            "aic" => art(size, fit),
            "met" => met(size, fit),
            "bing" => bing(label),
            _ => wallhaven(kind, label, games, films, size, fit),
        };
        match got { Ok(f) if !f.is_empty() => return Ok(f), Ok(_) => {}, Err(e) => last = e }
    }
    Err(last)
}

fn get_bytes(url: &str) -> Result<Vec<u8>, String> {
    let r = crate::online::agent().get(url).set("AIC-User-Agent", "RoozPod (https://github.com/da3m0nz/RoozPod)").call().map_err(|e| e.to_string())?;
    if !r.content_type().starts_with("image/") { return Err("not a picture".into()); }
    let mut bytes = Vec::new();
    use std::io::Read;
    r.into_reader().take(80 << 20).read_to_end(&mut bytes).map_err(|e| e.to_string())?;
    Ok(bytes)
}

fn download(url: &str, to: &Path, least: usize) -> Result<Option<(u32, u32)>, String> {
    let bytes = get_bytes(url)?;
    if bytes.len() < least { return Err("too small".into()); }
    let size = image_size(&bytes);
    std::fs::write(to, bytes).map_err(|e| e.to_string())?;
    Ok(size)
}

/// The width and height written in a JPEG's or PNG's header.
fn image_size(b: &[u8]) -> Option<(u32, u32)> {
    let be16 = |i: usize| b.get(i..i + 2).map(|x| u16::from_be_bytes([x[0], x[1]]) as u32);
    if b.starts_with(&[0x89, b'P', b'N', b'G']) {
        let be32 = |i: usize| b.get(i..i + 4).map(|x| u32::from_be_bytes([x[0], x[1], x[2], x[3]]));
        return Some((be32(16)?, be32(20)?));
    }
    if !b.starts_with(&[0xFF, 0xD8]) { return None; }
    let mut i = 2;
    while i + 9 < b.len() {
        if b[i] != 0xFF { i += 1; continue; }
        let m = b[i + 1];
        if m == 0xFF { i += 1; continue; }
        if m == 0xD8 || m == 0x01 || (0xD0..=0xD7).contains(&m) { i += 2; continue; }
        // a frame header has the size; the others are skipped by their length
        if matches!(m, 0xC0..=0xC3 | 0xC5..=0xC7 | 0xC9..=0xCB | 0xCD..=0xCF) { return Some((be16(i + 7)?, be16(i + 5)?)); }
        i += 2 + be16(i + 2)? as usize;
    }
    None
}

fn ext(url: &str) -> &str { if url.ends_with(".png") { "png" } else { "jpg" } }

/// Finds, downloads and sets a new picture. Runs on its own thread; one at a time.
pub fn change(app: &AppHandle) {
    if BUSY.swap(true, Ordering::SeqCst) { return; }
    *STATUS.lock().unwrap() = 1;
    let _ = app.emit("wall", ());
    let app = app.clone();
    std::thread::spawn(move || {
        crate::background_thread();
        let ok = fetch(&app);
        *STATUS.lock().unwrap() = if ok.is_ok() { 0 } else { 2 };
        if let Err(e) = ok { eprintln!("wallpaper: {e}"); }
        *LAST_TRY.lock().unwrap() = Some(Instant::now());
        BUSY.store(false, Ordering::SeqCst);
        let _ = app.emit("wall", ());
        // one ready picture was used: the next one gets its date now, and a new one is fetched
        prepare_next(&app);
        fill(&app, true);
    });
}

fn fetch(app: &AppHandle) -> Result<(), String> {
    let s = app.state::<State>().settings.lock().unwrap().clone();
    let dir = folder(app).ok_or("no folder")?;
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let prefer = PREFER.lock().unwrap().take();
    // one downloaded ahead, unless a kind was just added
    let ready = with_store(app, |st| match &prefer {
        None => {
            while !st.ahead.is_empty() { let it = st.ahead.remove(0); if dir.join(&it.file).exists() { return Some(it); } }
            None
        }
        // a kind just chosen: one of its spare pictures, if there is one
        Some((kind, None)) => st.spare.iter().position(|it| it.kind == *kind && dir.join(&it.file).exists()).map(|i| st.spare.remove(i)),
        _ => None,
    });
    let mut item = match ready { Some(it) => it, None => find(app, &s, &dir, prefer)? };
    item.at = now();
    // its date drawn already (prepare_next) for today and these settings: straight onto the desktop
    let dated_ready = s.wall_date && item.dated_day == roozpod_core::today() && !item.dated.is_empty()
        && item.dated_key == date_key(app, &s) && dir.join(&item.dated).exists();
    set_desktop(app, &dir.join(if dated_ready { &item.dated } else { &item.file }));
    let keep = s.wall_keep;
    let old = with_store(app, |st| {
        st.history.retain(|h| h.id != item.id);
        st.history.push(item.clone());
        st.current = Some(item.clone());
        st.changed = now();
        st.day = roozpod_core::today();
        tidy(st, keep)
    });
    for f in old { let _ = std::fs::remove_file(dir.join(f)); }
    if s.wall_date && !dated_ready { ask_for_date(app, &item); }
    Ok(())
}

/// Downloads pictures ahead, up to «عکس‌های آماده», in the background (one job at a time with
/// `change`); stops at the first failure.
pub fn fill_ahead(app: &AppHandle) { fill(app, false) }
/// «به‌روزرسانی الان»: without waiting the half hour.
pub fn fill_now(app: &AppHandle) { fill(app, true) }
/// How many pictures are ready ahead, and their size in bytes.
pub fn ahead_kept(app: &AppHandle) -> (usize, u64) {
    let Some(dir) = folder(app) else { return (0, 0) };
    with_store(app, |st| (st.ahead.len(), st.ahead.iter().chain(st.spare.iter()).flat_map(|a| [&a.file, &a.thumb, &a.dated]).filter_map(|f| std::fs::metadata(dir.join(f)).ok()).map(|m| m.len()).sum()))
}
fn fill(app: &AppHandle, now: bool) {
    let s = app.state::<State>().settings.lock().unwrap().clone();
    if !s.wall { return; }
    let Some(dir) = folder(app) else { return };
    // spares of a kind that is chosen now join the ready pictures first (nothing to download)
    let want = with_store(app, |st| {
        let mut want = (s.wall_ahead as usize).saturating_sub(st.ahead.len());
        while want > 0 {
            let Some(i) = st.spare.iter().position(|it| chosen(&s, &it.kind)) else { break };
            let it = st.spare.remove(i);
            st.ahead.push(it);
            want -= 1;
        }
        want
    });
    if want == 0 && spares_wanted(app, &s).is_empty() { return; }
    // not more than every half hour
    static LAST: Mutex<Option<Instant>> = Mutex::new(None);
    if !now && LAST.lock().unwrap().is_some_and(|t| t.elapsed() < Duration::from_secs(1800)) { return; }
    if FILLING.swap(true, Ordering::SeqCst) { return; }
    *LAST.lock().unwrap() = Some(Instant::now());
    let app = app.clone();
    std::thread::spawn(move || {
        crate::background_thread();
        // the chosen kinds first, then SPARES of every other kind
        let mut failed = false;
        for _ in 0..want {
            match find(&app, &s, &dir, None) {
                Ok(it) => { with_store(&app, |st| st.ahead.push(it)); prepare_next(&app); }
                Err(e) => { eprintln!("wallpaper ahead: {e}"); failed = true; break }
            }
        }
        if !failed {
            'kinds: for (kind, n) in spares_wanted(&app, &s) {
                for _ in 0..n {
                    match find(&app, &s, &dir, Some((kind.to_string(), None))) {
                        // find falls back to a chosen kind when this one has nothing: that one is ready ahead
                        Ok(it) => with_store(&app, |st| if chosen(&s, &it.kind) { st.ahead.push(it) } else { st.spare.push(it) }),
                        Err(e) => { eprintln!("wallpaper spare ({kind}): {e}"); continue 'kinds }
                    }
                }
            }
        }
        FILLING.store(false, Ordering::SeqCst);
        let _ = app.emit("wall", ());
    });
}

/// The kinds not chosen that have fewer than SPARES pictures waiting, and how many each lacks.
fn spares_wanted(app: &AppHandle, s: &crate::settings::Settings) -> Vec<(&'static str, usize)> {
    with_store(app, |st| KINDS.iter().map(|k| k.0).filter(|k| !chosen(s, k))
        .map(|k| (k, SPARES.saturating_sub(st.spare.iter().filter(|it| it.kind == k).count()))).filter(|x| x.1 > 0).collect())
}

/// The chosen kinds changed: ready pictures of a kind no longer chosen become its spares (up to
/// SPARES; the rest are deleted), and the ready list fills again from the kinds chosen now.
fn regroup(app: &AppHandle, s: &crate::settings::Settings) {
    let Some(dir) = folder(app) else { return };
    let gone = with_store(app, |st| {
        let (keep, out): (Vec<Item>, Vec<Item>) = std::mem::take(&mut st.ahead).into_iter().partition(|it| chosen(s, &it.kind));
        st.ahead = keep;
        let mut gone = Vec::new();
        for it in out {
            if !it.kind.is_empty() && st.spare.iter().filter(|x| x.kind == it.kind).count() < SPARES { st.spare.push(it) } else { gone.push(it) }
        }
        gone
    });
    for it in gone { for f in [it.file, it.thumb, it.dated] { if !f.is_empty() { let _ = std::fs::remove_file(dir.join(f)); } } }
}

/// Removes the pictures downloaded ahead and the spares (the tone, size or fit changed).
fn drop_ahead(app: &AppHandle) {
    let Some(dir) = folder(app) else { return };
    for it in with_store(app, |st| { let mut all = std::mem::take(&mut st.ahead); all.append(&mut st.spare); all }) {
        for f in [it.file, it.thumb, it.dated] { if !f.is_empty() { let _ = std::fs::remove_file(dir.join(f)); } }
    }
}

/// Finds a picture and downloads it (and its small copy) into the folder.
fn find(app: &AppHandle, s: &crate::settings::Settings, dir: &Path, prefer: Option<(String, Option<String>)>) -> Result<Item, String> {
    let kinds: Vec<&str> = KINDS.iter().map(|k| k.0).filter(|k| s.wall_kinds.is_empty() || s.wall_kinds.iter().any(|w| w == k)).collect();
    let size = wanted(app, s.wall_res);
    let dark = match s.wall_tone { 1 => Some(false), 2 => Some(true), _ => Some(system_dark(app)) };
    let seen = with_store(app, |st| st.seen.iter().cloned().chain(st.ahead.iter().chain(st.spare.iter()).map(|a| a.id.clone())).collect::<Vec<_>>());
    let mut last = String::from("nothing found");
    for attempt in 0..4 {
        // a kind just added comes first (twice, in case the first try finds nothing)
        let (kind, only) = match &prefer { Some((k, q)) if attempt < 2 => (k.clone(), q.clone()), _ => (kinds[random(kinds.len())].to_string(), None) };
        let kind = kind.as_str();
        let label = KINDS.iter().find(|k| k.0 == kind).map(|k| k.1).unwrap_or_default();
        let (games, films) = match (&only, kind) { (Some(q), "games") => (vec![q.clone()], s.wall_films.clone()), (Some(q), "film") => (s.wall_games.clone(), vec![q.clone()]), _ => (s.wall_games.clone(), s.wall_films.clone()) };
        let found = search(kind, label, &games, &films, size, s.wall_fit);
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
        item.kind = kind.to_string();
        item.file = format!("{}.{}", item.id, ext(&f.full));
        item.thumb = format!("{}-small.jpg", item.id);
        match download(&f.full, &dir.join(&item.file), 20_000) {
            Ok(Some((w, h))) => { item.w = w; item.h = h; }
            Ok(None) => {}
            Err(e) => { last = e; continue }
        }
        let _ = download(&f.small, &dir.join(&item.thumb), 500);
        item.at = now();
        with_store(app, |st| {
            st.seen.push(item.id.clone());
            if st.seen.len() > 500 { st.seen.drain(..st.seen.len() - 500); }
        });
        return Ok(item);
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
        (EN_WEEK[wd].to_string(), format!("{} {}", d.d, EN_MONTHS[(d.m - 1).clamp(0, 11) as usize]), d.y.to_string())
    } else {
        let d = roozpod_core::from_day(roozpod_core::PERSIAN, j);
        let p = roozpod_core::persian_text;
        (roozpod_core::WEEK[wd].to_string(), format!("{} {}", p(&d.d.to_string()), roozpod_core::MONTHS[0][(d.m - 1).clamp(0, 11) as usize]), p(&d.y.to_string()))
    };
    let comma = if cal == 1 { ", " } else { "، " };
    let year_after = |d: &str| format!("{d} {year}");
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
struct DateJob { file: String, key: String, data: String, day: String, year: String, id: String, j: i32, w: u32, h: u32, latin: bool, pos: u8, size: u8, fx: u8, color: u8, hex: String, grad: u8, dark: bool }

/// Everything the date's look depends on: a dated copy drawn with another key is drawn again.
fn date_key(app: &AppHandle, s: &crate::settings::Settings) -> String {
    let (w, h) = wanted(app, s.wall_res);
    let dark = s.wall_date_color == 0 && system_dark(app);
    format!("{}-{}-{}-{}-{}-{}-{}-{}-{dark}-{w}x{h}", s.wall_date_style, s.wall_date_cal, s.wall_date_pos, s.wall_date_size, s.wall_date_fx, s.wall_date_color, s.wall_date_hex, s.wall_date_grad)
}

/// Draws today's date on the next ready picture before it is wanted, so «بعدی» only has to
/// hand a finished file to the system. Asked once per picture, day and look.
pub fn prepare_next(app: &AppHandle) {
    let s = app.state::<State>().settings.lock().unwrap().clone();
    if !s.wall || !s.wall_date { return; }
    let Some(dir) = folder(app) else { return };
    let (today, key) = (roozpod_core::today(), date_key(app, &s));
    let Some(next) = with_store(app, |st| st.ahead.first().cloned()) else { return };
    if next.dated_day == today && next.dated_key == key && !next.dated.is_empty() && dir.join(&next.dated).exists() { return; }
    let want = (next.id.clone(), key, today);
    { let mut last = PREPARED.lock().unwrap(); if *last == want { return; } *last = want; }
    ask_for_date(app, &next);
}

/// Asks the small window's page to draw today's date on the picture (it has the fonts); it sends
/// the result back to `wall_dated`.
fn ask_for_date(app: &AppHandle, item: &Item) {
    let Some(dir) = folder(app) else { return };
    let Ok(bytes) = std::fs::read(dir.join(&item.file)) else { return };
    let j = roozpod_core::today();
    let s = app.state::<State>().settings.lock().unwrap().clone();
    let (style, cal, pos, size) = (s.wall_date_style, s.wall_date_cal, s.wall_date_pos, s.wall_date_size);
    let (day, year) = date_lines(j, style, cal);
    let mime = if item.file.ends_with(".png") { "image/png" } else { "image/jpeg" };
    // drawn at the screen's size (or the chosen one), so the date is never cropped away
    let res = app.state::<State>().settings.lock().unwrap().wall_res;
    let (w, h) = wanted(app, res);
    DRAWN_DARK.store(if system_dark(app) { 2 } else { 1 }, Ordering::SeqCst);
    let job = DateJob { file: item.file.clone(), key: date_key(app, &s), data: format!("data:{mime};base64,{}", b64(&bytes)), day, year, id: item.id.clone(), j, w, h, latin: cal == 1, pos, size, fx: s.wall_date_fx, color: s.wall_date_color, hex: s.wall_date_hex.clone(), grad: s.wall_date_grad, dark: system_dark(app) };
    let _ = app.emit_to("board", "wall-date", job);
}

#[tauri::command]
pub fn wall_dated(app: AppHandle, id: String, j: i32, data: String, key: Option<String>) -> Result<(), String> {
    let dir = folder(&app).ok_or("no folder")?;
    let bytes = unb64(data.split_once(',').map(|x| x.1).unwrap_or(&data)).ok_or("bad picture")?;
    // a new name each time: Windows keeps showing a picture it has seen under the same name
    let name = format!("{id}-date-{j}-{}.jpg", now() % 100_000);
    std::fs::write(dir.join(&name), bytes).map_err(|e| e.to_string())?;
    let old = with_store(&app, |st| {
        let mut old = String::new();
        // the ready pictures too: prepare_next draws the next one's date before it is shown
        for it in st.history.iter_mut().chain(st.current.iter_mut()).chain(st.ahead.iter_mut()).filter(|h| h.id == id) {
            if it.dated != name { old = std::mem::replace(&mut it.dated, name.clone()); }
            it.dated_day = j;
            if let Some(k) = &key { it.dated_key = k.clone(); }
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
    if std::env::var_os("ROOZPOD_WALL_TEST").is_some() { println!("wallpaper: {} at {}", path.display(), chrono::Utc::now().timestamp_millis()); }
}

// ---------- every 20 seconds ----------

pub fn tick(app: &AppHandle) {
    let (on, every, date) = { let st = app.state::<State>(); let s = st.settings.lock().unwrap(); (s.wall, s.wall_every, s.wall_date) };
    if !on || BUSY.load(Ordering::SeqCst) { return; }
    // nothing is seen behind a full-screen video or game: the picture and its chores wait
    if crate::screen_busy() { return; }
    // after a failure, wait ten minutes
    if *STATUS.lock().unwrap() == 2 && LAST_TRY.lock().unwrap().is_some_and(|t| t.elapsed() < Duration::from_secs(600)) { return; }
    let today = roozpod_core::today();
    let (due, redate) = with_store(app, |st| {
        let secs = every_secs(every);
        let due = !st.locked && (st.current.is_none() || if secs == 0 { st.day != today } else { now() - st.changed >= secs });
        (due, st.current.clone().filter(|c| date && c.dated_day != today))
    });
    // the date follows the system's light or dark: drawn again when it changes
    let follows = { let st = app.state::<State>(); let s = st.settings.lock().unwrap(); s.wall_date && s.wall_date_color == 0 };
    let dark = if system_dark(app) { 2 } else { 1 };
    let flipped = follows && DRAWN_DARK.load(Ordering::SeqCst) != 0 && DRAWN_DARK.load(Ordering::SeqCst) != dark;
    let redate = redate.or_else(|| if flipped { with_store(app, |st| st.current.clone()) } else { None });
    if due || PENDING.swap(false, Ordering::SeqCst) { change(app); }
    else if let Some(c) = redate { ask_for_date(app, &c); with_store(app, |st| if let Some(c) = st.current.as_mut() { c.dated_day = today; }); }
    else if *STATUS.lock().unwrap() == 0 { fill_ahead(app); prepare_next(app); }
}

/// The settings changed: the date switched on or off, or the feature turned on.
pub fn settings_changed(app: &AppHandle, before: &crate::settings::Settings, after: &crate::settings::Settings) {
    if !after.wall { return; }
    let Some(dir) = folder(app) else { return };
    let cur = with_store(app, |st| st.current.clone());
    // kinds, games or films changed: a new picture now, from what was just added if anything was
    let kinds_changed = before.wall_kinds != after.wall_kinds || before.wall_games != after.wall_games || before.wall_films != after.wall_films;
    if before.wall_tone != after.wall_tone || before.wall_res != after.wall_res || before.wall_fit != after.wall_fit { drop_ahead(app); }
    else if kinds_changed { regroup(app, after); }
    if before.wall && kinds_changed && cur.is_some() && !with_store(app, |st| st.locked) {
        let added = |a: &[String], b: &[String]| a.iter().find(|x| !b.contains(x)).cloned();
        let has = |k: &str| after.wall_kinds.iter().any(|x| x == k);
        let prefer = if let Some(g) = added(&after.wall_games, &before.wall_games).filter(|_| has("games")) { Some(("games".to_string(), Some(g))) }
            else if let Some(f) = added(&after.wall_films, &before.wall_films).filter(|_| has("film")) { Some(("film".to_string(), Some(f))) }
            else { added(&after.wall_kinds, &before.wall_kinds).map(|k| (k, None)) };
        *PREFER.lock().unwrap() = prefer;
        if BUSY.load(Ordering::SeqCst) { PENDING.store(true, Ordering::SeqCst); } else { change(app); }
        return;
    }
    match cur {
        None => change(app),
        Some(c) if !before.wall || before.wall_date != after.wall_date || before.wall_date_style != after.wall_date_style || before.wall_date_cal != after.wall_date_cal
            || before.wall_date_pos != after.wall_date_pos || before.wall_date_size != after.wall_date_size || before.wall_date_fx != after.wall_date_fx
            || before.wall_date_color != after.wall_date_color || before.wall_date_hex != after.wall_date_hex || before.wall_date_grad != after.wall_date_grad => {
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
    /// an earlier picture to go back to, or a later one to go forward to
    back: bool,
    forward: bool,
    /// pictures ready for days without internet
    ahead: usize,
}

#[tauri::command]
pub fn wall_info(app: AppHandle) -> Info {
    let dir = folder(&app);
    let (current, liked, locked) = with_store(&app, |st| (st.current.clone(), st.current.as_ref().is_some_and(|c| st.liked.contains(&c.id)), st.locked));
    let thumb = current.as_ref().zip(dir.as_ref()).and_then(|(c, d)| std::fs::read(d.join(&c.thumb)).ok()).map(|b| format!("data:image/jpeg;base64,{}", b64(&b))).unwrap_or_default();
    let (mut count, mut bytes) = (0usize, 0u64);
    if let Some(d) = &dir { for e in std::fs::read_dir(d).into_iter().flatten().flatten() {
        let n = e.file_name().to_string_lossy().to_string();
        if n.ends_with(".json") || n.contains("-small") || e.path().is_dir() { continue; }
        if !n.contains("-date-") { count += 1; }
        bytes += e.metadata().map(|m| m.len()).unwrap_or(0);
    } }
    let res = app.state::<State>().settings.lock().unwrap().wall_res;
    let _ = wanted(&app, res);
    let (back, forward) = with_store(&app, |st| { let (i, n) = (place(st), st.history.len()); (i.is_some_and(|i| i > 0), i.is_some_and(|i| i + 1 < n)) });
    let ahead = with_store(&app, |st| st.ahead.len());
    Info { status: *STATUS.lock().unwrap(), current, liked, locked, thumb, count: count.saturating_sub(ahead), bytes, screen: *SCREEN.lock().unwrap(), back, forward, ahead }
}

/// Where the current picture is in the history (oldest first).
fn place(st: &Store) -> Option<usize> {
    let id = &st.current.as_ref()?.id;
    st.history.iter().position(|h| h.id == *id)
}

/// Puts a picture from the history back on the desktop, with today's date if it is on.
fn show(app: &AppHandle, item: Item) {
    let Some(dir) = folder(app) else { return };
    if !dir.join(&item.file).exists() { return; }
    with_store(app, |st| { st.current = Some(item.clone()); st.changed = now(); st.day = roozpod_core::today(); });
    let date = app.state::<State>().settings.lock().unwrap().wall_date;
    if date { ask_for_date(app, &item); } else { set_desktop(app, &dir.join(&item.file)); }
    let _ = app.emit("wall", ());
}

/// «قبلی»: the picture before this one.
#[tauri::command]
pub fn wall_back(app: AppHandle) -> bool {
    let item = with_store(&app, |st| place(st).filter(|&i| i > 0).map(|i| st.history[i - 1].clone()));
    match item { Some(it) => { show(&app, it); true } None => false }
}

/// «بعدی»: forward again through the pictures seen before, then a new one.
#[tauri::command]
pub fn wall_next(app: AppHandle) {
    let item = with_store(&app, |st| place(st).filter(|&i| i + 1 < st.history.len()).map(|i| st.history[i + 1].clone()));
    match item {
        Some(it) => show(&app, it),
        None => { with_store(&app, |st| st.locked = false); change(&app); }
    }
}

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
    with_store(&app, |st| { st.ahead.clear(); st.spare.clear(); });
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
        crate::background_thread();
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
        assert_eq!(date_lines(j, 0, 1), ("Thursday, 24 December".to_string(), "2026".to_string()));
        assert_eq!(date_lines(j, 3, 1).0, "24 December 2026");
        assert_eq!(date_lines(j, 4, 1).0, "Thursday, 24 December 2026");
    }

    #[test]
    fn picture_sizes() {
        // a PNG header and a JPEG with a frame header after another segment
        let mut png = vec![0x89, b'P', b'N', b'G', 13, 10, 26, 10, 0, 0, 0, 13, b'I', b'H', b'D', b'R'];
        png.extend(1920u32.to_be_bytes()); png.extend(1080u32.to_be_bytes());
        assert_eq!(image_size(&png), Some((1920, 1080)));
        let jpg = [0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 0, 0, 0xFF, 0xC0, 0, 17, 8, 0x08, 0x70, 0x0F, 0x00, 3, 0, 0, 0, 0];
        assert_eq!(image_size(&jpg), Some((3840, 2160)));
        assert_eq!(every_secs(6), 300);
    }

    #[test]
    fn lightness_of_colours() {
        assert!(lightness("#000000").unwrap() < 0.01);
        assert!(lightness("#ffffff").unwrap() > 0.99);
        assert!(lightness("bad").is_none());
    }
}
