//! Whole views for the interface, built from the engine: a month and a day.
use roozpod_core::*;
use serde::Serialize;

#[derive(Serialize)]
pub struct Chip { pub text: String, /** 0 event, 1 holiday, 2 reminder */ pub role: u8 }

#[derive(Serialize)]
pub struct Cell {
    pub day: i32,
    pub number: String,
    /// The Gregorian and lunar day of the month, in Persian digits.
    pub gregorian: String,
    pub hijri: String,
    pub column: usize,
    pub row: usize,
    pub today: bool,
    pub holiday: bool,
    pub reminder: bool,
    pub events: usize,
    /// The day's events, for the full window's cells.
    pub chips: Vec<Chip>,
}

#[derive(Serialize)]
pub struct Month {
    /// The Persian month (1..12) and year.
    pub month: i32,
    pub year: i32,
    pub title: String,
    /// The Gregorian and lunar months the Persian month spans: «نوامبر ـ دسامبر ۲۰۲۶».
    pub subtitle: String,
    pub first: i32,
    pub days: usize,
    pub rows: usize,
    pub cells: Vec<Cell>,
}

/// The day's event lines ("• …"), without the sky.
fn event_lines(summary: &str) -> Vec<&str> {
    let body = summary.split("\n# آسمان").next().unwrap_or("");
    body.lines().filter_map(|l| l.strip_prefix("• ")).collect()
}

fn span(e: &Engine, cal: usize, a: i32, b: i32) -> String {
    // "۷ آذر ۱۴۰۵" without the day: "آذر ۱۴۰۵"
    let month_of = |j: i32| { let s = e.date_label(cal, j, false); s.split_once(' ').map(|(_, r)| r.to_string()).unwrap_or(s) };
    let (x, y) = (from_day(cal, a), from_day(cal, b));
    let (first, last) = (month_of(a), month_of(b));
    if x.m == y.m && x.y == y.y { first }
    else if x.y == y.y { format!("{} ـ {}", first.rsplit_once(' ').map(|(m, _)| m).unwrap_or(&first), last) }
    else { format!("{} ـ {}", first, last) }
}

pub fn month(e: &Engine, day: i32, mask: u32, wide: bool) -> Month {
    let d = from_day(PERSIAN, day);
    let first = day - d.d + 1;
    let mut days = 0;
    while days < 31 && from_day(PERSIAN, first + days as i32).m == d.m { days += 1; }
    let offset = weekday(first);
    let now = today();
    let title = e.date_label(PERSIAN, first, false);
    let title = title.split_once(' ').map(|(_, r)| r.to_string()).unwrap_or(title);
    let last = first + days as i32 - 1;
    let subtitle = format!("{}  |  {}", span(e, GREGORIAN, first, last), span(e, HIJRI, first, last));
    let events_mask = mask & !FUN_ALL;
    let cells = (0..days).map(|n| {
        let j = first + n as i32;
        let pos = offset + n;
        let summary = e.summary(j, events_mask | NO_SKY);
        let lines = event_lines(&summary);
        let holiday = mask & 128 != 0 && day_holiday(j) != 0;
        let chips = if wide {
            // the holiday's own event is marked (not the day's first one)
            let holidays = if mask & 128 != 0 && day_holiday(j) == 1 && weekday(j) != 6 { roozpod_core::holiday_titles(j) } else { Vec::new() };
            lines.iter().map(|t| {
                let mut role = 0;
                if e.reminders.iter().any(|r| r.title == *t && r.matches(j)) { role = 2; }
                if role == 0 && holidays.iter().any(|h| t.starts_with(h)) { role = 1; }
                Chip { text: t.to_string(), role }
            }).collect()
        } else { Vec::new() };
        Cell {
            day: j,
            number: day_number(j),
            gregorian: persian_text(&from_day(GREGORIAN, j).d.to_string()),
            hijri: persian_text(&from_day(HIJRI, j).d.to_string()),
            column: pos % 7,
            row: pos / 7,
            today: j == now,
            holiday: holiday || weekday(j) == 6,
            reminder: e.reminder_on(j),
            events: lines.len(),
            chips,
        }
    }).collect();
    Month { month: d.m, year: d.y, title, subtitle, first, days, rows: (offset + days + 6) / 7, cells }
}

#[derive(Serialize)]
pub struct Item {
    pub text: String,
    /// For the moon phase line: the Moon's elongation from the Sun, 0..360.
    pub phase: Option<u16>,
    /// This event is why the day is an official holiday (a day can hold several events).
    pub holiday: bool,
}

#[derive(Serialize)]
pub struct Group { pub title: String, pub items: Vec<Item> }

#[derive(Serialize)]
pub struct Day {
    pub day: i32,
    pub weekday: String,
    pub date: String,
    /// The other calendars' dates: [label, date].
    pub dates: Vec<(String, String)>,
    /// «امروز», «فردا», «۳ روز دیگر», …
    pub relative: String,
    pub today: bool,
    pub holiday: bool,
    pub groups: Vec<Group>,
}

pub fn relative(delta: i32) -> String {
    persian_text(&match delta {
        0 => "امروز".into(),
        1 => "فردا".into(),
        -1 => "دیروز".into(),
        2 => "پس‌فردا".into(),
        -2 => "پریروز".into(),
        d if d > 0 => format!("{} روز دیگر", d),
        d => format!("{} روز پیش", -d),
    })
}

pub fn day(e: &Engine, j: i32, mask: u32) -> Day {
    let text = e.summary(j, mask & !FUN_ALL);
    let mut lines = text.lines();
    let weekday = lines.next().unwrap_or("").to_string();
    let mut dates = Vec::new();
    let mut groups: Vec<Group> = Vec::new();
    // the events that make the day a holiday, to mark them among the day's other events
    let holidays = if mask & 128 != 0 && day_holiday(j) != 0 { roozpod_core::holiday_titles(j) } else { Vec::new() };
    for line in lines {
        if let Some(t) = line.strip_prefix("# ") {
            groups.push(Group { title: t.to_string(), items: Vec::new() });
        } else if let Some(t) = line.strip_prefix("• ") {
            let (phase, t) = match t.strip_prefix('\x01') {
                Some(r) if r.len() >= 3 && r.is_char_boundary(3) => (r[..3].parse().ok(), &r[3..]),
                _ => (None, t),
            };
            if groups.is_empty() { groups.push(Group { title: String::new(), items: Vec::new() }); }
            let holiday = phase.is_none() && holidays.iter().any(|h| t.starts_with(h));
            groups.last_mut().unwrap().items.push(Item { text: t.to_string(), phase, holiday });
        } else if let Some((label, value)) = line.split_once("   ") {
            if label != CALNAMES[PERSIAN] { dates.push((label.to_string(), value.trim().to_string())); }
        }
    }
    let now = today();
    Day {
        day: j,
        weekday,
        date: e.date_label(PERSIAN, j, false),
        dates,
        relative: relative(j - now),
        today: j == now,
        holiday: mask & 128 != 0 && day_holiday(j) != 0 || roozpod_core::weekday(j) == 6,
        groups,
    }
}

// ---------- «پیش رو» ----------

#[derive(Serialize)]
pub struct Countdown { pub day: i32, pub name: String, pub left: String }

/// Nowruz, Yalda, the next official holiday and the reminders marked for it, nearest first.
/// The events a countdown can follow: a key, its name, and the words of its event line (with words it must not hold).
/// The first eight are the ones offered; the rest show only while picked (older choices).
pub const COUNTDOWN_EVENTS: [(&str, &str, &str, &str); 15] = [
    ("holiday", "تعطیلی بعدی", "", ""),
    ("yalda", "شب یلدا", "", ""),
    ("nowruz", "نوروز", "", ""),
    ("suri", "چهارشنبه‌سوری", "چهارشنبه‌سوری", ""),
    ("christmas", "کریسمس", "کریسمس (میلاد مسیح)", ""),
    ("valentine", "ولنتاین", "روز ولنتاین", ""),
    ("mother", "روز مادر", "روز زن و روز مادر", ""),
    ("father", "روز پدر", "روز پدر", "بهمنگان"),
    ("nature", "روز طبیعت", "روز طبیعت", ""),
    ("teacher", "روز معلم", "روز معلم", ""),
    ("student", "روز دانشجو", "روز دانشجو", ""),
    ("fitr", "عید فطر", "عید سعید فطر", "مناسبت"),
    ("ghorban", "عید قربان", "عید سعید قربان", ""),
    ("newyear", "سال نو میلادی", "شب سال نو میلادی", ""),
    ("ashura", "عاشورا", "عاشورای حسینی", ""),
];
pub const DEFAULT_COUNTDOWNS: [&str; 3] = ["nowruz", "yalda", "holiday"];

/// The countdowns picked in the settings, and the reminders marked for a countdown, nearest first.
pub fn countdowns(e: &Engine, _mask: u32, picked: &[String]) -> Vec<Countdown> {
    let now = today();
    let d = from_day(PERSIAN, now);
    let on = |k: &str| picked.iter().any(|p| p == k);
    let mut out: Vec<(i32, String)> = Vec::new();
    let next = |m: i32, dd: i32| { let j = to_day(PERSIAN, Date { y: d.y, m, d: dd }); if j < now { to_day(PERSIAN, Date { y: d.y + 1, m, d: dd }) } else { j } };
    if on("nowruz") { let j = next(1, 1); out.push((j, persian_text(&format!("نوروز {}", from_day(PERSIAN, j).y)))); }
    if on("yalda") { out.push((next(9, 30), "شب یلدا".into())); }
    if on("holiday") {
        if let Some(j) = (now + 1..now + 200).find(|&j| day_holiday(j) == 1 && weekday(j) != 6) {
            // the holiday's own name, not the day's first event
            let first = roozpod_core::holiday_titles(j).first().map(|t| format!(": {t}")).unwrap_or_default();
            out.push((j, format!("تعطیلی بعدی{first}")));
        }
    }
    // events found by the words of their line, in the next year, whatever the calendar shows
    let mut wanted: Vec<&(&str, &str, &str, &str)> = COUNTDOWN_EVENTS.iter().filter(|c| !c.2.is_empty() && on(c.0)).collect();
    let mut j = now;
    while !wanted.is_empty() && j < now + 390 {
        let s = e.summary(j, (ALL_OPTIONS & !FUN_ALL) | NO_SKY);
        let lines = event_lines(&s);
        wanted.retain(|c| {
            let hit = lines.iter().any(|l| l.contains(c.2) && (c.3.is_empty() || !l.contains(c.3)));
            if hit { out.push((j, c.1.to_string())); }
            !hit
        });
        j += 1;
    }
    let mut marked: Vec<(i32, String)> = e.reminders.iter().filter(|r| r.lead & REMINDER_COUNTDOWN != 0).filter_map(|r| {
        let j = (now..now + 370).find(|&j| r.matches(j))?;
        let a = from_day(PERSIAN, r.day).y;
        let years = if r.repeat == 2 && from_day(PERSIAN, j).y > a { from_day(PERSIAN, j).y - a } else { 0 };
        Some((j, if years > 0 { persian_text(&format!("{} ـ {} سال", r.title, years)) } else { r.title.clone() }))
    }).collect();
    marked.sort_by_key(|m| m.0);
    for m in marked { if !out.iter().any(|o| o.1.contains(&m.1)) { out.push(m); } }
    out.sort_by_key(|o| o.0);
    out.truncate(12);
    out.into_iter().map(|(day, name)| Countdown { day, name, left: match day - now { 0 => "امروز".into(), 1 => "فردا".into(), n => persian_text(&format!("{n} روز دیگر")) } }).collect()
}

#[derive(Serialize)]
pub struct Release { pub title: String, pub status: String, pub postponed: bool, pub reminder: bool }
#[derive(Serialize)]
pub struct Kind { pub label: &'static str, pub items: Vec<Release> }
#[derive(Serialize)]
pub struct UpDay { pub day: i32, pub head: String, pub relative: String, pub today: bool, pub kinds: Vec<Kind> }
#[derive(Serialize)]
pub struct Upcoming {
    pub title: String,
    pub start: i32,
    /// 0 no kind is on in the settings, 1 the filter's kinds are off, 2 the list is not here yet, 3 shown
    pub state: u8,
    pub days: Vec<UpDay>,
    pub countdowns: Vec<Countdown>,
}

/// "۴ تا ۱۰ دی ۱۴۰۵", or across two months "۲۸ آذر تا ۴ دی ۱۴۰۵".
pub fn range_title(e: &Engine, from: i32, to: i32) -> String {
    let (a, b) = (from_day(PERSIAN, from), from_day(PERSIAN, to));
    let last = e.date_label(PERSIAN, to, false);
    if a.m == b.m && a.y == b.y { return persian_text(&format!("{} تا {}", a.d, last)); }
    let first = e.date_label(PERSIAN, from, false);
    let first = if a.y == b.y { first.rsplit_once(' ').map(|(f, _)| f.to_string()).unwrap_or(first) } else { first };
    format!("{} تا {}", first, last)
}

pub fn entertainment_status(flags: i32) -> String {
    let mut s = Vec::new();
    if flags & FUN_FIRST_DAY != 0 { s.push("آغاز"); }
    if flags & FUN_LAST_DAY != 0 { s.push("روز پایانی"); }
    if flags & FUN_ESTIMATED != 0 { s.push("تاریخ تقریبی"); }
    if flags & FUN_POSTPONED != 0 { s.push("به تعویق افتاد"); }
    s.join(" ـ ")
}

pub fn upcoming(e: &Engine, start: i32, filter: usize, mask: u32, loaded: bool, picked: &[String]) -> Upcoming {
    let now = today();
    let to = start + 6;
    const FILTERS: [u32; 6] = [FUN_ALL, FUN_TECH | FUN_SHOWS | FUN_SPORTS, FUN_FILMS, FUN_SERIES, FUN_GAMES, FUN_MUSIC];
    let want = mask & FILTERS[filter.min(5)];
    let state = if mask & FUN_ALL == 0 { 0 } else if want == 0 { 1 } else if !loaded { 2 } else { 3 };
    let mut days: Vec<UpDay> = Vec::new();
    if state == 3 {
        for (j, cat, flags, title) in e.entertainment_upcoming(want, start, 600) {
            if j > to { break; }
            if days.last().map(|d| d.day) != Some(j) {
                let weekday_name = WEEK[weekday(j)];
                days.push(UpDay { day: j, head: format!("{}، {}", weekday_name, e.date_label(PERSIAN, j, false)), relative: relative(j - now), today: j == now, kinds: Vec::new() });
            }
            let day = days.last_mut().unwrap();
            // events (all three kinds), films, series, games, albums
            let group = cat.min(4);
            let label = FUN_LABELS[group];
            let reminder = e.reminders.iter().any(|r| r.day == j && r.title == title);
            let item = Release { title, status: entertainment_status(flags), postponed: flags & FUN_POSTPONED != 0, reminder };
            match day.kinds.iter_mut().find(|k| k.label == label) { Some(k) => k.items.push(item), None => day.kinds.push(Kind { label, items: vec![item] }) }
        }
        const ORDER: [usize; 5] = [4, 1, 2, 0, 3];
        for d in &mut days { d.kinds.sort_by_key(|k| ORDER.iter().position(|&o| FUN_LABELS[o] == k.label).unwrap_or(9)); }
    }
    Upcoming { title: range_title(e, start, to), start, state, days, countdowns: countdowns(e, mask, picked) }
}

// ---------- search ----------

#[derive(Serialize)]
pub struct Found { pub title: String, pub date: String, pub relative: String, pub day: i32, pub reminder: bool }

/// The engine's search, as rows: the title, its date line and how far it is.
pub fn search(e: &Engine, query: &str, mask: u32) -> (Vec<Found>, String) {
    let text = e.event_search(query, today(), mask);
    let mut rows = Vec::new();
    for line in text.lines() {
        let Some((date, title)) = line.split_once(" — ") else { continue };
        let (date, rel) = match date.rsplit_once(" ـ ") { Some((d, r)) => (d.to_string(), r.to_string()), None => (date.to_string(), String::new()) };
        // "۱۲ روز دیگر": how many days from today
        let delta: i32 = roozpod_core::tools::convert_digits(&rel, false).chars().filter(char::is_ascii_digit).collect::<String>().parse().unwrap_or(0);
        let day = today() + delta;
        rows.push(Found { reminder: e.reminders.iter().any(|r| r.matches(day) && r.title == title), title: title.to_string(), date, relative: if delta == 0 { "امروز".into() } else { rel }, day });
    }
    let message = if rows.is_empty() { text.trim().to_string() } else { String::new() };
    (rows, message)
}

/// The next official holidays and your reminders, for the search page before anything is typed.
pub fn soon(e: &Engine, mask: u32, count: usize) -> Vec<Found> {
    let now = today();
    let mut out = Vec::new();
    for j in now..now + 180 {
        if out.len() >= count { break; }
        let label = |title: &str, reminder: bool| Found {
            title: title.to_string(),
            date: format!("{}، {}", WEEK[weekday(j)], e.date_label(PERSIAN, j, false)),
            relative: relative(j - now), day: j, reminder,
        };
        // each reminder once, on the next day it comes
        for r in e.reminders.iter().filter(|r| r.matches(j)) { if !out.iter().any(|f: &Found| f.title == r.title) { out.push(label(&r.title, true)); } }
        if mask & 128 != 0 && day_holiday(j) == 1 && weekday(j) != 6 {
            if let Some(t) = roozpod_core::holiday_titles(j).first() { out.push(label(t, false)); }
        }
    }
    out.truncate(count);
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn every_holiday_of_the_month_is_marked() {
        let e = Engine::new();
        let j = to_day(PERSIAN, Date { y: 1405, m: 10, d: 5 });
        let m = month(&e, j, ALL_OPTIONS, true);
        let marked: Vec<String> = m.cells.iter().flat_map(|c| c.chips.iter().filter(|x| x.role == 1).map(|x| x.text.clone())).collect();
        assert!(marked.iter().any(|t| t.starts_with("ولادت حضرت امام علی")), "{marked:?}");
        assert!(marked.iter().any(|t| t.starts_with("مبعث")), "{marked:?}");
        // with the Shia events off, the holiday in that group still shows and is marked
        let m = month(&e, j, ALL_OPTIONS & !(1 << 9), true);
        assert!(m.cells.iter().any(|c| c.chips.iter().any(|x| x.role == 1 && x.text.starts_with("ولادت حضرت امام علی"))));
    }

    #[test]
    fn the_day_card_names_the_event_that_makes_the_holiday() {
        // 16 Dey 1405: the Mab'ath is the holiday, the other events of the day are not
        let e = Engine::new();
        let d = day(&e, to_day(PERSIAN, Date { y: 1405, m: 10, d: 16 }), ALL_OPTIONS);
        let items: Vec<&Item> = d.groups.iter().flat_map(|g| g.items.iter()).collect();
        let why: Vec<&str> = items.iter().filter(|i| i.holiday).map(|i| i.text.as_str()).collect();
        assert!(d.holiday);
        assert!(why.iter().any(|t| t.starts_with("مبعث")), "{why:?}");
        assert!(items.iter().any(|i| !i.holiday && i.phase.is_none()), "the other events stay unmarked");
    }
}

#[cfg(test)]
mod bench {
    use super::*;
    #[test]
    #[ignore]
    fn timings() {
        let e = Engine::new();
        let t = std::time::Instant::now();
        let picked: Vec<String> = COUNTDOWN_EVENTS.iter().map(|c| c.0.to_string()).collect();
        for _ in 0..5 { let _ = countdowns(&e, ALL_OPTIONS, &picked); }
        println!("countdowns: {:?}", t.elapsed() / 5);
        let t = std::time::Instant::now();
        for _ in 0..5 { let _ = month(&e, today(), ALL_OPTIONS, true); }
        println!("month: {:?}", t.elapsed() / 5);
        let t = std::time::Instant::now();
        for _ in 0..5 { let _ = day(&e, today(), ALL_OPTIONS); }
        println!("day: {:?}", t.elapsed() / 5);
        let t = std::time::Instant::now();
        let _ = e.event_search("روز", today(), ALL_OPTIONS);
        println!("search: {:?}", t.elapsed());
    }
}
