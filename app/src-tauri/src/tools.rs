//! The «ابزار» page: converting and counting dates, world time, instalments, Persian text, checking numbers.
use crate::State;
use roozpod_core::{from_day, geo, persian_text, to_day, tools, Date, CITIES, GREGORIAN, PERSIAN};
use serde::Serialize;

/// A label and its value: one row of a result card.
#[derive(Serialize)]
pub struct Row { label: String, value: String, accent: bool }
fn row(label: &str, value: String, accent: bool) -> Row { Row { label: label.into(), value, accent } }

fn month_length(cal: usize, y: i32, m: i32) -> i32 { (29..=31).rev().find(|&d| to_day(cal, Date { y, m, d }) != 0).unwrap_or(29) }

/// Years, months and days between two days in a calendar, as people count them.
fn ymd_between(cal: usize, a: i32, b: i32) -> (i32, i32, i32) {
    let (a, b) = if a > b { (b, a) } else { (a, b) };
    let (x, z) = (from_day(cal, a), from_day(cal, b));
    let (mut y, mut m, mut d) = (z.y - x.y, z.m - x.m, z.d - x.d);
    if d < 0 { m -= 1; let (py, pm) = if z.m == 1 { (z.y - 1, 12) } else { (z.y, z.m - 1) }; d += month_length(cal, py, pm); }
    if m < 0 { y -= 1; m += 12; }
    (y, m, d)
}

/// "۲ سال، ۳ ماه و ۴ روز", or `none` when all three are zero.
fn ymd_text(parts: [i32; 3], none: &str) -> String {
    let units = ["سال", "ماه", "روز"];
    let shown: Vec<usize> = (0..3).filter(|&i| parts[i] != 0).collect();
    if shown.is_empty() { return none.into(); }
    let mut s = String::new();
    for (k, &i) in shown.iter().enumerate() {
        if k > 0 { s += if k == shown.len() - 1 { " و " } else { "، " }; }
        s += &format!("{} {}", parts[i], units[i]);
    }
    persian_text(&s)
}

fn weekday_of(state: &State, j: i32) -> String {
    state.engine.lock().unwrap().summary(j, 0).lines().next().unwrap_or("").to_string()
}

/// تبدیل تاریخ: the weekday, then the day in the other two calendars.
#[tauri::command]
pub fn convert_date(state: tauri::State<State>, day: i32, cal: usize) -> Vec<Row> {
    let cal = cal.min(2);
    let e = state.engine.lock().unwrap();
    let input = e.date_label(cal, day, true);
    let out = e.convert(cal, &roozpod_core::persian_text(&input));
    drop(e);
    let mut rows = vec![row("روز هفته", weekday_of(&state, day), true)];
    rows.extend(out.lines().filter_map(|l| l.split_once("   ")).map(|(a, b)| row(a, b.to_string(), false)));
    rows
}

/// فاصلهٔ دو تاریخ.
#[tauri::command]
pub fn distance(a: i32, b: i32, cal: usize) -> Vec<Row> {
    let days = (b - a).abs();
    let (y, m, d) = ymd_between(cal.min(2), a, b);
    let weeks = if days % 7 != 0 { format!("{} هفته و {} روز", days / 7, days % 7) } else { format!("{} هفته", days / 7) };
    let (lo, hi) = (a.min(b), a.max(b));
    let work = (lo + 1..=hi.min(lo + 20000)).filter(|&j| roozpod_core::weekday(j) != 6 && roozpod_core::day_holiday(j) != 1).count();
    vec![
        row("فاصله", persian_text(&format!("{days} روز")), true),
        row("به هفته", persian_text(&weeks), false),
        row("به سال و ماه", ymd_text([y, m, d], "همان روز"), false),
        row("روز کاری", persian_text(&format!("{work} روز")), false),
    ]
}

/// The day of the anniversary `months` months after a birth; a day missing from the month falls on the 1st of the next.
fn anniversary(b: Date, months: i32) -> i32 {
    let (mut y, mut m) = (b.y + (b.m - 1 + months) / 12, (b.m - 1 + months) % 12 + 1);
    let j = to_day(GREGORIAN, Date { y, m, d: b.d });
    if j != 0 { return j; }
    m += 1;
    if m > 12 { m = 1; y += 1; }
    to_day(GREGORIAN, Date { y, m, d: 1 })
}

#[derive(Serialize)]
pub struct Age { future: bool, years: String, rows: Vec<Row>, birthday: bool }

/// چند سالمه؟ Whole Gregorian years, months and days, as offices in Europe and the US count them.
#[tauri::command]
pub fn age(born: i32) -> Age {
    let t = roozpod_core::today();
    if born > t { return Age { future: true, years: String::new(), rows: Vec::new(), birthday: false }; }
    let b = from_day(GREGORIAN, born);
    let mut total = 0;
    while anniversary(b, total + 12) <= t { total += 12; }
    while anniversary(b, total + 1) <= t { total += 1; }
    let (years, months, days) = (total / 12, total % 12, t - anniversary(b, total));
    let next = anniversary(b, (years + 1) * 12) - t;
    let birthday = days == 0 && months == 0 && years > 0;
    Age {
        future: false,
        years: persian_text(&years.to_string()),
        birthday,
        rows: vec![
            row("سن دقیق", ymd_text([years, months, days], "امروز به دنیا آمده‌اید"), false),
            row("روزهای زندگی", persian_text(&format!("{} روز", t - born)), false),
            row("تا تولد بعدی", if birthday { "امروز است. تولدت مبارک!".into() } else { persian_text(&format!("{next} روز دیگر")) }, birthday),
        ],
    }
}

#[derive(Serialize)]
pub struct Shifted { day: i32, head: String, line: String, relative: String }

/// جابه‌جایی تاریخ: a day moved some days forward or back.
#[tauri::command]
pub fn shift(state: tauri::State<State>, day: i32, days: i32) -> Option<Shifted> {
    let j = day + days;
    if from_day(PERSIAN, j).y == 0 { return None; }
    let weekday = weekday_of(&state, j);
    let e = state.engine.lock().unwrap();
    Some(Shifted {
        day: j,
        head: format!("{}، {}", weekday, e.date_label(PERSIAN, j, false)),
        line: format!("{} ـ {}", e.date_label(GREGORIAN, j, false), e.date_label(roozpod_core::HIJRI, j, false)),
        relative: crate::views::relative(j - roozpod_core::today()),
    })
}

fn now_unix() -> i64 { std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs() as i64).unwrap_or(0) }

/// "۱۴:۳۵" for minutes since midnight.
pub fn hhmm(minutes: i64) -> String { persian_text(&format!("{:02}:{:02}", minutes.rem_euclid(1440) / 60, minutes.rem_euclid(60))) }

#[derive(Serialize)]
pub struct Clock { city: String, time: String, when: String }

/// ساعت جهانی: a time today in your city, at the same moment in your clocks' cities and a few others.
#[tauri::command]
pub fn world_time(state: tauri::State<State>, minute: i32) -> (String, Vec<Clock>) {
    let s = state.settings.lock().unwrap().clone();
    let home = &CITIES[s.city];
    let g = from_day(GREGORIAN, roozpod_core::today());
    let base = geo::civil_days(g.y as i64, g.m as i64, g.d as i64);
    let at = base * 86400 + minute as i64 * 60 - geo::city_offset(home, now_unix()) as i64 * 60;
    let mut list: Vec<usize> = s.clocks.iter().filter(|&&c| c > 0 && c - 1 != s.city).map(|c| c - 1).collect();
    for name in ["London", "Paris", "Berlin", "Istanbul", "Dubai", "Moscow", "New York", "Toronto", "Los Angeles", "Tokyo", "Beijing", "Sydney"] {
        if list.len() >= 12 { break; }
        if let Some(i) = CITIES.iter().position(|c| c.en == name) { if i != s.city && !list.contains(&i) { list.push(i); } }
    }
    let clocks = list.into_iter().map(|i| {
        let c = &CITIES[i];
        let local = at + geo::city_offset(c, at) as i64 * 60;
        let day = local.div_euclid(86400);
        Clock {
            city: c.fa.into(),
            time: hhmm(local.rem_euclid(86400) / 60),
            when: if day < base { "دیروز".into() } else if day > base { "فردا".into() } else { String::new() },
        }
    }).collect();
    (home.fa.into(), clocks)
}

/// 1234567 → "۱,۲۳۴,۵۶۷" (a comma keeps the groups in order in a right-to-left line).
fn money(v: f64) -> String {
    let v = v.round() as i64;
    let raw = v.abs().to_string();
    let mut s = String::from(if v < 0 { "-" } else { "" });
    for (i, ch) in raw.chars().enumerate() {
        if i > 0 && (raw.len() - i) % 3 == 0 { s.push(','); }
        s.push(ch);
    }
    persian_text(&format!("{s} تومان"))
}

/// اقساط: kind 0 a bank loan, 1 a gharz-al-hasaneh loan, 2 four instalments (buy now, pay later).
#[tauri::command]
pub fn loan(state: tauri::State<State>, amount: String, rate: f64, months: i32, kind: u8) -> Vec<Row> {
    let amount: f64 = tools::plain_digits(&amount).chars().filter(|c| c.is_ascii_digit()).collect::<String>().parse().unwrap_or(0.0);
    if amount <= 0.0 { return Vec::new(); }
    if kind < 2 {
        let pay = tools::monthly_payment(amount, rate, months);
        let total = pay * months as f64;
        let now = from_day(PERSIAN, roozpod_core::today());
        let (mut y, mut m) = (now.y, now.m + months);
        while m > 12 { m -= 12; y += 1; }
        let last = (1..=now.d).rev().map(|d| to_day(PERSIAN, Date { y, m, d })).find(|&j| j != 0).unwrap_or(0);
        let last = if last != 0 { state.engine.lock().unwrap().date_label(PERSIAN, last, false) } else { String::new() };
        vec![
            row("قسط ماهانه", money(pay), true),
            row("جمع بازپرداخت", money(total), false),
            row("سود کل", money(total - amount), false),
            row("قسط آخر", last, false),
        ]
    } else {
        let total = amount * (1.0 + rate / 100.0);
        vec![row("پرداخت امروز", money(total / 4.0), true), row("هر قسط ماهانه (سه قسط)", money(total / 4.0), false), row("جمع", money(total), false)]
    }
}

/// متن فارسی: op "clean", "fa" (Persian digits) or "en" (Latin digits). Returns the text and how many things changed.
#[tauri::command]
pub fn fix_text(text: String, op: String) -> (String, usize) {
    match op.as_str() {
        "clean" => tools::clean_persian(&text),
        _ => {
            let out = tools::convert_digits(&text, op == "fa");
            let n = out.chars().zip(text.chars()).filter(|(a, b)| a != b).count();
            (out, n)
        }
    }
}

#[derive(Serialize)]
pub struct Checked { known: bool, kind: String, ok: bool, detail_label: String, detail: String }

/// اعتبارسنجی: a national ID, bank card, Sheba or mobile number, checked on this computer.
#[tauri::command]
pub fn check_number(text: String) -> Checked {
    let c = tools::check_number(&text);
    Checked {
        known: c.known,
        kind: c.kind.into(),
        ok: c.ok,
        detail_label: if c.kind == "موبایل" { "اپراتور" } else { "بانک" }.into(),
        detail: c.detail.unwrap_or("").into(),
    }
}

/// The cities, for pickers: (Persian name, English name).
#[tauri::command]
pub fn cities() -> Vec<(&'static str, &'static str)> { CITIES.iter().map(|c| (c.fa, c.en)).collect() }

/// The clocks: your city's, then the others chosen in settings (when the clocks are shown).
#[tauri::command]
pub fn clocks(state: tauri::State<State>) -> Vec<(&'static str, String)> {
    let s = state.settings.lock().unwrap().clone();
    let now = now_unix();
    let mut list = vec![s.city];
    if s.show_clocks { list.extend(s.clocks.iter().filter(|&&c| c > 0).map(|c| c - 1)); }
    list.into_iter().map(|i| { let c = &CITIES[i]; (c.fa, hhmm((now + geo::city_offset(c, now) as i64 * 60).rem_euclid(86400) / 60)) }).collect()
}
