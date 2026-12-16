//! A small iCalendar (.ics) reader for subscribed calendars (Google Calendar, Outlook, iCloud):
//! the events between two moments, with repeating events expanded (RRULE, EXDATE and moved
//! occurrences), cancelled ones left out, and times in their own time zone.
use chrono::{DateTime, Local, NaiveDate, NaiveDateTime, TimeZone, Utc};
use rrule::{RRule, RRuleSet, Tz, Unvalidated};
use std::collections::HashMap;

#[derive(Clone, Debug, PartialEq)]
pub struct Event {
    /// Unix seconds.
    pub start: i64,
    pub end: i64,
    pub all_day: bool,
    pub title: String,
}

/// One property: its name, parameters and value, from an unfolded line.
struct Prop<'a> { name: String, params: Vec<(String, &'a str)>, value: &'a str }

fn prop(line: &str) -> Option<Prop<'_>> {
    // the value starts after the first colon that is not inside a quoted parameter
    let mut quoted = false;
    let colon = line.char_indices().find(|&(_, c)| { if c == '"' { quoted = !quoted; } c == ':' && !quoted })?.0;
    let (head, value) = (&line[..colon], &line[colon + 1..]);
    let mut parts = head.split(';');
    let name = parts.next()?.to_ascii_uppercase();
    let params = parts.filter_map(|p| p.split_once('=').map(|(k, v)| (k.to_ascii_uppercase(), v.trim_matches('"')))).collect();
    Some(Prop { name, params, value })
}

fn param<'a>(p: &Prop<'a>, key: &str) -> Option<&'a str> { p.params.iter().find(|(k, _)| k == key).map(|(_, v)| *v) }

fn unescape(s: &str) -> String {
    let mut out = String::new();
    let mut it = s.chars();
    while let Some(c) = it.next() {
        if c == '\\' { match it.next() { Some('n') | Some('N') => out.push(' '), Some(o) => out.push(o), None => {} } } else { out.push(c); }
    }
    out.chars().map(|c| if c.is_control() { ' ' } else { c }).collect::<String>().trim().chars().take(220).collect()
}

/// A time zone by name: IANA names, and the Windows names Outlook uses for a few common zones.
fn zone(name: &str) -> Tz {
    let name = name.trim_start_matches('/');
    if let Ok(z) = name.parse::<chrono_tz::Tz>() { return Tz::Tz(z); }
    let iana = match name {
        "Iran Standard Time" => "Asia/Tehran",
        "W. Europe Standard Time" => "Europe/Berlin",
        "GMT Standard Time" => "Europe/London",
        "Romance Standard Time" => "Europe/Paris",
        "Pacific Standard Time" => "America/Los_Angeles",
        "Eastern Standard Time" => "America/New_York",
        "Central Standard Time" => "America/Chicago",
        "Arabian Standard Time" => "Asia/Dubai",
        "Turkey Standard Time" => "Europe/Istanbul",
        "UTC" | "Coordinated Universal Time" => "UTC",
        _ => "",
    };
    iana.parse::<chrono_tz::Tz>().map(Tz::Tz).unwrap_or(Tz::LOCAL)
}

/// A DTSTART/DTEND-like value: the moment, and whether it is a whole day.
fn when(p: &Prop) -> Option<(DateTime<Tz>, bool)> {
    let v = p.value.trim();
    if v.len() == 8 || param(p, "VALUE") == Some("DATE") {
        let d = NaiveDate::parse_from_str(&v[..8.min(v.len())], "%Y%m%d").ok()?;
        let t = Tz::LOCAL.from_local_datetime(&d.and_hms_opt(0, 0, 0)?).earliest()?;
        return Some((t, true));
    }
    if let Some(u) = v.strip_suffix('Z') {
        let n = NaiveDateTime::parse_from_str(u, "%Y%m%dT%H%M%S").ok()?;
        return Some((Utc.from_utc_datetime(&n).with_timezone(&Tz::UTC), false));
    }
    let n = NaiveDateTime::parse_from_str(v, "%Y%m%dT%H%M%S").ok()?;
    let z = param(p, "TZID").map(zone).unwrap_or(Tz::LOCAL);
    Some((z.from_local_datetime(&n).earliest()?, false))
}

/// "PT1H30M", "P1D": seconds.
fn duration(v: &str) -> Option<i64> {
    let (neg, v) = match v.strip_prefix('-') { Some(r) => (true, r), None => (false, v.strip_prefix('+').unwrap_or(v)) };
    let v = v.strip_prefix('P')?;
    let (mut total, mut num, mut in_time) = (0i64, 0i64, false);
    for c in v.chars() {
        match c {
            'T' => in_time = true,
            '0'..='9' => num = num * 10 + c.to_digit(10)? as i64,
            'W' => { total += num * 604800; num = 0; }
            'D' => { total += num * 86400; num = 0; }
            'H' if in_time => { total += num * 3600; num = 0; }
            'M' if in_time => { total += num * 60; num = 0; }
            'S' if in_time => { total += num; num = 0; }
            _ => return None,
        }
    }
    Some(if neg { -total } else { total })
}

#[derive(Default)]
struct Raw { uid: String, title: String, start: Option<(DateTime<Tz>, bool)>, end: Option<DateTime<Tz>>, dur: Option<i64>,
    rrule: Option<String>, exdates: Vec<DateTime<Tz>>, recurrence: Option<DateTime<Tz>>, cancelled: bool }

/// The events of `ics` that overlap [from, until), sorted by start.
pub fn events(ics: &str, from: i64, until: i64) -> Option<Vec<Event>> {
    // unfold: a line that starts with a space or tab continues the one before
    let mut lines: Vec<String> = Vec::new();
    for l in ics.split('\n') {
        let l = l.strip_suffix('\r').unwrap_or(l);
        if (l.starts_with(' ') || l.starts_with('\t')) && !lines.is_empty() { lines.last_mut().unwrap().push_str(&l[1..]); } else { lines.push(l.to_string()); }
    }
    if !lines.iter().any(|l| l.trim().eq_ignore_ascii_case("BEGIN:VCALENDAR")) { return None; }
    let mut raws = Vec::new();
    let mut cur: Option<Raw> = None;
    let mut depth = 0;   // components inside an event (VALARM)
    for l in &lines {
        let Some(p) = prop(l) else { continue };
        match (p.name.as_str(), p.value.trim().to_ascii_uppercase().as_str()) {
            ("BEGIN", "VEVENT") => { cur = Some(Raw::default()); depth = 0; continue; }
            ("END", "VEVENT") => { if let Some(r) = cur.take() { raws.push(r); } continue; }
            ("BEGIN", _) if cur.is_some() => { depth += 1; continue; }
            ("END", _) if cur.is_some() => { depth -= 1; continue; }
            _ => {}
        }
        let Some(r) = cur.as_mut() else { continue };
        if depth > 0 { continue; }
        match p.name.as_str() {
            "UID" => r.uid = p.value.to_string(),
            "SUMMARY" => r.title = unescape(p.value),
            "DTSTART" => r.start = when(&p),
            "DTEND" => r.end = when(&p).map(|w| w.0),
            "DURATION" => r.dur = duration(p.value.trim()),
            "RRULE" => r.rrule = Some(p.value.trim().to_string()),
            "EXDATE" => for v in p.value.split(',') {
                if let Some((t, _)) = when(&Prop { name: String::new(), params: p.params.clone(), value: v }) { r.exdates.push(t); }
            },
            "RECURRENCE-ID" => r.recurrence = when(&p).map(|w| w.0),
            "STATUS" => r.cancelled = p.value.trim().eq_ignore_ascii_case("CANCELLED"),
            _ => {}
        }
    }
    // occurrences moved or cancelled one by one: uid → their original starts
    let mut moved: HashMap<String, Vec<i64>> = HashMap::new();
    for r in raws.iter().filter(|r| r.recurrence.is_some()) { moved.entry(r.uid.clone()).or_default().push(r.recurrence.unwrap().timestamp()); }
    let mut out = Vec::new();
    for r in &raws {
        let Some((start, all_day)) = r.start else { continue };
        let length = match (r.end, r.dur) {
            (Some(e), _) => (e.timestamp() - start.timestamp()).max(0),
            (None, Some(d)) => d.max(0),
            (None, None) => if all_day { 86400 } else { 0 },
        };
        let title = if r.title.is_empty() { "رویداد شخصی".to_string() } else { r.title.clone() };
        let mut add = |s: i64| {
            let e = s + length;
            if r.cancelled || s >= until || (if e > s { e <= from } else { s < from }) { return; }
            out.push(Event { start: s, end: e, all_day, title: title.clone() });
        };
        match (&r.rrule, r.recurrence) {
            (Some(rule), None) => {
                let skip = moved.get(&r.uid);
                let lo = Utc.timestamp_opt(from - length.max(1), 0).single()?.with_timezone(&Tz::UTC);
                let hi = Utc.timestamp_opt(until, 0).single()?.with_timezone(&Tz::UTC);
                let set = rule.parse::<RRule<Unvalidated>>().ok().and_then(|u| u.validate(start).ok())
                    .map(|v| r.exdates.iter().fold(RRuleSet::new(start).rrule(v), |s, x| s.exdate(*x)).after(lo).before(hi).all(400).dates);
                match set {
                    Some(dates) => for d in dates { let s = d.timestamp(); if !skip.is_some_and(|m| m.contains(&s)) { add(s); } },
                    None => add(start.timestamp()),
                }
            }
            _ => add(start.timestamp()),
        }
    }
    out.sort_by(|a, b| (a.start, &a.title).cmp(&(b.start, &b.title)));
    out.dedup();
    Some(out)
}

/// Local midnight at the start of a Julian Day Number.
pub fn local_midnight(j: i32) -> i64 {
    let g = roozpod_core::from_day(roozpod_core::GREGORIAN, j);
    NaiveDate::from_ymd_opt(g.y, g.m as u32, g.d as u32).and_then(|d| d.and_hms_opt(0, 0, 0))
        .and_then(|n| Local.from_local_datetime(&n).earliest()).map(|t| t.timestamp()).unwrap_or(0)
}

#[cfg(test)]
mod tests {
    use super::*;
    fn at(s: &str) -> i64 { DateTime::parse_from_rfc3339(s).unwrap().timestamp() }
    #[test]
    fn reads_events() {
        let ics = "BEGIN:VCALENDAR\r\nBEGIN:VEVENT\r\nUID:a\r\nSUMMARY:جلسهٔ تیم\\, هفتگی\r\nDTSTART;TZID=Asia/Tehran:20261216T093000\r\nDTEND;TZID=Asia/Tehran:20261216T103000\r\n\
RRULE:FREQ=WEEKLY;COUNT=4\r\nEXDATE;TZID=Asia/Tehran:20261223T093000\r\nBEGIN:VALARM\r\nSUMMARY:x\r\nEND:VALARM\r\nEND:VEVENT\r\n\
BEGIN:VEVENT\r\nUID:a\r\nRECURRENCE-ID;TZID=Asia/Tehran:20261230T093000\r\nSUMMARY:جلسهٔ تیم (جابه‌جا)\r\nDTSTART;TZID=Asia/Tehran:20261230T140000\r\nDURATION:PT30M\r\nEND:VEVENT\r\n\
BEGIN:VEVENT\r\nUID:b\r\nSUMMARY:سفر\r\nDTSTART;VALUE=DATE:20261218\r\nDTEND;VALUE=DATE:20261220\r\nEND:VEVENT\r\n\
BEGIN:VEVENT\r\nUID:c\r\nSUMMARY:لغو شد\r\nSTATUS:CANCELLED\r\nDTSTART:20261217T080000Z\r\nEND:VEVENT\r\nEND:VCALENDAR\r\n";
        let e = events(ics, at("2026-12-15T00:00:00+03:30"), at("2027-01-10T00:00:00+03:30")).unwrap();
        let starts: Vec<(i64, &str)> = e.iter().filter(|x| !x.all_day).map(|x| (x.start, x.title.as_str())).collect();
        assert_eq!(starts, vec![
            (at("2026-12-16T09:30:00+03:30"), "جلسهٔ تیم, هفتگی"),
            (at("2026-12-30T14:00:00+03:30"), "جلسهٔ تیم (جابه‌جا)"),
            (at("2027-01-06T09:30:00+03:30"), "جلسهٔ تیم, هفتگی"),
        ]);
        assert!(e.iter().any(|x| x.all_day && x.title == "سفر" && x.end - x.start == 2 * 86400));
        assert!(!e.iter().any(|x| x.title == "لغو شد"));
        assert!(events("not a calendar", 0, 1).is_none());
        assert_eq!(duration("P1DT2H"), Some(93600));
    }
}
