//! Cities, their local time, and prayer times: a port of src/cities.h and src/prayer.h.
use crate::{from_day, to_day, Date, PERSIAN};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Zone { None, Eu, Us, Australia, NewZealand, Egypt, Lebanon, Iran, Chile }

#[derive(Clone, Copy, Debug)]
pub struct City { pub fa: &'static str, pub en: &'static str, pub lat: f64, pub lon: f64, pub utc_minutes: i32, pub dst: Zone }

pub use crate::places::CITIES;

/// Days since 1970-01-01 of a Gregorian date.
pub fn civil_days(y: i64, m: i64, d: i64) -> i64 {
    let (y, m) = if m <= 2 { (y - 1, m + 12) } else { (y, m) };
    365 * y + y.div_euclid(4) - y.div_euclid(100) + y.div_euclid(400) + (153 * (m - 3) + 2) / 5 + d - 719469
}
fn weekday_of(days: i64) -> i64 { (days + 4).rem_euclid(7) }   // 0 Sunday
fn last_weekday(y: i64, m: i64, wd: i64) -> i64 {
    let last = civil_days(if m == 12 { y + 1 } else { y }, if m == 12 { 1 } else { m + 1 }, 1) - 1;
    last - (weekday_of(last) - wd + 7) % 7
}
fn nth_weekday(y: i64, m: i64, wd: i64, n: i64) -> i64 {
    let first = civil_days(y, m, 1);
    first + (wd - weekday_of(first) + 7) % 7 + 7 * (n - 1)
}
/// The Gregorian year of a day count since 1970.
fn year_of(days: i64) -> i64 {
    // civil_from_days (H. Hinnant)
    let z = days + 719468;
    let era = z.div_euclid(146097);
    let doe = z - era * 146097;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    yoe + era * 400 + if m <= 2 { 1 } else { 0 }
}

/// Minutes east of UTC at a moment, with daylight saving where the city uses it.
pub fn city_offset(c: &City, utc: i64) -> i32 {
    let std = c.utc_minutes as i64;
    let local = utc + std * 60;
    let y = year_of(local.div_euclid(86400));
    let (s, e, south);
    match c.dst {
        Zone::Eu => { s = last_weekday(y, 3, 0) * 86400 + 3600; e = last_weekday(y, 10, 0) * 86400 + 3600; south = false; }
        Zone::Us => { if y < 2007 { return c.utc_minutes; } s = nth_weekday(y, 3, 0, 2) * 86400 + 7200 - std * 60; e = nth_weekday(y, 11, 0, 1) * 86400 + 7200 - (std + 60) * 60; south = false; }
        Zone::Australia => { s = nth_weekday(y, 10, 0, 1) * 86400 + 7200 - std * 60; e = nth_weekday(y, 4, 0, 1) * 86400 + 10800 - (std + 60) * 60; south = true; }
        Zone::NewZealand => { s = last_weekday(y, 9, 0) * 86400 + 7200 - std * 60; e = nth_weekday(y, 4, 0, 1) * 86400 + 10800 - (std + 60) * 60; south = true; }
        Zone::Chile => { s = nth_weekday(y, 9, 0, 1) * 86400 - std * 60; e = nth_weekday(y, 4, 0, 1) * 86400 - (std + 60) * 60; south = true; }
        Zone::Egypt => { if y < 2023 { return c.utc_minutes; } s = last_weekday(y, 4, 5) * 86400 - std * 60; e = (last_weekday(y, 10, 4) + 1) * 86400 - (std + 60) * 60; south = false; }
        Zone::Lebanon => { s = last_weekday(y, 3, 0) * 86400 - std * 60; e = last_weekday(y, 10, 0) * 86400 - (std + 60) * 60; south = false; }
        Zone::Iran => {
            // Iran kept summer time in 1370-1384 and 1387-1401: from Farvardin 2 to the end of Shahrivar 30.
            let jdn = (local.div_euclid(86400) + 2440588) as i32;
            let p = from_day(PERSIAN, jdn);
            if p.y == 0 || !((1370..=1384).contains(&p.y) || (1387..=1401).contains(&p.y)) { return c.utc_minutes; }
            s = (to_day(PERSIAN, Date { y: p.y, m: 1, d: 2 }) as i64 - 2440588) * 86400 - std * 60;
            e = (to_day(PERSIAN, Date { y: p.y, m: 6, d: 31 }) as i64 - 2440588) * 86400 - (std + 60) * 60;
            south = false;
        }
        Zone::None => return c.utc_minutes,
    }
    let dst = if south { utc >= s || utc < e } else { utc >= s && utc < e };
    if dst { c.utc_minutes + 60 } else { c.utc_minutes }
}

// ---------- prayer times (PrayTimes, H. Hassani) ----------

pub const FAJR: usize = 0;
pub const SUNRISE: usize = 1;
pub const DHUHR: usize = 2;
pub const ASR: usize = 3;
pub const SUNSET: usize = 4;
pub const MAGHRIB: usize = 5;
pub const ISHA: usize = 6;
pub const MIDNIGHT: usize = 7;
pub const PRAYER_TIMES: usize = 8;

pub struct Method { pub name: &'static str, pub fajr: f64, pub isha: f64, pub maghrib: f64, pub isha_minutes: bool, pub shia: bool }
pub static METHODS: [Method; 7] = [
    Method { name: "مؤسسهٔ ژئوفیزیک دانشگاه تهران", fajr: 17.7, isha: 14.0, maghrib: 4.5, isha_minutes: false, shia: true },
    Method { name: "شیعهٔ اثنی‌عشری، قم", fajr: 16.0, isha: 14.0, maghrib: 4.0, isha_minutes: false, shia: true },
    Method { name: "رابطهٔ جهان اسلام", fajr: 18.0, isha: 17.0, maghrib: 0.0, isha_minutes: false, shia: false },
    Method { name: "ام‌القری، مکه", fajr: 18.5, isha: 90.0, maghrib: 0.0, isha_minutes: true, shia: false },
    Method { name: "سازمان نقشه‌برداری مصر", fajr: 19.5, isha: 17.5, maghrib: 0.0, isha_minutes: false, shia: false },
    Method { name: "دانشگاه علوم اسلامی کراچی", fajr: 18.0, isha: 18.0, maghrib: 0.0, isha_minutes: false, shia: false },
    Method { name: "انجمن اسلامی آمریکای شمالی", fajr: 15.0, isha: 15.0, maghrib: 0.0, isha_minutes: false, shia: false },
];

fn rad(d: f64) -> f64 { d * std::f64::consts::PI / 180.0 }
fn deg(r: f64) -> f64 { r * 180.0 / std::f64::consts::PI }
fn fix(a: f64, b: f64) -> f64 { let a = a - b * (a / b).floor(); if a < 0.0 { a + b } else { a } }

fn sun(jd: f64) -> (f64, f64) {
    let d = jd - 2451545.0;
    let g = fix(357.529 + 0.98560028 * d, 360.0);
    let q = fix(280.459 + 0.98564736 * d, 360.0);
    let l = fix(q + 1.915 * rad(g).sin() + 0.020 * rad(2.0 * g).sin(), 360.0);
    let e = 23.439 - 0.00000036 * d;
    let ra = deg((rad(e).cos() * rad(l).sin()).atan2(rad(l).cos())) / 15.0;
    let eqt = q / 15.0 - fix(ra, 24.0);
    let decl = deg((rad(e).sin() * rad(l).sin()).asin());
    (decl, eqt)
}
/// Where the Sun stands at Unix time `t` seen from (lat, lon): its altitude above the horizon
/// and its hour angle (negative in the morning), both in degrees.
pub fn sun_position(t: i64, lat: f64, lon: f64) -> (f64, f64) {
    let jd = t as f64 / 86400.0 + 2440587.5;
    let (decl, eqt) = sun(jd);
    let utc = (t.rem_euclid(86400)) as f64 / 3600.0;
    let ha = fix(utc + lon / 15.0 + eqt - 12.0 + 12.0, 24.0) * 15.0 - 180.0;
    let alt = deg((rad(lat).sin() * rad(decl).sin() + rad(lat).cos() * rad(decl).cos() * rad(ha).cos()).asin());
    (alt, ha)
}
struct Day { jd: f64, lat: f64 }
fn noon(d: &Day, t: f64) -> f64 { let (_, eqt) = sun(d.jd + t); fix(12.0 - eqt, 24.0) }
fn angle_time(d: &Day, angle: f64, t: f64, before_noon: bool) -> f64 {
    let (decl, _) = sun(d.jd + t);
    let c = (-rad(angle).sin() - rad(decl).sin() * rad(d.lat).sin()) / (rad(decl).cos() * rad(d.lat).cos());
    if !(-1.0..=1.0).contains(&c) { return f64::NAN; }
    let tt = deg(c.acos()) / 15.0;
    let n = noon(d, t);
    if before_noon { n - tt } else { n + tt }
}
fn asr_time(d: &Day, factor: f64, t: f64) -> f64 {
    let (decl, _) = sun(d.jd + t);
    let angle = -deg((1.0 / (factor + rad((d.lat - decl).abs()).tan())).atan());
    angle_time(d, angle, t, false)
}

/// Prayer times for a Gregorian date at (lat, lon), as UTC Unix times (0 where there is none).
/// asr_factor: 1 standard, 2 Hanafi.
pub fn prayer_times(y: i32, m: i32, dd: i32, lat: f64, lon: f64, method: usize, asr_factor: i32) -> [i64; PRAYER_TIMES] {
    let pm = &METHODS[if method < METHODS.len() { method } else { 0 }];
    let (y, m) = if m <= 2 { (y - 1, m + 12) } else { (y, m) };
    let a = (y as f64 / 100.0).floor();
    let b = 2.0 - a + (a / 4.0).floor();
    let jd = (365.25 * (y as f64 + 4716.0)).floor() + (30.6001 * (m as f64 + 1.0)).floor() + dd as f64 + b - 1524.5;
    let d = Day { jd: jd - lon / (15.0 * 24.0), lat };
    let mut t = [5.0, 6.0, 12.0, 13.0, 18.0, 18.0, 18.0, 0.0];
    for _ in 0..2 {
        let p: Vec<f64> = t.iter().map(|x| x / 24.0).collect();
        t[FAJR] = angle_time(&d, pm.fajr, p[FAJR], true);
        t[SUNRISE] = angle_time(&d, 0.833, p[SUNRISE], true);
        t[DHUHR] = noon(&d, p[DHUHR]);
        t[ASR] = asr_time(&d, if asr_factor > 1 { 2.0 } else { 1.0 }, p[ASR]);
        t[SUNSET] = angle_time(&d, 0.833, p[SUNSET], false);
        t[MAGHRIB] = if pm.maghrib > 0.0 { angle_time(&d, pm.maghrib, p[MAGHRIB], false) } else { t[SUNSET] };
        t[ISHA] = if pm.isha_minutes { t[MAGHRIB] + pm.isha / 60.0 } else { angle_time(&d, pm.isha, p[ISHA], false) };
    }
    // the middle-of-the-night rule where twilight does not end (high latitudes)
    let night = fix(t[SUNRISE] - t[SUNSET], 24.0);
    let half = night / 2.0;
    if t[FAJR].is_nan() || fix(t[SUNRISE] - t[FAJR], 24.0) > half { t[FAJR] = t[SUNRISE] - half; }
    if !pm.isha_minutes && (t[ISHA].is_nan() || fix(t[ISHA] - t[SUNSET], 24.0) > half) { t[ISHA] = t[SUNSET] + half; }
    if t[MAGHRIB].is_nan() || fix(t[MAGHRIB] - t[SUNSET], 24.0) > half { t[MAGHRIB] = t[SUNSET] + half / 8.0; }
    t[MIDNIGHT] = if pm.shia { t[SUNSET] + fix(t[FAJR] + 24.0 - t[SUNSET], 24.0) / 2.0 } else { t[SUNSET] + night / 2.0 };
    // hours are local mean solar time at the city; to UTC
    let (yy, mm) = if m > 12 { (y + 1, m - 12) } else { (y, m) };
    let days = civil_days(yy as i64, mm as i64, dd as i64);
    let mut out = [0i64; PRAYER_TIMES];
    for i in 0..PRAYER_TIMES {
        let h = t[i] - lon / 15.0;
        out[i] = if h.is_nan() { 0 } else { days * 86400 + (h * 3600.0).round() as i64 };
    }
    out
}

#[cfg(test)]
mod sun_tests {
    #[test]
    fn the_sun_is_high_at_noon_and_down_at_midnight() {
        // Tehran, 2026-06-21: about 12:00 local (08:30 UTC) and 00:00 local (20:30 UTC)
        let (noon, ha) = super::sun_position(1782030600, 35.69, 51.39);
        assert!(noon > 70.0 && ha.abs() < 15.0, "{noon} {ha}");
        let (night, _) = super::sun_position(1782073800, 35.69, 51.39);
        assert!(night < -20.0, "{night}");
    }
}
