//! The data for the macOS widget gallery's widgets (mac/widgets): written as widget.json into the
//! widget extension's own folder, ~/Library/Containers/io.github.da3m0nz.RoozPod.Widgets/Data,
//! because an extension signed ad hoc has no shared App Group. The folder exists once a widget has
//! run; until then there is nothing to write, and the widgets work out the Persian date themselves.
//! The same file RoozPod 1 wrote (widget_json in src/planner.h).
use crate::State;
use roozpod_core::*;
use serde_json::{json, Value};
use tauri::{AppHandle, Manager};

/// Each theme's accent and red, light and dark (as in app.js); «فصل» lets the widget choose.
const COLORS: [Option<([&str; 2], [&str; 2])>; 8] = [
    None,
    Some((["#A4161A", "#F0625C"], ["#A4161A", "#F0625C"])),
    Some((["#1F4E8C", "#4FC7C0"], ["#B04028", "#F08A78"])),
    Some((["#7A5600", "#E0A23B"], ["#B04028", "#F08A78"])),
    Some((["#2F6B40", "#7CC48F"], ["#B04028", "#EF8070"])),
    Some((["#4E4B42", "#CFC7A6"], ["#9C3A26", "#E08A6E"])),
    Some((["#A82A63", "#FF6FA8"], ["#A83A22", "#FF8A78"])),
    Some((["#0037B3", "#FFD400"], ["#B00000", "#FF7A7A"])),
];

/// The moment day j starts here (local midnight), in seconds.
fn day_start(j: i32) -> i64 {
    use chrono::{Local, NaiveDate, TimeZone};
    let g = from_day(GREGORIAN, j);
    NaiveDate::from_ymd_opt(g.y, g.m as u32, g.d as u32).and_then(|d| d.and_hms_opt(0, 0, 0))
        .and_then(|t| Local.from_local_datetime(&t).earliest()).map_or(0, |t| t.timestamp())
}

fn model(state: &State) -> Value {
    let (mask, theme, city) = { let s = state.settings.lock().unwrap(); (s.mask, s.theme as usize, CITIES[s.city.min(CITIES.len() - 1)].fa) };
    let e = state.engine.lock().unwrap();
    let now = today();
    let holiday = |j: i32| (mask & 128 != 0 && day_holiday(j) == 1) || weekday(j) == 6;
    let days: Vec<Value> = (0..3).map(|k| {
        let j = now + k;
        let summary = e.summary(j, mask & !FUN_ALL);
        let weekday = summary.lines().next().unwrap_or("").to_string();
        let body = summary.split("\n# آسمان").next().unwrap_or("");
        let events: Vec<&str> = body.lines().filter_map(|l| l.strip_prefix("• ")).take(6).collect();
        let date = e.date_label(PERSIAN, j, false);
        let month = date.split_once(' ').map_or(date.clone(), |(_, m)| m.to_string());
        let weather = crate::weather::widget_weather(state, j).map(|(temp, words, code, day)| json!({ "temp": temp, "words": words, "code": code, "day": day as i32 }));
        json!({
            "start": day_start(j), "weekday": weekday, "day": day_number(j), "date": date, "month": month,
            "greg": e.date_label(GREGORIAN, j, false), "hijri": e.date_label(HIJRI, j, false),
            "holiday": holiday(j) as i32, "events": events,
            "prayers": crate::weather::prayer_moments(state, j).into_iter().map(|(name, time, at)| json!({ "name": name, "time": time, "at": at })).collect::<Vec<_>>(),
            "weather": weather,
        })
    }).collect();
    let months: Vec<Value> = (0..2).filter_map(|m| {
        let t = from_day(PERSIAN, now);
        let (mut y, mut mo) = (t.y, t.m + m);
        if mo > 12 { mo = 1; y += 1; }
        let first = to_day(PERSIAN, Date { y, m: mo, d: 1 });
        if first == 0 { return None; }
        let mut last = first;
        while from_day(PERSIAN, last + 1).m == mo { last += 1; }
        let title = e.date_label(PERSIAN, first, false);
        Some(json!({
            "title": title.split_once(' ').map_or(title.clone(), |(_, r)| r.to_string()),
            "offset": weekday(first), "start": day_start(first),
            "days": (first..=last).map(|j| json!({ "n": day_number(j), "h": holiday(j) as i32, "r": e.reminder_on(j) as i32 })).collect::<Vec<_>>(),
        }))
    }).collect();
    let mut v = json!({ "v": 1, "city": city, "days": days, "months": months });
    if let Some((accent, red)) = COLORS.get(theme).copied().flatten() { v["accent"] = json!(accent); v["red"] = json!(red); }
    v
}

/// Writes the widgets' data when it has changed (called every 20 seconds and after changes).
pub fn write(app: &AppHandle) {
    // ROOZPOD_WIDGET_TEST: write it on other systems too, for checking the file
    if !cfg!(target_os = "macos") && std::env::var_os("ROOZPOD_WIDGET_TEST").is_none() { return; }
    static WRITTEN: std::sync::Mutex<String> = std::sync::Mutex::new(String::new());
    let Some(home) = std::env::var_os("HOME") else { return };
    let dir = std::path::Path::new(&home).join("Library/Containers/io.github.da3m0nz.RoozPod.Widgets/Data");
    if !dir.is_dir() { return; }
    let text = model(&app.state::<State>()).to_string();
    let mut last = WRITTEN.lock().unwrap();
    if *last == text { return; }
    let tmp = dir.join("widget.json.tmp");
    if std::fs::write(&tmp, &text).is_ok() && std::fs::rename(&tmp, dir.join("widget.json")).is_ok() { *last = text; }
}
