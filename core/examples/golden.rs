//! Prints the Rust engine's view of many days, in the format of tests/golden.c.
use roozpod_core::*;
fn main() {
    let a: Vec<String> = std::env::args().collect();
    let step: i32 = a.get(1).map(|s| s.parse().unwrap()).unwrap_or(1);
    let (from, to) = (to_day(PERSIAN, Date { y: 1340, m: 1, d: 1 }), to_day(PERSIAN, Date { y: 1460, m: 12, d: 29 }));
    let mut e = Engine::new();
    if let Some(p) = a.get(2) { if let Ok(t) = std::fs::read(p) { println!("fun {}", e.entertainment_load(&String::from_utf8_lossy(&t)).map(|n| n as i64).unwrap_or(-1)); } }
    let rem = |y, m, d, repeat, t: &str| Reminder { day: to_day(PERSIAN, Date { y, m, d }), repeat, title: t.into(), ..Default::default() };
    e.reminders = vec![rem(1400, 5, 10, 1, "تولد سارا"), rem(1403, 1, 1, 4, "کلاس زبان"), rem(1405, 9, 10, 0, "تمدید بیمه")];
    let masks = [ALL_OPTIONS, ALL_OPTIONS | FUN_ALL, ALL_OPTIONS | DARI | NO_SKY, 1 | 8 | 16 | 64];  // holidays off: RoozPod 2 names a holiday even when its group is off
    let mut j = from;
    while j <= to {
        for c in 0..3 { let d = from_day(c, j); println!("{} {} {}/{}/{} {}", j, c, d.y, d.m, d.d, to_day(c, d)); }
        println!("hol {}", day_holiday(j));
        let m = masks[((j / step) % 4) as usize]; e.display_mask = m;
        println!("{}\n--", e.summary(j, m));
        println!("{}|{}|{}", e.date_label(PERSIAN, j, false), e.date_label(GREGORIAN, j, true), e.date_label(HIJRI, j, false));
        if m & FUN_ALL != 0 { println!("cnt {}", e.entertainment_counts(j, m)); }
        j += step;
    }
    e.display_mask = ALL_OPTIONS;
    let start = to_day(PERSIAN, Date { y: 1405, m: 9, d: 24 });
    for q in ["نوروز", "یلدا", "کلاس", "Avengers", "شهادت", ""] { println!("search {}\n{}", q, e.event_search(q, start, ALL_OPTIONS | FUN_ALL)); }
    let inputs = ["1405/9/24", "۱۴۰۵/۰۹/۲۴", "1405-12-30", "1404/12/30", "abc", "14055/1/1", "1405/1/1/", ""];
    for c in 0..3 { for i in inputs { println!("conv {} {}\n{}", c, i, e.convert(c, i)); println!("parse {}", parse_date(c, i)); } }
    let up: String = e.entertainment_upcoming(FUN_ALL, start, 30).iter().map(|(d, c, p, t)| format!("{}\t{}\t{}\t{}\n", d, c, p, t)).collect();
    println!("up\n{}", up);
}
