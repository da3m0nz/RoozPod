//! RoozPod's calendar engine (a line-for-line port of src/core.cpp; tests/golden checks that both agree).
//!
//! Days are Julian Day Numbers (`j`). Calendars: Solar Hijri (official Iranian tables), Gregorian,
//! and lunar Hijri (Iranian month starts, then tabular months).

pub mod sky;
mod tables;
pub mod geo;
mod places;
pub mod banks;
pub mod tools;
pub use places::CITIES;
use chrono::{Datelike, Local, LocalResult, NaiveDate, TimeZone, Timelike};
use tables::{EVENTS, LUNAR, SOLAR};

pub const PERSIAN: usize = 0;
pub const GREGORIAN: usize = 1;
pub const HIJRI: usize = 2;

/// The limit of a text block, as in the C engine (bytes, including its terminator).
pub const RP_TEXT: usize = 16384;
pub const ALL_OPTIONS: u32 = 2047;
pub const DARI: u32 = 2048;
pub const ENGLISH_MONTH: u32 = 4096;
pub const NO_SKY: u32 = 8192;
pub const FUN_GAMES: u32 = 1 << 14;
pub const FUN_FILMS: u32 = 1 << 15;
pub const FUN_SERIES: u32 = 1 << 16;
pub const FUN_MUSIC: u32 = 1 << 17;
pub const FUN_TECH: u32 = 1 << 18;
pub const FUN_SHOWS: u32 = 1 << 19;
pub const FUN_SPORTS: u32 = 1 << 20;
pub const FUN_ALL: u32 = 127 << 14;
pub const FUN_KINDS: usize = 7;
pub const PREF_MASK: u32 = (1 << 21) - 1;
pub const FUN_POSTPONED: i32 = 1;
pub const FUN_ESTIMATED: i32 = 2;
pub const FUN_FIRST_DAY: i32 = 4;
pub const FUN_LAST_DAY: i32 = 8;
pub const REMINDER_COUNTDOWN: i32 = 4;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Date { pub y: i32, pub m: i32, pub d: i32 }

#[derive(Clone, Copy, Debug)]
pub struct Event {
    pub cal: usize, pub group: usize, pub rule: i32, pub y: i32, pub m: i32, pub d: i32,
    pub nth: i32, pub weekday: i32, pub offset: i32, pub holiday: i32, pub primary: i32, pub title: &'static str,
}

/// A reminder. `repeat`: 0 once, 1 every month, 2 every year, 3 every day, 4 every week.
/// `lead`: the early alert in its low two bits (0 none, 1 an hour, 2 a day); REMINDER_COUNTDOWN marks «شمارش معکوس».
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Reminder { pub day: i32, pub repeat: i32, pub minute: i32, pub last: i32, pub title: String, pub lead: i32, pub lead_last: i32 }
impl Reminder {
    pub fn lead_kind(&self) -> i32 { let l = self.lead & 3; if self.lead >= 0 && l <= 2 { l } else { 0 } }
    /// Whether the reminder falls on day `j`.
    pub fn matches(&self, j: i32) -> bool {
        if self.title.is_empty() || j < self.day { return false; }
        match self.repeat {
            0 => j == self.day,
            3 => true,
            4 => (j - self.day) % 7 == 0,
            _ => { let (a, b) = (from_day(PERSIAN, self.day), from_day(PERSIAN, j)); a.d == b.d && (self.repeat == 1 || a.m == b.m) }
        }
    }
}

#[derive(Clone, Debug)]
pub struct Release { pub day: i32, pub cat: usize, pub postponed: i32, pub title: String, pub detail: String }

pub const GROUP_NAMES: [&str; 6] = ["رویدادهای شخصی","رویدادهای تقویم رسمی ایران","رویدادهای ایران باستان","رویدادهای بین‌المللی","رویدادهای شیعی","اصناف و مشاغل"];
const GROUP_BITS: [u32; 6] = [8, 4, 5, 6, 9, 10];
pub const CALNAMES: [&str; 3] = ["شمسی", "میلادی", "قمری"];
const DARI_MONTHS: [&str; 12] = ["حمل","ثور","جوزا","سرطان","اسد","سنبله","میزان","عقرب","قوس","جدی","دلو","حوت"];
/// The Gregorian months as spelled from English (جولای، آگوست), instead of from French (ژوئیه، اوت).
pub const ENGLISH: [&str; 12] = ["ژانویه","فوریه","مارس","آوریل","می","ژوئن","جولای","آگوست","سپتامبر","اکتبر","نوامبر","دسامبر"];
pub const MONTHS: [[&str; 12]; 3] = [
    ["فروردین","اردیبهشت","خرداد","تیر","مرداد","شهریور","مهر","آبان","آذر","دی","بهمن","اسفند"],
    ["ژانویه","فوریه","مارس","آوریل","مه","ژوئن","ژوئیه","اوت","سپتامبر","اکتبر","نوامبر","دسامبر"],
    ["محرم","صفر","ربیع‌الاول","ربیع‌الثانی","جمادی‌الاول","جمادی‌الثانی","رجب","شعبان","رمضان","شوال","ذی‌القعده","ذی‌الحجه"]];
pub const WEEK: [&str; 7] = ["شنبه","یکشنبه","دوشنبه","سه‌شنبه","چهارشنبه","پنجشنبه","جمعه"];
pub const FUN_LABELS: [&str; FUN_KINDS] = ["بازی‌های ویدیویی","فیلم‌های سینمایی","سریال‌ها","آلبوم‌های موسیقی","رویدادهای دنیای سرگرمی","رویدادهای دنیای سرگرمی","رویدادهای دنیای سرگرمی"];
pub const FUN_NAMES: [&str; FUN_KINDS] = ["بازی‌های ویدیویی","فیلم‌های سینمایی","سریال‌ها","آلبوم‌های موسیقی","رویدادهای فناوری و بازی","جشنواره‌ها و مراسم","رویدادهای ورزشی"];

// ---------- dates ----------

fn greg(t: Date) -> i32 {
    let a = (14 - t.m) / 12; let y = t.y + 4800 - a; let m = t.m + 12 * a - 3;
    t.d + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045
}
fn boundary(cal: usize, y: i32, m: i32) -> i32 {
    let index = (y - if cal == PERSIAN { 1304 } else { 1264 }) * 12 + m - 1;
    let table: &[i32] = if cal == PERSIAN { &SOLAR } else { &LUNAR };
    let n = table.len() as i32;
    if index >= 0 && index < n { return table[index as usize]; }
    if cal != HIJRI || index < 0 { return 0; }
    // Continue from the last Iranian month boundary with tabular month lengths.
    let mut result = table[(n - 1) as usize];
    for i in (n - 1)..index {
        let (year, month) = (1264 + i / 12, i % 12 + 1);
        result += 29 + (month % 2 != 0 || (month == 12 && (11 * year + 14) % 30 < 11)) as i32;
    }
    result
}
/// The date of day `j` in a calendar; y is 0 outside the supported range.
/// A day number as a date in a calendar. The Persian and lunar ones are slow to work out and the same few
/// days are asked for again and again (every event is checked against the day), so the last answers are kept.
pub fn from_day(cal: usize, j: i32) -> Date {
    if cal == GREGORIAN { return from_day_uncached(cal, j); }
    thread_local! {
        static LAST: std::cell::Cell<([(usize, i32, Date); 8], usize)> = const { std::cell::Cell::new(([(usize::MAX, 0, Date { y: 0, m: 0, d: 0 }); 8], 0)) };
    }
    LAST.with(|c| {
        let (mut list, mut next) = c.get();
        if let Some(&(_, _, d)) = list.iter().find(|x| x.0 == cal && x.1 == j) { return d; }
        let d = from_day_uncached(cal, j);
        list[next] = (cal, j, d);
        next = (next + 1) % 8;
        c.set((list, next));
        d
    })
}

fn from_day_uncached(cal: usize, j: i32) -> Date {
    if cal == GREGORIAN {
        let a = j + 32044; let b = (4 * a + 3) / 146097; let c = a - (146097 * b) / 4;
        let d = (4 * c + 3) / 1461; let e = c - (1461 * d) / 4; let m = (5 * e + 2) / 153;
        return Date { y: 100 * b + d - 4800 + m / 10, m: m + 3 - 12 * (m / 10), d: e - (153 * m + 2) / 5 + 1 };
    }
    if j < SOLAR[0] || j >= SOLAR[SOLAR.len() - 1] { return Date::default(); }
    let (mut low, mut high) = (0, if cal == PERSIAN { SOLAR.len() as i32 - 1 } else { 12 * (1600 - 1264) });
    let origin = if cal == PERSIAN { 1304 } else { 1264 };
    while high - low > 1 {
        let mid = (low + high) / 2;
        if boundary(cal, origin + mid / 12, mid % 12 + 1) <= j { low = mid } else { high = mid }
    }
    let (y, m) = (origin + low / 12, low % 12 + 1);
    Date { y, m, d: j - boundary(cal, y, m) + 1 }
}
/// The day of a date, or 0 if it is not a real date in the supported range.
pub fn to_day(cal: usize, t: Date) -> i32 {
    if cal > 2 || t.y < 1 || t.y > 2200 || t.m < 1 || t.m > 12 || t.d < 1 || t.d > 31 { return 0; }
    let j = if cal == GREGORIAN { greg(t) } else { boundary(cal, t.y, t.m) + t.d - 1 };
    if j < SOLAR[0] || j >= SOLAR[SOLAR.len() - 1] { return 0; }
    if from_day(cal, j) == t { j } else { 0 }
}
/// Today, in the device's time zone.
pub fn today() -> i32 { let n = Local::now(); greg(Date { y: n.year(), m: n.month() as i32, d: n.day() as i32 }) }
pub fn weekday(j: i32) -> usize { ((j + 2) % 7) as usize }   // 0 Saturday … 6 Friday

/// Latin digits to Persian ones.
pub fn persian_text(s: &str) -> String {
    s.chars().map(|c| if c.is_ascii_digit() { char::from_u32(0x6f0 + c as u32 - '0' as u32).unwrap() } else { c }).collect()
}
pub fn day_number(j: i32) -> String { persian_text(&from_day(PERSIAN, j).d.to_string()) }

/// Appends with the C engine's limit, never splitting a character.
fn append(out: &mut String, s: &str) {
    let room = (RP_TEXT - 1).saturating_sub(out.len());
    if s.len() <= room { out.push_str(s); return; }
    let mut take = room; while take > 0 && !s.is_char_boundary(take) { take -= 1; }
    out.push_str(&s[..take]);
}

fn matches(e: &Event, j: i32) -> bool {
    let base = j - e.offset;
    let d = from_day(e.cal, base);
    if d.y == 0 { return false; }
    if e.rule == 5 { return base == greg(Date { y: d.y, m: e.m, d: e.d }) + e.nth - 1; }
    if e.rule == 6 {   // Western Easter (anonymous Gregorian computus)
        let g = from_day(GREGORIAN, base); let y = g.y;
        let (a, b, c) = (y % 19, y / 100, y % 100);
        let (dd, ee, f) = (b / 4, b % 4, (b + 8) / 25); let gg = (b - f + 1) / 3;
        let h = (19 * a + b - dd - gg + 15) % 30; let (i, k) = (c / 4, c % 4);
        let l = (32 + 2 * ee + 2 * i - h - k) % 7; let m = (a + 11 * h + 22 * l) / 451;
        return base == greg(Date { y, m: (h + l - 7 * m + 114) / 31, d: (h + l - 7 * m + 114) % 31 + 1 });
    }
    if d.m != e.m { return false; }
    let wd = (base + 2) % 7;
    match e.rule {
        0 => d.d == e.d,
        1 => d.y == e.y && d.d == e.d,
        2 => from_day(e.cal, base + 1).m != d.m,
        3 => wd == e.weekday && (d.d - 1) / 7 + 1 == e.nth,
        _ => wd == e.weekday && from_day(e.cal, base + 7).m != d.m,
    }
}

/// The events that make a day a holiday (not the other events of that day).
pub fn holiday_titles(j: i32) -> Vec<&'static str> {
    EVENTS.iter().filter(|e| e.holiday != 0 && matches(e, j)).map(|e| e.title).collect()
}

/// 0 a working day, 1 an official holiday (or Friday), 2 a lunar holiday that is only predicted.
pub fn day_holiday(j: i32) -> i32 {
    let mut holiday = (weekday(j) == 6) as i32;
    for e in EVENTS.iter() {
        if e.holiday != 0 && matches(e, j) {
            if e.cal == HIJRI && j >= boundary(PERSIAN, 1406, 1) { if holiday == 0 { holiday = 2 } } else { holiday = 1 }
        }
    }
    holiday
}

fn entertainment_status(flags: i32) -> String {
    format!("{}{}{}{}", if flags & FUN_FIRST_DAY != 0 { " ـ آغاز" } else { "" }, if flags & FUN_LAST_DAY != 0 { " ـ روز پایانی" } else { "" },
        if flags & FUN_ESTIMATED != 0 { " ـ تاریخ تقریبی" } else { "" }, if flags & FUN_POSTPONED != 0 { " ـ به تعویق افتاد" } else { "" })
}
/// film "Title"; series "Title | S05"; game "Title | PS5 - PC"; album "Artist - Album"; event "Title | Place".
fn release_title(r: &Release) -> String {
    if r.detail.is_empty() || r.cat == 1 { r.title.clone() }
    else if r.cat == 3 { format!("{} - {}", r.detail, r.title) }
    else { format!("{} | {}", r.title, r.detail) }
}
/// Case-insensitive for Latin letters: titles are in their original language.
fn contains_text(hay: &str, needle: &str) -> bool {
    let (h, n) = (hay.as_bytes(), needle.as_bytes());
    if n.is_empty() || n.len() > h.len() { return false; }
    (0..=h.len() - n.len()).any(|i| n.iter().enumerate().all(|(k, &b)| { let a = h[i + k]; if a < 128 && b < 128 { a.eq_ignore_ascii_case(&b) } else { a == b } }))
}

/// The engine's state: display preferences, reminders, the entertainment calendar.
#[derive(Default)]
pub struct Engine {
    pub display_mask: u32,
    pub reminders: Vec<Reminder>,
    pub releases: Vec<Release>,
    /// words the person doesn't want to see: events and releases with one of them are left out,
    /// except an official holiday's own event (the calendar still says why a day is off)
    pub muted: Vec<String>,
    personal_day: i32,
    private_titles: String,
}

impl Engine {
    pub fn new() -> Self { Engine { display_mask: ALL_OPTIONS, ..Default::default() } }
    /// Whether a title has one of the muted words (spaces and half-spaces aside, Arabic ي and ك as Persian).
    pub fn is_muted(&self, title: &str) -> bool {
        if self.muted.is_empty() { return false; }
        let fold = |t: &str| t.chars().filter(|c| !matches!(c, ' ' | '\u{200c}')).map(|c| match c { 'ي' => 'ی', 'ك' => 'ک', c => c }).collect::<String>();
        let t = fold(title);
        self.muted.iter().map(|m| fold(m)).any(|m| !m.is_empty() && t.contains(&m))
    }
    pub fn personal_events(&mut self, j: i32, titles: &str) { self.personal_day = j; self.private_titles = titles.to_string(); }

    fn month_name(&self, cal: usize, m: i32) -> &'static str {
        let names = if cal == PERSIAN && self.display_mask & DARI != 0 { &DARI_MONTHS } else if cal == GREGORIAN && self.display_mask & ENGLISH_MONTH != 0 { &ENGLISH } else { &MONTHS[cal] };
        names[(m - 1) as usize]
    }
    fn date_line(&self, cal: usize, j: i32, out: &mut String) {
        let d = from_day(cal, j);
        let s = format!("{}   {} {} {}{}\n", CALNAMES[cal], d.d, self.month_name(cal, d.m), d.y,
            if cal == HIJRI && j >= boundary(PERSIAN, 1406, 1) { " (محاسباتی)" } else { "" });
        append(out, &persian_text(&s));
    }
    /// "۷ آذر ۱۴۰۵", or "۱۴۰۵/۰۹/۰۷" when numeric.
    pub fn date_label(&self, cal: usize, j: i32, numeric: bool) -> String {
        let d = from_day(cal, j);
        if d.y == 0 { return String::new(); }
        persian_text(&if numeric { format!("{:04}/{:02}/{:02}", d.y, d.m, d.d) } else { format!("{} {} {}", d.d, self.month_name(cal, d.m), d.y) })
    }
    fn shadowed(&self, e: &Event, j: i32, mask: u32) -> bool {
        if e.primary < 0 { return false; }
        let p = &EVENTS[e.primary as usize];
        mask & (1 << GROUP_BITS[p.group]) != 0 && matches(p, j)
    }
    pub fn reminder_on(&self, j: i32) -> bool { self.reminders.iter().any(|r| r.matches(j)) }

    // ---------- entertainment ----------

    /// Loads tools/entertainment.py's list; returns the number of releases, or None if the text is not one.
    pub fn entertainment_load(&mut self, text: &str) -> Option<usize> {
        if !text.starts_with("RoozPod entertainment 1") { return None; }
        const CATS: [&str; FUN_KINDS] = ["game", "film", "series", "music", "tech", "show", "sport"];
        let mut list = Vec::new();
        for raw in text.split('\n') {
            if list.len() >= 2000 { break; }
            let line = raw.strip_suffix('\r').unwrap_or(raw);
            if raw.len() >= 600 || line.is_empty() || line.starts_with('#') || line.starts_with('R') { continue; }
            let f: Vec<&str> = line.splitn(5, '\t').collect();
            if f.len() < 4 || f[3].is_empty() || f[3].len() >= 200 { continue; }
            let p: Vec<i32> = f[0].splitn(3, '-').map(|x| x.trim().parse().unwrap_or(-1)).collect();
            if p.len() != 3 || p.iter().any(|&v| v < 0) { continue; }
            let day = to_day(GREGORIAN, Date { y: p[0], m: p[1], d: p[2] });
            let Some(cat) = CATS.iter().position(|&c| c == f[1]) else { continue };
            if day == 0 { continue; }
            let detail = if f.len() > 4 && f[4].len() < 120 { f[4].to_string() } else { String::new() };
            list.push(Release { day, cat, postponed: f[2].trim().parse().unwrap_or(0), title: f[3].to_string(), detail });
        }
        self.releases = list;
        Some(self.releases.len())
    }
    /// The next releases from day `start` in the kinds of `mask`.
    pub fn entertainment_upcoming(&self, mask: u32, start: i32, limit: usize) -> Vec<(i32, usize, i32, String)> {
        self.releases.iter().filter(|r| r.day >= start && mask & (FUN_GAMES << r.cat) != 0 && !self.is_muted(&r.title)).take(limit)
            .map(|r| (r.day, r.cat, r.postponed, release_title(r))).collect()
    }
    /// A day's releases in short, e.g. "۳ فیلم، ۱ بازی"; empty when there are none.
    pub fn entertainment_counts(&self, j: i32, mask: u32) -> String {
        let mut count = [0; 5];
        for r in &self.releases { if r.day == j && mask & (FUN_GAMES << r.cat) != 0 { count[r.cat.min(4)] += 1; } }
        const UNITS: [&str; 5] = ["بازی", "فیلم", "سریال", "آلبوم", "رویداد"];
        let parts: Vec<String> = (0..5).filter(|&k| count[k] > 0).map(|k| format!("{} {}", count[k], UNITS[k])).collect();
        persian_text(&parts.join("، "))
    }

    // ---------- a day ----------

    /// The day as text: weekday, dates, holiday, event groups ("# heading", "• event"), then the sky.
    pub fn summary(&self, j: i32, mask: u32) -> String {
        let mut out = String::new();
        if from_day(PERSIAN, j).y == 0 { return "تاریخ خارج از بازهٔ پشتیبانی است".into(); }
        append(&mut out, WEEK[weekday(j)]); append(&mut out, "\n");
        for c in 0..3 { if mask & (1 << c) != 0 { self.date_line(c, j, &mut out); } }
        let holiday = day_holiday(j);
        if holiday != 0 && mask & 128 != 0 { append(&mut out, if holiday == 2 { "● تعطیلی قمری پیش‌بینی‌شده\n" } else { "● تعطیل رسمی\n" }); }
        {
            // the day's events, found once (not once for each group)
            let hits: Vec<&Event> = if mask & (8 | 128) != 0 { EVENTS.iter().filter(|e| matches(e, j)).collect() } else { Vec::new() };
            for g in 0..6 {
                // a group that is off (or all events off) still names the official holidays in it
                let on = mask & 8 != 0 && mask & (1 << GROUP_BITS[g]) != 0;
                let holidays_only = !on && mask & 128 != 0;
                if !on && !holidays_only { continue; }
                let mut heading = false;
                let mut line = |out: &mut String, title: &str| {
                    if !heading { append(out, "# "); append(out, GROUP_NAMES[g]); append(out, "\n"); heading = true; }
                    append(out, "• "); append(out, title); append(out, "\n");
                };
                if g == 0 && on { for r in &self.reminders { if r.matches(j) { line(&mut out, &r.title); } } }
                if g == 0 && on && j == self.personal_day { for p in self.private_titles.split('\n') { if !p.is_empty() { line(&mut out, p); } } }
                for &e in hits.iter() {
                    if e.group != g || self.shadowed(e, j, mask) { continue; }
                    if if on { e.holiday != 0 || !self.is_muted(e.title) } else { e.holiday != 0 } { line(&mut out, e.title); }
                }
            }
        }
        for c in 0..FUN_KINDS {
            if mask & (FUN_GAMES << c) == 0 { continue; }
            let mut heading = false;
            for r in self.releases.iter().filter(|r| r.day == j && r.cat == c && !self.is_muted(&r.title)) {
                if !heading { append(&mut out, "# "); append(&mut out, FUN_NAMES[c]); append(&mut out, "\n"); heading = true; }
                append(&mut out, "• "); append(&mut out, &format!("{}{}", release_title(r), entertainment_status(r.postponed))); append(&mut out, "\n");
            }
        }
        // After the events, so a long day keeps its events and shortens the sky.
        if mask & NO_SKY == 0 { sky_summary(j, &mut out); }
        if out.ends_with('\n') { out.pop(); }
        out
    }

    /// Events, reminders and releases whose title contains `query`, for two years from `start`.
    pub fn event_search(&self, query: &str, start: i32, mask: u32) -> String {
        let mut out = String::new();
        if query.is_empty() { return out; }
        for delta in 0..=731 {
            let j = start + delta;
            if from_day(PERSIAN, j).y == 0 { break; }
            let add = |out: &mut String, title: &str, status: &str| {
                let line = format!("{}، {}{} ـ {} روز دیگر — ", WEEK[weekday(j)], self.date_label(PERSIAN, j, false), status, delta);
                append(out, &persian_text(&line)); append(out, title); append(out, "\n");
            };
            for e in EVENTS.iter() { if mask & (1 << GROUP_BITS[e.group]) != 0 && e.title.contains(query) && matches(e, j) && !self.shadowed(e, j, mask) && (e.holiday != 0 || !self.is_muted(e.title)) { add(&mut out, e.title, ""); } }
            if mask & 256 != 0 { for r in &self.reminders { if r.matches(j) && r.title.contains(query) { add(&mut out, &r.title, ""); } } }
            for r in &self.releases {
                if r.day == j && mask & (FUN_GAMES << r.cat) != 0 && contains_text(&r.title, query) { add(&mut out, &release_title(r), &entertainment_status(r.postponed)); }
            }
            if out.len() > RP_TEXT - 1600 { break; }
        }
        if out.is_empty() { append(&mut out, "تا دو سال آینده رویدادی پیدا نشد."); }
        out
    }

    /// A date typed in a calendar, in the other two.
    pub fn convert(&self, cal: usize, input: &str) -> String {
        let j = parse_date(cal, input);
        if j != 0 { let mut out = String::new(); for c in 0..3 { if c != cal { self.date_line(c, j, &mut out); } } return out; }
        "تاریخ معتبر وارد کنید، مانند ۱۴۰۵/۰۹/۰۷\nبازهٔ تبدیل از ۱۳۰۴ تا ۱۴۹۸ شمسی است.".into()
    }
}

/// "1405/9/7" (Persian, Arabic or Latin digits; "/" or "-") to a day, or 0.
pub fn parse_date(cal: usize, input: &str) -> i32 {
    let mut ascii = String::new();
    for c in input.chars() {
        let v = c as u32;
        if (0x6f0..=0x6f9).contains(&v) || (0x660..=0x669).contains(&v) { ascii.push(char::from_u32('0' as u32 + (v & 15)).unwrap()); }
        else if c == '-' || c == '/' { ascii.push('/'); }
        else if c.is_ascii_digit() { ascii.push(c); }
        else { return 0; }
        if ascii.len() >= 63 { return 0; }
    }
    let p: Vec<&str> = ascii.split('/').collect();
    let ok = |s: &str, w: usize| !s.is_empty() && s.len() <= w;
    if p.len() != 3 || !ok(p[0], 4) || !ok(p[1], 2) || !ok(p[2], 2) { return 0; }
    to_day(cal, Date { y: p[0].parse().unwrap(), m: p[1].parse().unwrap(), d: p[2].parse().unwrap() })
}

// ---------- sky ----------

const SIGNS: [&str; 12] = ["حمل","ثور","جوزا","سرطان","اسد","سنبله","میزان","عقرب","قوس","جدی","دلو","حوت"];
const ANIMALS: [&str; 12] = ["موش","گاو","پلنگ","خرگوش","نهنگ","مار","اسب","گوسفند","میمون","مرغ","سگ","خوک"];

/// Local midnight of a Gregorian date, as mktime finds it (a skipped midnight moves forward).
fn local_midnight(y: i32, m: i32, d: i32) -> Option<i64> {
    let date = NaiveDate::from_ymd_opt(y, m as u32, d as u32)?;
    for h in 0..3 {
        match Local.from_local_datetime(&date.and_hms_opt(h, 0, 0)?) {
            LocalResult::Single(t) => return Some(t.timestamp()),
            LocalResult::Ambiguous(a, _) => return Some(a.timestamp()),
            LocalResult::None => continue,
        }
    }
    None
}
/// Times show on a 12-hour clock (۶:۱۰ ب.ظ) instead of 24 hours (۱۸:۱۰).
pub static HOUR12: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);

/// An hour and minute as the user wants to read them, in Latin digits (callers make them Persian).
pub fn hm(h: i64, m: i64) -> String {
    if !HOUR12.load(std::sync::atomic::Ordering::Relaxed) { return format!("{:02}:{:02}", h, m); }
    let twelve = if h % 12 == 0 { 12 } else { h % 12 };
    format!("{}:{:02} {}", twelve, m, if h < 12 { "ق.ظ" } else { "ب.ظ" })
}

/// Only the hour, for the weather's hourly strip.
pub fn hour_only(h: i64) -> String {
    if !HOUR12.load(std::sync::atomic::Ordering::Relaxed) { return format!("{:02}", h); }
    format!("{} {}", if h % 12 == 0 { 12 } else { h % 12 }, if h < 12 { "ق.ظ" } else { "ب.ظ" })
}

fn clock_text(t: i64) -> String {
    let l = Local.timestamp_opt(t + 30, 0).single().unwrap_or_else(|| Local.timestamp_opt(0, 0).unwrap());
    persian_text(&hm(l.hour() as i64, l.minute() as i64))
}
fn sky_line(out: &mut String, text: &str) { append(out, "• "); append(out, &persian_text(text)); append(out, "\n"); }

/// Sky lines for day j ("# آسمان" group), appended to out.
pub fn sky_summary(j: i32, out: &mut String) {
    let (p, g) = (from_day(PERSIAN, j), from_day(GREGORIAN, j));
    if p.y == 0 { return; }
    let next = from_day(GREGORIAN, j + 1);
    let (Some(from), Some(until)) = (local_midnight(g.y, g.m, g.d), local_midnight(next.y, next.m, next.d)) else { return };
    if until <= from { return; }
    append(out, "# آسمان\n");
    // Equinoxes and solstices first: the moment-bound facts, so a full card keeps them.
    const SEASONS: [&str; 4] = ["لحظهٔ تحویل سال", "آغاز تابستان (انقلاب تابستانی)", "آغاز پاییز (اعتدال پاییزی)", "آغاز زمستان (انقلاب زمستانی)"];
    for q in 0..4 {
        let t = sky::season_start(g.y, q);
        if t >= from && t < until {
            let a = clock_text(t);
            let line = if q == 0 { format!("{} {}: ساعت {}", SEASONS[0], if p.m == 1 { p.y } else { p.y + 1 }, a) } else { format!("{}: ساعت {}", SEASONS[q], a) };
            sky_line(out, &line);
        }
    }
    // The Moon's sign, its change during the day, and Qamar dar Aqrab.
    let sign_at = |t: i64| ((sky::moon_longitude(sky::jde(t)) / 30.0) as i32 % 12) as usize;
    let (s0, s1) = (sign_at(from), sign_at(until - 1));
    let mut change = 0;
    if s0 != s1 {
        let mut t = from;
        while t < until {
            let n = if t + 3600 < until { t + 3600 } else { until };
            if sign_at(t) != sign_at(n) { let st = sign_at(t); change = sky::crossing(t, n, |x| sign_at(x) == st); break; }
            t += 3600;
        }
    }
    let moon_line = if change != 0 { format!("ماه در برج {}، از ساعت {} در برج {}", SIGNS[s0], clock_text(change), SIGNS[s1]) } else { format!("ماه در برج {}", SIGNS[s0]) };
    if s0 == 7 || s1 == 7 {
        let line = if s0 == 7 && s1 == 7 { "قمر در عقرب، تمام روز".to_string() }
            else if s1 == 7 { format!("قمر در عقرب، از ساعت {}", clock_text(change)) }
            else { format!("قمر در عقرب، تا ساعت {}", clock_text(change)) };
        sky_line(out, &line);
    }
    // The phase at noon, or a principal phase that falls in the day. The line starts with \x01 and the
    // elongation in three digits, for the phase drawing.
    let noon = from + (until - from) / 2;
    let e = sky::elongation(noon);
    const PHASES: [&str; 8] = ["محاق", "هلال افزاینده", "تربیع اول", "کوژ افزاینده", "بدر", "کوژ کاهنده", "تربیع دوم", "هلال کاهنده"];
    let mut named: Option<&str> = None; let mut when = 0;
    for q in 0..4 {
        if named.is_some() { break; }
        let target = q as f64 * 90.0;
        let before = |t: i64| sky::norm(sky::elongation(t) - target + 180.0) < 180.0;
        let mut t = from;
        while t < until {
            let n = if t + 3600 < until { t + 3600 } else { until };
            if before(t) && !before(n) && sky::norm(sky::elongation(n) - target) < 20.0 {
                when = sky::crossing(t, n, before);
                named = Some(["ماه نو", "تربیع اول", "ماه کامل (بدر)", "تربیع دوم"][q]);
                break;
            }
            t += 3600;
        }
    }
    let lit = ((1.0 - sky::rad(e).cos()) * 50.0).round() as i32;
    let rest = match named { Some(n) => format!("{} در ساعت {}", n, clock_text(when)), None => format!("{} ـ {}٪ روشن", PHASES[(sky::norm(e + 22.5) / 45.0) as usize % 8], lit) };
    append(out, "• "); append(out, &format!("\x01{:03}", e as i32)); append(out, &persian_text(&rest)); append(out, "\n");
    // The Sun's sign follows the Solar Hijri month; the animal year turns at Nowruz.
    sky_line(out, &format!("خورشید در برج {} ـ سال {}", SIGNS[(p.m - 1) as usize], ANIMALS[((p.y + 5) % 12) as usize]));
    sky_line(out, &moon_line);
}

#[cfg(test)]
mod month_names {
    #[test]
    fn muted_words_leave_holidays_alone() {
        let mut e = Engine::new();
        e.muted = vec!["شهادت".into(), "مبعث".into()];
        let j = to_day(PERSIAN, Date { y: 1405, m: 10, d: 16 });
        let s = e.summary(j, ALL_OPTIONS | NO_SKY);
        assert!(s.contains("مبعث"), "a holiday keeps its name");
        assert!(!s.contains("هویزه"), "a muted event is left out");
        e.muted = vec!["آیت‌الله".into()];
        assert!(e.is_muted("آیت الله فلانی"));
    }

    #[test]
    fn a_holiday_is_named_by_its_own_event() {
        // 16 Dey 1405: the Prophet's mission (a holiday) and the Hoveyzeh martyrs (not one)
        let j = to_day(PERSIAN, Date { y: 1405, m: 10, d: 16 });
        let t = holiday_titles(j);
        assert!(t.iter().any(|x| x.starts_with("مبعث")), "{t:?}");
        assert!(!t.iter().any(|x| x.contains("هویزه")));
    }

    use super::*;
    #[test]
    fn gregorian_spellings() {
        let mut e = Engine::new();
        let j = to_day(GREGORIAN, Date { y: 2026, m: 7, d: 1 });
        assert!(e.date_label(GREGORIAN, j, false).contains("ژوئیه"));
        e.display_mask |= ENGLISH_MONTH;
        assert!(e.date_label(GREGORIAN, j, false).contains("جولای"));
    }
}
