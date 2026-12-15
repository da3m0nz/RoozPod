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
    let subtitle = format!("{}  ·  {}", span(e, GREGORIAN, first, last), span(e, HIJRI, first, last));
    let events_mask = mask & !FUN_ALL;
    let cells = (0..days).map(|n| {
        let j = first + n as i32;
        let pos = offset + n;
        let summary = e.summary(j, events_mask | NO_SKY);
        let lines = event_lines(&summary);
        let holiday = mask & 128 != 0 && day_holiday(j) != 0;
        let chips = if wide {
            let mut shown = 0;
            lines.iter().map(|t| {
                let mut role = 0;
                if e.reminders.iter().any(|r| r.title == *t && r.matches(j)) { role = 2; }
                if role == 0 && mask & 128 != 0 && day_holiday(j) == 1 && weekday(j) != 6 && shown == 0 { role = 1; }
                shown += 1;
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
    for line in lines {
        if let Some(t) = line.strip_prefix("# ") {
            groups.push(Group { title: t.to_string(), items: Vec::new() });
        } else if let Some(t) = line.strip_prefix("• ") {
            let (phase, t) = match t.strip_prefix('\x01') {
                Some(r) if r.len() >= 3 && r.is_char_boundary(3) => (r[..3].parse().ok(), &r[3..]),
                _ => (None, t),
            };
            if groups.is_empty() { groups.push(Group { title: String::new(), items: Vec::new() }); }
            groups.last_mut().unwrap().items.push(Item { text: t.to_string(), phase });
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
