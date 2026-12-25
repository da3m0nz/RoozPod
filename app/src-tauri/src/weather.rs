//! Weather for your city from Open-Meteo (free, no key; data CC BY 4.0), air quality from the
//! nearest WAQI station (aqicn.org; its key is given at build time from the WAQI_TOKEN secret)
//! or from Open-Meteo, and prayer times. Only the city's coordinates are sent.
use crate::State;
use roozpod_core::{geo, persian_text, CITIES};
use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::time::{Duration, SystemTime};
use tauri::{AppHandle, Emitter, Manager};

const WAQI_TOKEN: &str = match option_env!("WAQI_TOKEN") { Some(t) => t, None => "" };

/// The forecast, kept on disk (`weather.json`) so it still shows when the internet is down: the
/// 16 days Open-Meteo gives, hour by hour, five days of air, and for the three months after that
/// the usual weather of each day (the average of the last five years).
#[derive(Clone, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct Weather {
    pub ok: bool,
    pub city: usize,
    temp: f64,
    code: i32,
    is_day: bool,
    first_day: i32,
    days: Vec<(f64, f64, i32)>,          // high, low, code; from first_day
    rain: Vec<i32>,                      // the chance of rain or snow (%) each day, −1 unknown
    feels: f64,
    humidity: i32,
    wind: f64,                           // km/h
    /// Every hour of the 16 days: its start (Unix time), temperature, code and whether it is day.
    hours: Vec<(i64, f64, i32, bool)>,
    /// The city's offset from UTC in seconds, for the hours' labels.
    offset: i64,
    aqi: Option<i32>,
    aqi_waqi: bool,                      // from a WAQI station (else Open-Meteo's model)
    aqi_at: Option<SystemTime>,
    /// Open-Meteo's air forecast, hour by hour (Unix time, index), for when no fresh value came.
    air_hours: Vec<(i64, i32)>,
    /// The usual high, low and share of wet days (%) from `normals_first`, for `normals_city`.
    normals: Vec<(f64, f64, i32)>,
    normals_first: i32,
    normals_city: usize,
    normals_at: Option<SystemTime>,
    at: Option<SystemTime>,
    #[serde(skip)] tried: Option<SystemTime>,
    #[serde(skip)] air_tried: Option<SystemTime>,
    #[serde(skip)] normals_tried: Option<SystemTime>,
    #[serde(skip)] waqi_resting: Option<SystemTime>,
    #[serde(skip)] busy: bool,
    /// «به‌روزرسانی الان»: fetch now, whatever the timers say
    #[serde(skip)] force: bool,
    alerted: i32,
}

fn unix_now() -> i64 { SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0) }

/// "2026-12-25T14:00" (or "2026-12-25") at `offset` seconds from UTC, as a Unix time.
fn unix_of(t: &str, offset: i64) -> Option<i64> {
    let n = |a: usize, b: usize| t.get(a..b)?.parse::<u32>().ok();
    let d = chrono::NaiveDate::from_ymd_opt(n(0, 4)? as i32, n(5, 7)?, n(8, 10)?)?;
    let h = if t.len() >= 13 { n(11, 13)? } else { 0 };
    Some(d.and_hms_opt(h, 0, 0)?.and_utc().timestamp() - offset)
}

/// "2026-12-25" as the engine's day number.
fn day_of(t: &str) -> Option<i32> {
    let n = |a: usize, b: usize| t.get(a..b)?.parse::<i32>().ok();
    Some(roozpod_core::to_day(roozpod_core::GREGORIAN, roozpod_core::Date { y: n(0, 4)?, m: n(5, 7)?, d: n(8, 10)? }))
}

impl Weather {
    /// The weather now: the measured values while the forecast is fresh, else the forecast's
    /// value for this hour (offline). None when the forecast has run out.
    fn current(&self) -> Option<(f64, i32, bool, bool)> {
        if !older(self.at, 90 * 60) { return Some((self.temp, self.code, self.is_day, true)); }
        let now = unix_now();
        self.hours.iter().find(|h| h.0 <= now && now < h.0 + 3600).map(|&(_, t, c, d)| (t, c, d, false))
    }
    /// The next hours from this one.
    fn coming(&self) -> impl Iterator<Item = &(i64, f64, i32, bool)> {
        let now = unix_now();
        self.hours.iter().filter(move |h| h.0 + 3600 > now).take(24)
    }
    /// The air index now: a fresh measured value, else the forecast's for this hour.
    fn air(&self) -> Option<(i32, bool)> {
        if let Some(a) = self.aqi.filter(|_| !older(self.aqi_at, 3 * 3600)) { return Some((a, self.aqi_waqi)); }
        let now = unix_now();
        self.air_hours.iter().find(|h| h.0 <= now && now < h.0 + 3600).map(|h| (h.1, false))
    }
    /// How old the forecast is, in words, once it is more than two hours old (no internet).
    fn stale(&self) -> Option<String> {
        let mins = self.at?.elapsed().ok()?.as_secs() / 60;
        if mins < 120 { return None; }
        let ago = if mins < 24 * 60 { format!("{} ساعت پیش", mins / 60) } else { format!("{} روز پیش", mins / (24 * 60)) };
        Some(persian_text(&format!("آفلاین · آخرین به‌روزرسانی {ago}")))
    }
}

/// Where the forecast is kept between runs.
fn cache_path(app: &AppHandle) -> Option<std::path::PathBuf> { app.path().app_local_data_dir().ok().map(|d| d.join("weather.json")) }

/// Reads the forecast kept from the last run, so the weather shows at once and without internet.
pub fn load_cache(app: &AppHandle) {
    let Some(w) = cache_path(app).and_then(|p| std::fs::read(p).ok()).and_then(|b| serde_json::from_slice::<Weather>(&b).ok()) else { return };
    if w.ok { *app.state::<State>().weather.lock().unwrap() = w; }
}
fn save_cache(app: &AppHandle) {
    let Some(p) = cache_path(app) else { return };
    let bytes = serde_json::to_vec(&*app.state::<State>().weather.lock().unwrap()).unwrap_or_default();
    if let Some(d) = p.parent() { let _ = std::fs::create_dir_all(d); }
    let tmp = p.with_extension("tmp");
    if std::fs::write(&tmp, bytes).is_ok() { let _ = std::fs::rename(tmp, p); }
}
/// The size of the forecast kept on disk, in bytes.
pub fn cache_size(app: &AppHandle) -> u64 { cache_path(app).and_then(|p| std::fs::metadata(p).ok()).map_or(0, |m| m.len()) }

/// For «دادهٔ آفلاین»: days of forecast left from today, days of usual weather after them, and
/// minutes since the forecast came (None: none yet).
pub fn kept(app: &AppHandle) -> (i32, i32, Option<u64>) {
    let st = app.state::<State>();
    let city = st.settings.lock().unwrap().city;
    let w = st.weather.lock().unwrap();
    if !w.ok || w.city != city { return (0, 0, None); }
    let today = roozpod_core::today();
    let end = w.first_day + w.days.len() as i32;
    let normal_end = if w.normals_city == city { w.normals_first + w.normals.len() as i32 } else { 0 };
    ((end - today).max(0), (normal_end - end.max(today)).max(0), w.at.and_then(|t| t.elapsed().ok()).map(|d| d.as_secs() / 60))
}
/// Fetches the forecast now.
pub fn force(app: &AppHandle) {
    { let st = app.state::<State>(); let mut w = st.weather.lock().unwrap(); w.force = true; w.normals_tried = None; }
    maybe_fetch(app);
}


fn older(t: Option<SystemTime>, secs: u64) -> bool { t.and_then(|t| t.elapsed().ok()).map_or(true, |d| d > Duration::from_secs(secs)) }

/// The kind of sky for a WMO code: 0 clear, 1 partly cloudy, 2 cloudy, 3 fog, 4 rain, 5 snow, 6 thunder.
fn kind(code: i32) -> i32 {
    match code {
        0 | 1 => 0, 2 => 1, 3 => 2, 45 | 48 => 3,
        71..=77 | 85 | 86 => 5,
        c if c >= 95 => 6,
        c if c >= 51 => 4,
        _ => 2,
    }
}
fn words(code: i32) -> &'static str {
    match code {
        0 => "صاف", 1 => "کمی ابری", 2 => "نیمه‌ابری", 3 => "ابری", 45 | 48 => "مه",
        51 | 53 | 55 | 56 | 57 => "نم‌نم باران", 61 | 63 | 66 => "باران", 65 | 67 => "باران شدید",
        71 | 73 | 77 => "برف", 75 => "برف سنگین", 80 | 81 => "رگبار", 82 => "رگبار شدید",
        85 | 86 => "بارش برف", 95 => "رعد و برق", 96 | 99 => "رعد و برق و تگرگ", _ => "",
    }
}
/// The Meteocons icon for a code, by day or night.
fn icon(code: i32, day: bool) -> &'static str {
    let dn = |d: &'static str, n: &'static str| if day { d } else { n };
    match kind(code) {
        0 => dn("clear-day", "clear-night"),
        1 => dn("partly-cloudy-day", "partly-cloudy-night"),
        2 => "overcast",
        3 => dn("fog-day", "fog-night"),
        4 if (80..=82).contains(&code) => dn("partly-cloudy-day-rain", "partly-cloudy-night-rain"),
        4 if (51..=57).contains(&code) => "drizzle",
        4 => "rain",
        5 => "snow",
        _ => dn("thunderstorms-day-rain", "thunderstorms-night-rain"),
    }
}
/// "۱۲°" or "−۳°".
/// Temperatures in Fahrenheit, as the settings say (set when they load and change).
pub static FAHRENHEIT: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
fn degrees(t: f64) -> String {
    let t = if FAHRENHEIT.load(std::sync::atomic::Ordering::Relaxed) && t > -900.0 { t * 9.0 / 5.0 + 32.0 } else { t };
    // inside left-to-right isolates, so «−۳°» keeps its minus in front in Persian sentences
    let v = t.round() as i64; persian_text(&format!("\u{2066}{}{}°\u{2069}", if v < 0 { "−" } else { "" }, v.abs())) }
fn aqi_words(a: i32) -> &'static str {
    match a { ..=50 => "پاک", 51..=100 => "قابل قبول", 101..=150 => "ناسالم برای حساس‌ها", 151..=200 => "ناسالم", 201..=300 => "بسیار ناسالم", _ => "خطرناک" }
}
/// The six bands: 0 good … 5 hazardous.
fn aqi_level(a: i32) -> usize { match a { ..=50 => 0, 51..=100 => 1, 101..=150 => 2, 151..=200 => 3, 201..=300 => 4, _ => 5 } }
fn aqi_advice(a: i32) -> &'static str {
    [
        "هوا برای همه مناسب است؛ روز خوبی برای بیرون رفتن.",
        "برای بیشتر مردم مناسب است. افراد خیلی حساس فعالیت طولانی بیرون را کم کنند.",
        "کودکان، سالمندان و بیماران قلبی و تنفسی فعالیت طولانی در فضای باز را کم کنند.",
        "همه فعالیت در فضای باز را کم کنند؛ گروه‌های حساس بیرون نروند.",
        "از فعالیت بیرون خودداری کنید و پنجره‌ها را بسته نگه دارید.",
        "وضعیت اضطراری: تا جای ممکن در خانه بمانید.",
    ][aqi_level(a)]
}
fn aqi_color(a: i32) -> &'static str {
    match a { ..=50 => "#3fb950", 51..=100 => "#d6a01d", 101..=150 => "#f0883e", 151..=200 => "#e5534b", 201..=300 => "#a371f7", _ => "#8b1a3a" }
}

fn get(url: &str) -> Option<Value> {
    crate::online::agent().get(url).timeout(Duration::from_secs(20)).call().ok()?.into_string().ok().and_then(|s| serde_json::from_str(&s).ok())
}

fn parse_forecast(v: &Value, w: &mut Weather) -> bool {
    let (Some(cur), Some(daily)) = (v.get("current"), v.get("daily")) else { return false };
    let Some(temp) = cur["temperature_2m"].as_f64() else { return false };
    let num = |a: &Value, i: usize| a.get(i).and_then(Value::as_f64);
    let (hi, lo, codes) = (&daily["temperature_2m_max"], &daily["temperature_2m_min"], &daily["weather_code"]);
    let n = codes.as_array().map_or(0, |a| a.len());
    if n == 0 { return false; }
    w.temp = temp;
    w.code = cur["weather_code"].as_i64().unwrap_or(0) as i32;
    w.is_day = cur["is_day"].as_i64().unwrap_or(1) == 1;
    w.feels = cur["apparent_temperature"].as_f64().unwrap_or(temp);
    w.humidity = cur["relative_humidity_2m"].as_f64().map_or(-1, |h| h.round() as i32);
    w.wind = cur["wind_speed_10m"].as_f64().unwrap_or(-1.0);
    w.rain = (0..n).map(|i| num(&daily["precipitation_probability_max"], i).map_or(-1, |p| p.round() as i32)).collect();
    w.days = (0..n).map(|i| (num(hi, i).unwrap_or(-999.0), num(lo, i).unwrap_or(-999.0), num(codes, i).map_or(-1, |c| c as i32))).collect();
    w.offset = v["utc_offset_seconds"].as_i64().unwrap_or(0);
    if let Some(d) = daily["time"].get(0).and_then(Value::as_str).and_then(day_of) { w.first_day = d; }
    let h = &v["hourly"];
    let times = h["time"].as_array().cloned().unwrap_or_default();
    w.hours = times.iter().enumerate().filter_map(|(i, t)| {
        Some((unix_of(t.as_str()?, w.offset)?, num(&h["temperature_2m"], i)?, num(&h["weather_code"], i)? as i32, num(&h["is_day"], i).unwrap_or(1.0) == 1.0))
    }).collect();
    true
}

/// The US EPA's breakpoints: a concentration (µg/m³) to an index, linear in each band.
fn epa(c: f64, bands: &[(f64, f64, f64, f64)]) -> i32 {
    for (i, &(lo, hi, ilo, ihi)) in bands.iter().enumerate() {
        if c <= hi || i == bands.len() - 1 { let x = c.min(hi); return ((ihi - ilo) * (x - lo) / (hi - lo) + ilo).round() as i32; }
    }
    -1
}
fn parse_air(v: &Value) -> Option<i32> {
    if v.get("status").is_some() {   // WAQI: {"status":"ok","data":{"aqi":57}}; "-" when the station is silent
        return if v["status"] == "ok" { v["data"]["aqi"].as_f64().filter(|a| *a >= 0.0).map(|a| a.round() as i32) } else { None };
    }
    let cur = v.get("current")?;
    if let Some(a) = cur["us_aqi"].as_f64().filter(|a| *a >= 0.0) { return Some(a.round() as i32); }
    // no index this hour: work it out from the particles, as the US EPA does
    const PM25: [(f64, f64, f64, f64); 6] = [(0.0, 9.0, 0.0, 50.0), (9.1, 35.4, 51.0, 100.0), (35.5, 55.4, 101.0, 150.0), (55.5, 125.4, 151.0, 200.0), (125.5, 225.4, 201.0, 300.0), (225.5, 325.4, 301.0, 500.0)];
    const PM10: [(f64, f64, f64, f64); 6] = [(0.0, 54.0, 0.0, 50.0), (55.0, 154.0, 51.0, 100.0), (155.0, 254.0, 101.0, 150.0), (255.0, 354.0, 151.0, 200.0), (355.0, 424.0, 201.0, 300.0), (425.0, 604.0, 301.0, 500.0)];
    let a = cur["pm2_5"].as_f64().map(|c| epa(c, &PM25)).unwrap_or(-1).max(cur["pm10"].as_f64().map(|c| epa(c, &PM10)).unwrap_or(-1));
    (a >= 0).then_some(a)
}

/// Asks for the forecast when there is none, it is for another city or older than half an hour
/// (not more than every ten minutes), and for the air every half hour.
pub fn maybe_fetch(app: &AppHandle) {
    let st = app.state::<State>();
    let s = st.settings.lock().unwrap().clone();
    if !s.weather { return; }
    let (forecast, air, waqi, normals) = {
        let mut w = st.weather.lock().unwrap();
        if w.busy { return; }
        let forecast = w.force || older(w.tried, 600) && (!w.ok || w.city != s.city || older(w.at, 1800));
        w.force = false;
        let air = !forecast && w.ok && older(w.air_tried, 600) && older(w.aqi_at, 1800);
        let normals = w.ok && older(w.normals_tried, 3600) && (w.normals_city != s.city || w.normals.is_empty() || older(w.normals_at, 15 * 24 * 3600));
        if !forecast && !air && !normals { return; }
        w.busy = true;
        if normals { w.normals_tried = Some(SystemTime::now()); }
        if forecast { w.tried = Some(SystemTime::now()); } else if air { w.air_tried = Some(SystemTime::now()); }
        (forecast, air, !WAQI_TOKEN.is_empty() && older(w.waqi_resting, 0), normals)
    };
    let app = app.clone();
    std::thread::spawn(move || {
        let st = app.state::<State>();
        if forecast {
            let mut n = st.weather.lock().unwrap().clone();
            if fetch_forecast(s.city, &mut n) {
                if n.city != s.city { n.aqi = None; n.aqi_at = None; n.air_tried = None; }
                let mut w = st.weather.lock().unwrap();
                let (tried, air_tried) = (w.tried, w.air_tried);
                *w = Weather { tried, air_tried, busy: true, ..n };
            }
        }
        if air || forecast {
            let a = fetch_air(s.city, waqi);
            let mut w = st.weather.lock().unwrap();
            w.air_tried = Some(SystemTime::now());
            match a {
                Some(a) => { w.aqi = Some(a); w.aqi_waqi = waqi; w.aqi_at = Some(SystemTime::now()); }
                None if waqi => { w.waqi_resting = Some(SystemTime::now() + Duration::from_secs(3600)); w.air_tried = None; }   // Open-Meteo next time
                None => {}
            }
        }
        if normals {
            if let Some((first, rows)) = fetch_normals(s.city) {
                let mut w = st.weather.lock().unwrap();
                w.normals = rows; w.normals_first = first; w.normals_city = s.city; w.normals_at = Some(SystemTime::now());
            }
        }
        st.weather.lock().unwrap().busy = false;
        save_cache(&app);
        let _ = app.emit("weather", ());
        alert(&app);
    });
}

/// The forecast for a city, into `n`; false when it did not come.
fn fetch_forecast(city: usize, n: &mut Weather) -> bool {
    let c = &CITIES[city];
    let url = format!("https://api.open-meteo.com/v1/forecast?latitude={:.2}&longitude={:.2}&current=temperature_2m,weather_code,is_day,apparent_temperature,relative_humidity_2m,wind_speed_10m\
        &daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max&hourly=temperature_2m,weather_code,is_day&timezone=auto&forecast_days=16", c.lat, c.lon);
    n.first_day = roozpod_core::today();
    if !get(&url).is_some_and(|v| parse_forecast(&v, n)) { return false; }
    n.ok = true; n.city = city; n.at = Some(SystemTime::now());
    // the air for the next five days, for when no fresh value can come
    let air = format!("https://air-quality-api.open-meteo.com/v1/air-quality?latitude={:.2}&longitude={:.2}&hourly=us_aqi&forecast_days=5&timezone=GMT", c.lat, c.lon);
    if let Some(v) = get(&air) { n.air_hours = parse_air_hours(&v); }
    true
}

fn parse_air_hours(v: &Value) -> Vec<(i64, i32)> {
    let h = &v["hourly"];
    let times = h["time"].as_array().cloned().unwrap_or_default();
    times.iter().enumerate().filter_map(|(i, t)| Some((unix_of(t.as_str()?, 0)?, h["us_aqi"].get(i)?.as_f64().filter(|a| *a >= 0.0)?.round() as i32))).collect()
}

/// How many days of usual weather are kept after today.
const NORMAL_DAYS: i32 = 120;

/// The usual weather of each of the next months' days at a city: the average high and low of
/// that date over the last five years, and how often it rained or snowed then (Open-Meteo's
/// archive). Returns (first day, rows).
fn fetch_normals(city: usize) -> Option<(i32, Vec<(f64, f64, i32)>)> {
    let c = &CITIES[city];
    let today = roozpod_core::today();
    let g = |j: i32| roozpod_core::from_day(roozpod_core::GREGORIAN, j);
    let (a, b) = (g(today - 5 * 365 - 2), g(today - 7));
    let url = format!("https://archive-api.open-meteo.com/v1/archive?latitude={:.2}&longitude={:.2}&start_date={:04}-{:02}-{:02}&end_date={:04}-{:02}-{:02}\
        &daily=temperature_2m_max,temperature_2m_min,precipitation_sum&timezone=auto", c.lat, c.lon, a.y, a.m, a.d, b.y, b.m, b.d);
    let v = get(&url)?;
    let d = &v["daily"];
    let times = d["time"].as_array()?;
    // (sum of highs, sum of lows, wet days, days) for each month and day
    let mut by: std::collections::HashMap<(i32, i32), (f64, f64, i32, i32)> = Default::default();
    for (i, t) in times.iter().enumerate() {
        let Some(t) = t.as_str() else { continue };
        let (Some(m), Some(dd)) = (t.get(5..7).and_then(|x| x.parse::<i32>().ok()), t.get(8..10).and_then(|x| x.parse::<i32>().ok())) else { continue };
        let (Some(hi), Some(lo)) = (d["temperature_2m_max"].get(i).and_then(Value::as_f64), d["temperature_2m_min"].get(i).and_then(Value::as_f64)) else { continue };
        let wet = d["precipitation_sum"].get(i).and_then(Value::as_f64).is_some_and(|p| p >= 1.0);
        let key = if (m, dd) == (2, 29) { (2, 28) } else { (m, dd) };
        let e = by.entry(key).or_default();
        e.0 += hi; e.1 += lo; e.2 += wet as i32; e.3 += 1;
    }
    if by.is_empty() { return None; }
    let rows = (today..today + NORMAL_DAYS).map(|j| {
        let x = g(j);
        let key = if (x.m, x.d) == (2, 29) { (2, 28) } else { (x.m, x.d) };
        by.get(&key).filter(|e| e.3 > 0).map_or((-999.0, -999.0, -1), |e| (e.0 / e.3 as f64, e.1 / e.3 as f64, (e.2 * 100 / e.3)))
    }).collect();
    Some((today, rows))
}

/// The air quality index at a city: the nearest WAQI station, or Open-Meteo's model.
fn fetch_air(city: usize, waqi: bool) -> Option<i32> {
    let c = &CITIES[city];
    let url = if waqi { format!("https://api.waqi.info/feed/geo:{:.4};{:.4}/?token={}", c.lat, c.lon, WAQI_TOKEN) }
        else { format!("https://air-quality-api.open-meteo.com/v1/air-quality?latitude={:.2}&longitude={:.2}&current=us_aqi,pm2_5,pm10", c.lat, c.lon) };
    get(&url).and_then(|v| parse_air(&v))
}

/// The weather of the other cities on the weather page, kept for half an hour.
pub type Others = std::collections::HashMap<usize, Weather>;

/// Asks for another city's weather when there is none or it is older than half an hour
/// (not more than every ten minutes); "weather" is sent when it comes.
fn fetch_other(app: &AppHandle, city: usize) {
    let st = app.state::<State>();
    {
        let mut o = st.others.lock().unwrap();
        let w = o.entry(city).or_default();
        if w.busy || !older(w.tried, 600) || (w.ok && !older(w.at, 1800)) { return; }
        w.busy = true;
        w.tried = Some(SystemTime::now());
    }
    let app = app.clone();
    std::thread::spawn(move || {
        let st = app.state::<State>();
        let mut n = Weather::default();
        let got = fetch_forecast(city, &mut n);
        if got {
            if let Some(a) = fetch_air(city, !WAQI_TOKEN.is_empty()).or_else(|| fetch_air(city, false)) {
                n.aqi = Some(a); n.aqi_waqi = !WAQI_TOKEN.is_empty(); n.aqi_at = Some(SystemTime::now());
            }
        }
        {
            let mut o = st.others.lock().unwrap();
            let w = o.entry(city).or_default();
            let tried = w.tried;
            if got { *w = Weather { tried, ..n }; } else { w.busy = false; }
        }
        let _ = app.emit("weather", ());
    });
}

/// Once a day: rain, snow, thunder or frost tomorrow, or unhealthy air today.
fn alert(app: &AppHandle) {
    let st = app.state::<State>();
    let s = st.settings.lock().unwrap().clone();
    let j = roozpod_core::today();
    let (title, body) = {
        let mut w = st.weather.lock().unwrap();
        if !s.weather || !s.weather_alert || !w.ok || w.city != s.city || w.alerted == j { return; }
        let city = CITIES[s.city].fa;
        let mut out = None;
        if let Some(&(hi, lo, code)) = w.days.get((j + 1 - w.first_day) as usize) {
            let t = match kind(code) { 4 => "فردا باران می‌بارد", 5 => "فردا برف می‌بارد", 6 => "فردا رعد و برق و رگبار", _ if lo <= 0.0 && lo > -900.0 => "فردا یخبندان است", _ => "" };
            if !t.is_empty() { out = Some((t.to_string(), format!("{city} ـ {} ـ بیشینه {} کمینه {}", words(code), degrees(hi), degrees(lo)))); }
        }
        if out.is_none() {
            if let Some(a) = w.aqi.filter(|&a| a > 150 && !older(w.aqi_at, 3 * 3600)) {
                out = Some((format!("هوای امروز {} است", aqi_words(a)), persian_text(&format!("{city} ـ شاخص کیفیت هوا {a}"))));
            }
        }
        let Some(o) = out else { return };
        w.alerted = j;
        o
    };
    crate::notice::show(app, "آب‌وهوا", &title, &body);
}

/// A quiet card at the call to prayer, if it is turned on: the adhans of the chosen method.
pub fn adhan_tick(app: &AppHandle) {
    static LAST: std::sync::Mutex<i64> = std::sync::Mutex::new(0);
    let st = app.state::<State>();
    let s = st.settings.lock().unwrap().clone();
    if !s.adhan { return; }
    let c = &CITIES[if s.prayer_city > 0 { s.prayer_city - 1 } else { s.city }];
    let j = roozpod_core::today();
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, j);
    let t = geo::prayer_times(g.y, g.m, g.d, c.lat, c.lon, s.method, if s.hanafi { 2 } else { 1 });
    let list: &[(usize, &str)] = if geo::METHODS[s.method].shia {
        &[(geo::FAJR, "اذان صبح"), (geo::DHUHR, "اذان ظهر"), (geo::MAGHRIB, "اذان مغرب")]
    } else {
        &[(geo::FAJR, "اذان فجر"), (geo::DHUHR, "اذان ظهر"), (geo::ASR, "اذان عصر"), (geo::MAGHRIB, "اذان مغرب"), (geo::ISHA, "اذان عشا")]
    };
    let now = SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0);
    for &(k, name) in list {
        let at = t[k];
        // within a minute after the moment, once
        if now >= at && now < at + 60 {
            let mut last = LAST.lock().unwrap();
            if *last == at { return; }
            *last = at;
            let local = at + geo::city_offset(c, at) as i64 * 60;
            let detail = format!("به افق {} ـ ساعت {}", c.fa, crate::tools::hhmm(local.rem_euclid(86400) / 60));
            crate::notice::show(app, "اذان", name, &detail);
            return;
        }
    }
}

#[derive(Serialize)]
pub struct DayWeather { temp: String, words: String, icon: String, high: String, low: String,
    /// The day's range in degrees (as shown), for the bars between the week's lowest and highest.
    hi: f64, lo: f64, rain: Option<String>, kind: &'static str,
    /// Not a forecast but the usual weather of this date (the last five years' average).
    normal: bool }
#[derive(Serialize)]
pub struct Now { feels: String, humidity: Option<String>, wind: Option<String> }
#[derive(Serialize)]
pub struct Air { value: String, words: String, color: String, level: usize, advice: String, source: String, at: f64,
    /// The next 24 hours of Open-Meteo's air forecast: the local hour and the index.
    hours: Vec<(String, i32)> }
#[derive(Serialize)]
pub struct Hour { hour: String, temp: String, icon: String }
#[derive(Serialize)]
pub struct WeatherView { city: String, today: Option<DayWeather>, day: Option<DayWeather>, now: Option<Now>, hours: Vec<Hour>, day_hours: Vec<Hour>, aqi: Option<Air>, week: Vec<(i32, DayWeather)>,
    /// Minutes since the forecast came.
    updated: u64,
    /// «آفلاین · آخرین به‌روزرسانی ۳ روز پیش» when it could not be renewed for a while.
    stale: Option<String> }

/// The sky's mood for a card's colours: clear, cloud, rain, snow, storm, fog; and night.
fn mood(code: i32, day: bool) -> &'static str {
    match (kind(code), day) {
        (0 | 1, true) => "clear", (0 | 1, false) => "night", (2, _) => "cloud", (3, _) => "fog", (4, _) => "rain", (5, _) => "snow", _ => "storm",
    }
}
fn shown(t: f64) -> f64 { if FAHRENHEIT.load(std::sync::atomic::Ordering::Relaxed) { t * 9.0 / 5.0 + 32.0 } else { t } }

fn day_weather(w: &Weather, j: i32, now: bool) -> Option<DayWeather> {
    let Some(&(hi, lo, code)) = usize::try_from(j - w.first_day).ok().and_then(|i| w.days.get(i)).filter(|d| d.0 > -900.0 && d.2 >= 0) else { return normal_weather(w, j) };
    let cur = if now { w.current() } else { None };
    let (t, c, d) = cur.map_or((hi, code, true), |(t, c, d, _)| (t, c, d));
    let rain = w.rain.get(usize::try_from(j - w.first_day).ok()?).copied().filter(|&p| p >= 0).map(|p| persian_text(&format!("{p}٪")));
    Some(DayWeather { temp: degrees(t), words: words(c).into(), icon: icon(c, d).into(), high: degrees(hi), low: degrees(lo), hi: shown(hi).round(), lo: shown(lo).round(), rain, kind: mood(c, d), normal: false })
}

/// A day past the forecast: its usual weather, said plainly as such.
fn normal_weather(w: &Weather, j: i32) -> Option<DayWeather> {
    if w.normals_city != w.city { return None; }
    let &(hi, lo, wet) = w.normals.get(usize::try_from(j - w.normals_first).ok()?)?;
    if hi < -900.0 { return None; }
    let code = match wet { 45.. => 61, 25..=44 => 2, _ => 0 };
    Some(DayWeather { temp: degrees(hi), words: "هوای معمول این روز".into(), icon: icon(code, true).into(), high: degrees(hi), low: degrees(lo),
        hi: shown(hi).round(), lo: shown(lo).round(), rain: (wet >= 0).then(|| persian_text(&format!("{wet}٪"))), kind: mood(code, true), normal: true })
}

/// A day's weather for the macOS widgets: the temperature, its words, the weather code and
/// whether it is day (now for today, the day's high for the coming days).
pub fn widget_weather(state: &State, j: i32) -> Option<(String, String, i32, bool)> {
    let s = state.settings.lock().unwrap().clone();
    let w = state.weather.lock().unwrap();
    if !s.weather || !w.ok || w.city != s.city { return None; }
    let now = j == roozpod_core::today();
    let d = day_weather(&w, j, now)?;
    let (code, day) = match (now, w.current()) { (true, Some((_, c, d, _))) => (c, d), _ => (w.days.get(usize::try_from(j - w.first_day).ok()?)?.2, true) };
    Some((d.temp, d.words, code, day))
}

/// The weather for the day card (`day`), now, the next hours, the air and the coming days.
#[tauri::command]
pub fn weather(state: tauri::State<State>, day: i32) -> Option<WeatherView> {
    let s = state.settings.lock().unwrap().clone();
    let w = state.weather.lock().unwrap();
    if !s.weather || !w.ok || w.city != s.city { return None; }
    Some(view(&w, day))
}

#[derive(Serialize)]
pub struct Sky { sun: f64, hour: f64, moon: f64, cover: f64, rain: f64, snow: f64, storm: f64, fog: f64 }

/// What the today card's sky shows now: the Sun's altitude and hour angle in your city
/// (degrees), the Moon's elongation (0 new, 180 full) and how cloudy, rainy or snowy it is.
#[tauri::command]
pub fn sky(state: tauri::State<State>, city: Option<usize>) -> Sky {
    let s = state.settings.lock().unwrap().clone();
    // your city's sky, or (the weather page) another city's
    let city = city.filter(|&c| c < CITIES.len()).unwrap_or(s.city.min(CITIES.len() - 1));
    let c = &CITIES[city];
    let now = chrono::Utc::now().timestamp();
    let (sun, hour) = roozpod_core::geo::sun_position(now, c.lat, c.lon);
    let moon = roozpod_core::sky::elongation(now);
    let code = if !s.weather { 1 } else if city == s.city {
        let w = state.weather.lock().unwrap();
        if w.ok && w.city == s.city { w.current().map_or(1, |c| c.1) } else { 1 }
    } else {
        state.others.lock().unwrap().get(&city).filter(|w| w.ok).and_then(|w| w.current()).map_or(1, |c| c.1)
    };
    let heavy = matches!(code, 65 | 67 | 75 | 82 | 86 | 96 | 99);
    let (cover, rain, snow, storm, fog) = match kind(code) {
        0 => (if code == 0 { 0.06 } else { 0.22 }, 0.0, 0.0, 0.0, 0.0),
        1 => (0.5, 0.0, 0.0, 0.0, 0.0),
        2 => (0.82, 0.0, 0.0, 0.0, 0.0),
        3 => (0.7, 0.0, 0.0, 0.0, 1.0),
        4 => (0.95, if heavy { 1.0 } else if code < 61 { 0.45 } else { 0.75 }, 0.0, 0.0, 0.0),
        5 => (0.9, 0.0, if heavy { 1.0 } else { 0.7 }, 0.0, 0.0),
        _ => (0.97, 0.9, 0.0, 1.0, 0.0),
    };
    Sky { sun, hour, moon, cover, rain, snow, storm, fog }
}

/// A city's weather for the weather page: your city's, or another's (asked for when needed).
#[tauri::command]
pub fn weather_city(app: AppHandle, state: tauri::State<State>, city: usize) -> Option<WeatherView> {
    let s = state.settings.lock().unwrap().clone();
    if !s.weather || city >= CITIES.len() { return None; }
    let today = roozpod_core::today();
    if city == s.city {
        let w = state.weather.lock().unwrap();
        return (w.ok && w.city == s.city).then(|| view(&w, today));
    }
    fetch_other(&app, city);
    let o = state.others.lock().unwrap();
    o.get(&city).filter(|w| w.ok).map(|w| view(w, today))
}

fn view(w: &Weather, day: i32) -> WeatherView {
    let today = roozpod_core::today();
    let hour = |&(at, t, c, d): &(i64, f64, i32, bool)| Hour { hour: persian_text(&roozpod_core::hour_only(((at + w.offset).rem_euclid(86400) / 3600) as i64)), temp: degrees(t), icon: icon(c, d).into() };
    let fresh = w.current().is_some_and(|c| c.3);
    WeatherView {
        city: CITIES[w.city].fa.into(),
        today: day_weather(w, today, true),
        day: day_weather(w, day, day == today),
        now: fresh.then(|| Now {
            feels: degrees(w.feels),
            humidity: (w.humidity >= 0).then(|| persian_text(&format!("{}٪", w.humidity))),
            wind: (w.wind >= 0.0).then(|| persian_text(&(w.wind.round() as i32).to_string())),
        }),
        hours: w.coming().step_by(3).take(6).map(hour).collect(),
        day_hours: w.coming().step_by(2).take(12).map(hour).collect(),
        aqi: w.air().map(|(a, waqi)| {
            let level = aqi_level(a);
            // where the value sits on the gauge: each of the six bands takes a sixth of it
            let bands = [(0, 50), (51, 100), (101, 150), (151, 200), (201, 300), (301, 500)];
            let (lo, hi) = bands[level];
            let at = (level as f64 + ((a.min(500) - lo) as f64 / (hi - lo) as f64).clamp(0.0, 1.0)) / 6.0;
            Air { value: persian_text(&a.to_string()), words: aqi_words(a).into(), color: aqi_color(a).into(), level, advice: aqi_advice(a).into(),
                source: if waqi { "نزدیک‌ترین ایستگاه سنجش (WAQI)".into() } else { "مدل Open-Meteo (CAMS)".into() }, at,
                hours: { let now = unix_now(); w.air_hours.iter().filter(|h| h.0 + 3600 > now).take(24)
                    .map(|&(t, a)| (persian_text(&roozpod_core::hour_only(((t + w.offset).rem_euclid(86400) / 3600) as i64)), a)).collect() } }
        }),
        week: (today..today + 7).filter_map(|j| day_weather(w, j, false).map(|d| (j, d))).collect(),
        updated: w.at.and_then(|t| t.elapsed().ok()).map(|d| d.as_secs() / 60).unwrap_or(0),
        stale: w.stale(),
    }
}
#[derive(Serialize)]
pub struct Prayers { city: String, rows: Vec<(String, String, bool)>,
    /// How long until the next one: «۴۰ دقیقه دیگر», «۲ ساعت دیگر».
    left: Option<String> }

/// A day's six prayer times in the prayer city (the next one marked, today).
#[tauri::command]
pub fn prayers(state: tauri::State<State>, day: i32) -> Prayers { prayer_rows(&state, day) }

/// The six prayer times of a day as in `prayers`, with the moment of each (for the macOS widgets).
pub fn prayer_moments(state: &State, day: i32) -> Vec<(String, String, i64)> {
    let s = state.settings.lock().unwrap().clone();
    if !s.prayers { return Vec::new(); }
    let c = &CITIES[if s.prayer_city > 0 { s.prayer_city - 1 } else { s.city }];
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, day);
    let t = geo::prayer_times(g.y, g.m, g.d, c.lat, c.lon, s.method, if s.hanafi { 2 } else { 1 });
    let rows = prayer_rows(state, day).rows;
    let ids = if geo::METHODS[s.method].shia { [geo::FAJR, geo::SUNRISE, geo::DHUHR, geo::SUNSET, geo::MAGHRIB, geo::MIDNIGHT] } else { [geo::FAJR, geo::SUNRISE, geo::DHUHR, geo::ASR, geo::MAGHRIB, geo::ISHA] };
    rows.into_iter().zip(ids).map(|((name, time, _), k)| (name, time, t[k])).collect()
}

fn prayer_rows(state: &State, day: i32) -> Prayers {
    let s = state.settings.lock().unwrap().clone();
    let c = &CITIES[if s.prayer_city > 0 { s.prayer_city - 1 } else { s.city }];
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, day);
    let t = geo::prayer_times(g.y, g.m, g.d, c.lat, c.lon, s.method, if s.hanafi { 2 } else { 1 });
    let shia = geo::METHODS[s.method].shia;
    let (ids, names): ([usize; 6], [&str; 6]) = if shia {
        ([geo::FAJR, geo::SUNRISE, geo::DHUHR, geo::SUNSET, geo::MAGHRIB, geo::MIDNIGHT], ["اذان صبح", "طلوع خورشید", "اذان ظهر", "غروب خورشید", "اذان مغرب", "نیمه‌شب شرعی"])
    } else {
        ([geo::FAJR, geo::SUNRISE, geo::DHUHR, geo::ASR, geo::MAGHRIB, geo::ISHA], ["فجر", "طلوع خورشید", "ظهر", "عصر", "مغرب", "عشا"])
    };
    let now = SystemTime::now().duration_since(SystemTime::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0);
    let next = if day == roozpod_core::today() { ids.iter().position(|&k| t[k] > now) } else { None };
    let left = next.map(|i| {
        let mins = ((t[ids[i]] - now) / 60).max(1);
        if mins < 60 { persian_text(&format!("{mins} دقیقه دیگر")) } else { persian_text(&format!("{} ساعت دیگر", (mins + 30) / 60)) }
    });
    Prayers {
        left,
        city: c.fa.into(),
        rows: ids.iter().zip(names).enumerate().map(|(i, (&k, n))| {
            let local = t[k] + geo::city_offset(c, t[k]) as i64 * 60;
            (n.to_string(), crate::tools::hhmm(local.rem_euclid(86400) / 60), next == Some(i))
        }).collect(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn forecast_and_air() {
        let v: Value = serde_json::from_str(r#"{"current":{"temperature_2m":12.4,"weather_code":61,"is_day":0},
            "hourly":{"time":["2026-12-15T19:00","2026-12-15T20:00"],"temperature_2m":[12.1,11.0],"weather_code":[61,3],"is_day":[0,0]},
            "daily":{"time":["2026-12-15","2026-12-16"],"weather_code":[61,71],"temperature_2m_max":[14.2,6.0],"temperature_2m_min":[7.9,-1.5]}}"#).unwrap();
        let mut w = Weather::default();
        assert!(parse_forecast(&v, &mut w));
        assert_eq!(w.code, 61);
        assert!(!w.is_day);
        assert_eq!(w.days[1], (6.0, -1.5, 71));
        assert_eq!(w.hours[1], (unix_of("2026-12-15T20:00", 0).unwrap(), 11.0, 3, false));
        assert_eq!(w.hours[1].0 - w.hours[0].0, 3600);
        assert_eq!(w.first_day, day_of("2026-12-15").unwrap());
        assert_eq!(degrees(-1.5), "\u{2066}−۲°\u{2069}");   // kept left to right inside Persian text
        assert_eq!(icon(61, false), "rain");
        let waqi: Value = serde_json::from_str(r#"{"status":"ok","data":{"aqi":157}}"#).unwrap();
        assert_eq!(parse_air(&waqi), Some(157));
        let silent: Value = serde_json::from_str(r#"{"status":"ok","data":{"aqi":"-"}}"#).unwrap();
        assert_eq!(parse_air(&silent), None);
        let om: Value = serde_json::from_str(r#"{"current":{"us_aqi":null,"pm2_5":35.4,"pm10":20}}"#).unwrap();
        assert_eq!(parse_air(&om), Some(100));
        // kept on disk and read back the same
        let back: Weather = serde_json::from_slice(&serde_json::to_vec(&w).unwrap()).unwrap();
        assert_eq!(back.days, w.days);
        assert_eq!(back.hours, w.hours);
    }
}
