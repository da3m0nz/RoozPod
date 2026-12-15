//! The «ابزار» page's own logic (a port of src/tools.h): checking Iranian numbers
//! (national ID, bank card, Sheba, mobile), tidying Persian text, and instalments.
use crate::banks::{CARD_BANKS, SHEBA_BANKS};

fn persian_letter(c: char) -> bool {
    let c = c as u32;
    (0x0621..=0x064a).contains(&c) || (0x0671..=0x06d3).contains(&c) || [0x06cc, 0x06a9, 0x06af, 0x067e, 0x0686, 0x0698].contains(&c)
}

/// Digits written in Persian (true) or in Latin (false); Arabic-Indic digits count as Persian.
pub fn convert_digits(s: &str, persian: bool) -> String {
    s.chars().map(|c| {
        let u = c as u32;
        if persian && c.is_ascii_digit() { char::from_u32(0x06f0 + u - '0' as u32).unwrap() }
        else if !persian && (0x06f0..=0x06f9).contains(&u) { char::from_u32('0' as u32 + u - 0x06f0).unwrap() }
        else if (0x0660..=0x0669).contains(&u) { char::from_u32(if persian { 0x06f0 + u - 0x0660 } else { '0' as u32 + u - 0x0660 }).unwrap() }
        else { c }
    }).collect()
}

/// Tidies Persian text: Persian ی and ک, Persian digits for Arabic ones, one space between words,
/// none before a mark, one after a Persian comma, and the half space in «می‌»، «نمی‌»، «‌ها»، «‌های».
/// Returns the text and how many things changed.
pub fn clean_persian(s: &str) -> (String, usize) {
    let mut changes = 0;
    let c: Vec<char> = s.chars().map(|u| match u {
        '\u{064a}' | '\u{0649}' => { changes += 1; '\u{06cc}' }
        '\u{0643}' => { changes += 1; '\u{06a9}' }
        u if ('\u{0660}'..='\u{0669}').contains(&u) => { changes += 1; char::from_u32(0x06f0 + u as u32 - 0x0660).unwrap() }
        u => u,
    }).collect();
    let n = c.len();
    let mut o: Vec<char> = Vec::with_capacity(n);
    let mut i = 0;
    while i < n {
        let u = c[i];
        if u == ' ' || u == '\t' {
            let mut j = i;
            while j + 1 < n && (c[j + 1] == ' ' || c[j + 1] == '\t') { j += 1; }
            let mark = j + 1 < n && matches!(c[j + 1], '\u{060c}' | '\u{061b}' | '\u{061f}' | '.' | '!' | ':' | ')' | '»');
            let edge = o.is_empty() || o.last() == Some(&'\n') || j + 1 >= n || c[j + 1] == '\n';
            if mark || edge { changes += 1; i = j + 1; continue; }
            let m = o.len();
            let mut s0 = m;
            while s0 > 0 && persian_letter(o[s0 - 1]) { s0 -= 1; }
            let mi = (m - s0 == 2 && o[s0] == '\u{0645}' && o[s0 + 1] == '\u{06cc}') || (m - s0 == 3 && o[s0] == '\u{0646}' && o[s0 + 1] == '\u{0645}' && o[s0 + 2] == '\u{06cc}');
            let mut ha = false;
            if m - s0 >= 2 && j + 2 < n && c[j + 1] == '\u{0647}' && c[j + 2] == '\u{0627}' {
                let mut e = j + 3;
                if e < n && c[e] == '\u{06cc}' { e += 1; }
                ha = e >= n || !persian_letter(c[e]);
            }
            if (mi && j + 1 < n && persian_letter(c[j + 1])) || ha { o.push('\u{200c}'); changes += 1; i = j + 1; continue; }
            if j > i { changes += 1; }
            o.push(' ');
            i = j + 1;
            continue;
        }
        o.push(u);
        if (u == '\u{060c}' || u == '\u{061b}') && i + 1 < n && c[i + 1] != ' ' && c[i + 1] != '\n' && persian_letter(c[i + 1]) { o.push(' '); changes += 1; }
        i += 1;
    }
    (o.into_iter().collect(), changes)
}

/// The digits (and Latin capitals) of what was typed.
pub fn plain_digits(s: &str) -> String {
    convert_digits(s, false).chars().filter_map(|c| { let c = c.to_ascii_uppercase(); (c.is_ascii_digit() || c.is_ascii_uppercase()).then_some(c) }).take(63).collect()
}
pub fn national_id_valid(d: &str) -> bool {
    let b = d.as_bytes();
    if b.len() != 10 || !b.iter().all(u8::is_ascii_digit) || b.iter().all(|&x| x == b[0]) { return false; }
    let sum: u32 = (0..9).map(|i| (b[i] - b'0') as u32 * (10 - i as u32)).sum();
    let (r, check) = (sum % 11, (b[9] - b'0') as u32);
    if r < 2 { check == r } else { check == 11 - r }
}
pub fn card_valid(d: &str) -> bool {
    let b = d.as_bytes();
    if b.len() != 16 || !b.iter().all(u8::is_ascii_digit) { return false; }
    let sum: u32 = b.iter().enumerate().map(|(i, &c)| { let mut x = (c - b'0') as u32; if i % 2 == 0 { x *= 2; if x > 9 { x -= 9; } } x }).sum();
    sum % 10 == 0
}
pub fn card_bank(d: &str) -> Option<&'static str> { CARD_BANKS.iter().find(|(p, _)| d.starts_with(p)).map(|(_, n)| *n) }
pub fn sheba_valid(d: &str) -> bool {
    let b = d.as_bytes();
    if b.len() != 26 || &b[..2] != b"IR" || !b[2..].iter().all(u8::is_ascii_digit) { return false; }
    let r = format!("{}1827{}", &d[4..], &d[2..4]);
    r.bytes().fold(0u32, |m, c| (m * 10 + (c - b'0') as u32) % 97) == 1
}
pub fn sheba_bank(d: &str) -> Option<&'static str> { SHEBA_BANKS.iter().find(|(c, _)| d.get(4..7) == Some(c)).map(|(_, n)| *n) }
pub fn mobile_operator(d: &str) -> Option<&'static str> {
    let b = d.as_bytes();
    if b.len() != 11 || b[0] != b'0' || b[1] != b'9' || !b.iter().all(u8::is_ascii_digit) { return None; }
    let p = (b[2] - b'0') as i32 * 10 + (b[3] - b'0') as i32;
    match p {
        10..=19 | 90..=94 => Some("همراه اول"),
        0..=5 | 30 | 33..=39 | 41 => Some("ایرانسل"),
        20..=22 => Some("رایتل"),
        32 => Some("تالیا"),
        98 => Some("شاتل موبایل"),
        99 => Some("اپراتور مجازی"),
        _ => None,
    }
}

#[derive(Debug, Default, PartialEq, Clone, Copy)]
pub struct Checked { pub kind: &'static str, pub detail: Option<&'static str>, pub known: bool, pub ok: bool }

/// What was typed, recognised and checked.
pub fn check_number(typed: &str) -> Checked {
    let d = plain_digits(typed);
    let n = d.len();
    let mut c = Checked::default();
    if n == 0 { return c; }
    c.known = true;
    if n == 26 && d.starts_with('I') { c.kind = "شبا"; c.ok = sheba_valid(&d); c.detail = if c.ok { sheba_bank(&d) } else { None }; }
    else if n == 24 { let ir = format!("IR{d}"); c.kind = "شبا"; c.ok = sheba_valid(&ir); c.detail = if c.ok { sheba_bank(&ir) } else { None }; }
    else if n == 16 { c.kind = "کارت بانکی"; c.ok = card_valid(&d); c.detail = card_bank(&d); }
    else if n == 11 && d.starts_with("09") { c.kind = "موبایل"; c.detail = mobile_operator(&d); c.ok = c.detail.is_some(); }
    else if n == 10 { c.kind = "کد ملی"; c.ok = national_id_valid(&d); }
    else { c.known = false; }
    c
}

/// The same payment each month (annuity), for an amount at a yearly rate (percent) over months.
pub fn monthly_payment(amount: f64, rate: f64, months: i32) -> f64 {
    if months <= 0 { return 0.0; }
    let r = rate / 1200.0;
    if r <= 0.0 { amount / months as f64 } else { amount * r / (1.0 - (1.0 + r).powi(-months)) }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn numbers() {
        assert!(national_id_valid("0499370899"));
        assert!(!national_id_valid("1111111111"));
        assert!(card_valid("6037991234567892") || !card_valid("6037991234567890"));
        assert_eq!(check_number("۰۹۱۲ ۱۲۳ ۴۵۶۷").kind, "موبایل");
        assert_eq!(check_number("09121234567").detail, Some("همراه اول"));
        assert!(sheba_valid("IR820540102680020817909002"));
    }
    #[test]
    fn text() {
        let (t, n) = clean_persian("كتاب  ها را مي خوانم ، ولی نمی دانم");
        assert_eq!(t, "کتاب‌ها را می‌خوانم، ولی نمی‌دانم");
        assert!(n > 0);
        assert_eq!(convert_digits("1405 ۱۴۰۵", true), "۱۴۰۵ ۱۴۰۵");
    }
}
