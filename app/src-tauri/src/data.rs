//! Reminders and notes: saved as JSON in the app's data folder, written to and read
//! from RoozPod 1's backup and sync files, and carried over from RoozPod 1 once.
use roozpod_core::{from_day, to_day, Date, Reminder, PERSIAN, REMINDER_COUNTDOWN};
use serde::{Deserialize, Serialize};

pub const MAX_REMINDERS: usize = 64;
pub const MAX_NOTES: usize = 24;

#[derive(Clone, Debug, Default, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct Rem {
    pub day: i32,
    /// 0 once, 1 every month, 2 every year, 3 every day, 4 every week (RoozPod 1's values).
    pub repeat: i32,
    /// Minutes past midnight.
    pub minute: i32,
    /// The early alert in the low two bits (0 none, 1 an hour, 2 a day); 4 shows it in «شمارش معکوس».
    pub lead: i32,
    pub title: String,
    pub note: String,
    /// The last day it was announced, and the last day its early alert was.
    pub last: i32,
    pub lead_last: i32,
}

impl Rem {
    pub fn engine(&self) -> Reminder {
        Reminder { day: self.day, repeat: self.repeat, minute: self.minute, last: self.last, title: self.title.clone(), lead: self.lead, lead_last: self.lead_last }
    }
    pub fn same(&self, o: &Rem) -> bool { self.day == o.day && self.minute == o.minute && self.title == o.title }
}

#[derive(Clone, Debug, Default, Serialize, Deserialize, PartialEq)]
#[serde(default)]
pub struct Note {
    /// RoozPod 1's marks: **bold**, ''italic'', __underline__, ~~strike~~, [words](address),
    /// lines starting "- " (a list) or "[ ] " / "[x] " (a checklist); and RoozPod 2's:
    /// ==highlight==, "# " to "### " headings, "1. " numbered lists, "> " quotes, "---", and
    /// two spaces before a list line for each level it is nested in (see ui/notes.js).
    pub text: String,
    /// 0..3, the note's colour.
    pub color: i32,
    pub pinned: bool,
    /// The day it shows on (0 none).
    pub day: i32,
    /// Where its sticky note sits on the desktop.
    pub x: i32,
    pub y: i32,
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
#[serde(default)]
pub struct Data {
    pub reminders: Vec<Rem>,
    pub notes: Vec<Note>,
}

fn ymd(j: i32) -> String { let d = from_day(PERSIAN, j); format!("{:04}/{:02}/{:02}", d.y, d.m, d.d) }
fn parse_ymd(s: &str) -> Option<Date> {
    let mut p = s.split('/').map(|x| x.trim().parse::<i32>());
    Some(Date { y: p.next()?.ok()?, m: p.next()?.ok()?, d: p.next()?.ok()? })
}
fn parse_hm(s: &str) -> Option<i32> {
    let (h, m) = s.split_once(':')?;
    let (h, m): (i32, i32) = (h.trim().parse().ok()?, m.trim().parse().ok()?);
    ((0..24).contains(&h) && (0..60).contains(&m)).then_some(h * 60 + m)
}
fn lead_ok(e: i32) -> bool { e >= 0 && e <= (2 | REMINDER_COUNTDOWN) && (e & 3) < 3 }

/// "2026/…\t09:00\t0\t1\ttitle\tnote" (without the leading "R\t").
fn reminder_line(r: &Rem) -> String {
    let lead = (r.lead & 3).min(2) | (r.lead & REMINDER_COUNTDOWN);
    let mut s = format!("{}\t{:02}:{:02}\t{}\t{}\t{}", ymd(r.day), r.minute / 60, r.minute % 60, r.repeat, lead, r.title);
    if !r.note.is_empty() { s.push('\t'); s.push_str(&r.note); }
    s
}
fn parse_reminder(row: &str) -> Option<Rem> {
    let mut f = row.splitn(6, '\t');
    let d = parse_ymd(f.next()?)?;
    let minute = parse_hm(f.next()?)?;
    let repeat: i32 = f.next()?.trim().parse().ok()?;
    let lead: i32 = f.next()?.trim().parse().ok()?;
    let rest = f.next()?;
    let (title, note) = match f.next() { Some(n) => (rest, n), None => (rest, "") };
    let day = to_day(PERSIAN, d);
    if day == 0 || !(0..5).contains(&repeat) || !lead_ok(lead) || title.is_empty() || title.len() >= 236 { return None; }
    Some(Rem { day, repeat, minute, lead, title: title.into(), note: note.chars().take(119).collect(), ..Default::default() })
}

const BACKUP_HEADER: &str = "RoozPod reminders 1";
const SYNC_HEADER: &str = "RoozPod sync 1";

impl Data {
    pub fn engine_reminders(&self) -> Vec<Reminder> { self.reminders.iter().map(Rem::engine).collect() }

    /// The reminders' backup file (RoozPod 1's format).
    pub fn backup(&self) -> String {
        let mut s = format!("{BACKUP_HEADER}\n");
        for r in &self.reminders { s += &reminder_line(r); s.push('\n'); }
        s
    }
    /// Adds a backup's reminders that are not here yet; how many, or None if it is not a backup.
    pub fn restore(&mut self, text: &str) -> Option<usize> {
        let text = text.trim_start_matches('\u{feff}');
        if !text.starts_with(BACKUP_HEADER) { return None; }
        let mut added = 0;
        for row in text.lines().skip(1) {
            if let Some(r) = parse_reminder(row.trim_end_matches('\r')) {
                if self.reminders.len() < MAX_REMINDERS && !self.reminders.iter().any(|o| o.same(&r)) { self.reminders.push(r); added += 1; }
            }
        }
        Some(added)
    }

    /// Reminders and notes as RoozPod 1's sync file.
    pub fn sync_text(&self) -> String {
        let mut s = format!("{SYNC_HEADER}\n");
        for r in &self.reminders { s += "R\t"; s += &reminder_line(r); s.push('\n'); }
        for n in &self.notes {
            if n.text.is_empty() { continue; }
            let d = if n.day != 0 { ymd(n.day) } else { "0000/00/00".into() };
            s += &format!("N\t{}\t{}\t{}\t", n.color, n.pinned as i32, d);
            for c in n.text.chars() {
                match c { '\n' => s += "\\n", '\t' => s += "\\t", '\\' => s += "\\\\", c => s.push(c) }
            }
            s.push('\n');
        }
        s
    }
    /// Reads a sync file; None if it is not one. Notes keep where they sat on this desktop.
    pub fn from_sync(&self, text: &str) -> Option<Data> {
        if !text.starts_with(SYNC_HEADER) { return None; }
        let mut out = Data::default();
        for row in text.lines().skip(1) {
            let row = row.trim_end_matches('\r');
            if let Some(r) = row.strip_prefix("R\t") {
                if out.reminders.len() < MAX_REMINDERS { if let Some(r) = parse_reminder(r) { out.reminders.push(r); } }
            } else if let Some(n) = row.strip_prefix("N\t") {
                let mut f = n.splitn(4, '\t');
                let (Some(c), Some(p), Some(d), Some(body)) = (f.next(), f.next(), f.next(), f.next()) else { continue };
                let (Ok(color), Ok(pinned)) = (c.parse::<i32>(), p.parse::<i32>()) else { continue };
                let mut text = String::new();
                let mut it = body.chars();
                while let Some(c) = it.next() {
                    if c == '\\' { match it.next() { Some('n') => text.push('\n'), Some('t') => text.push('\t'), Some(o) => text.push(o), None => text.push('\\') } } else { text.push(c) }
                }
                if text.is_empty() || out.notes.len() >= MAX_NOTES { continue; }
                let day = parse_ymd(d).filter(|d| d.y != 0).map(|d| to_day(PERSIAN, d)).unwrap_or(0);
                let (x, y) = self.notes.iter().find(|o| o.text == text).map(|o| (o.x, o.y)).unwrap_or((0, 0));
                out.notes.push(Note { text, color: color & 3, pinned: pinned != 0, day, x, y });
            }
        }
        Some(out)
    }
    /// Both sets together, nothing lost (sync turned on where a file already is).
    pub fn merge(&mut self, other: Data) {
        for r in other.reminders { if self.reminders.len() < MAX_REMINDERS && !self.reminders.iter().any(|o| o.same(&r)) { self.reminders.push(r); } }
        for n in other.notes { if self.notes.len() < MAX_NOTES && !self.notes.iter().any(|o| o.text == n.text) { self.notes.push(n); } }
    }
}

// ---------- RoozPod 1 ----------
// 1.x kept its reminders and notes as C arrays: Reminder {int day,repeat,minute,last; char title[236];
// int lead,lead_last;} x 64, Memo {char text[1000]; int color,pinned,x,y;} x 24, int memo_day[24]
// and char reminder_notes[64][120], in the registry (HKCU\Software\RoozPod) or the app's defaults.

fn int_at(b: &[u8], at: usize) -> i32 { b.get(at..at + 4).map(|s| i32::from_le_bytes(s.try_into().unwrap())).unwrap_or(0) }
fn c_string(b: &[u8]) -> String { let end = b.iter().position(|&c| c == 0).unwrap_or(b.len()); String::from_utf8_lossy(&b[..end]).into_owned() }

pub fn from_v1(reminders: &[u8], notes: &[u8], note_days: &[u8], reminder_notes: &[u8]) -> Data {
    let mut d = Data::default();
    if reminders.len() == 260 * MAX_REMINDERS {
        for i in 0..MAX_REMINDERS {
            let b = &reminders[i * 260..(i + 1) * 260];
            let title = c_string(&b[16..252]);
            if title.is_empty() { continue; }
            let note = if reminder_notes.len() == 120 * MAX_REMINDERS { c_string(&reminder_notes[i * 120..(i + 1) * 120]) } else { String::new() };
            let lead = int_at(b, 252);
            d.reminders.push(Rem {
                day: int_at(b, 0), repeat: int_at(b, 4).clamp(0, 4), minute: int_at(b, 8).clamp(0, 1439), last: int_at(b, 12),
                title, lead: if lead_ok(lead) { lead } else { 0 }, lead_last: int_at(b, 256), note,
            });
        }
    }
    if notes.len() == 1016 * MAX_NOTES {
        for i in 0..MAX_NOTES {
            let b = &notes[i * 1016..(i + 1) * 1016];
            let text = c_string(&b[..1000]);
            if text.is_empty() { continue; }
            let day = if note_days.len() == 4 * MAX_NOTES { int_at(note_days, i * 4) } else { 0 };
            d.notes.push(Note { text, color: int_at(b, 1000) & 3, pinned: int_at(b, 1004) != 0, day, x: int_at(b, 1008), y: int_at(b, 1012) });
        }
    }
    d
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn sync_round_trip() {
        let mut d = Data::default();
        d.reminders.push(Rem { day: to_day(PERSIAN, Date { y: 1405, m: 9, d: 24 }), repeat: 2, minute: 570, lead: 5, title: "تولد سارا".into(), note: "کیک".into(), ..Default::default() });
        d.notes.push(Note { text: "**خرید**\n[ ] نان\t\\".into(), color: 2, pinned: true, day: 0, x: 0, y: 0 });
        let back = d.from_sync(&d.sync_text()).unwrap();
        assert_eq!(back.reminders, d.reminders);
        assert_eq!(back.notes, d.notes);
        let mut e = Data::default();
        assert_eq!(e.restore(&d.backup()), Some(1));
        assert_eq!(e.restore(&d.backup()), Some(0));
    }
    #[test]
    fn v1_blobs() {
        let mut r = vec![0u8; 260 * 64];
        r[0..4].copy_from_slice(&2461000i32.to_le_bytes());
        r[8..12].copy_from_slice(&540i32.to_le_bytes());
        r[16..16 + "بیمه".len()].copy_from_slice("بیمه".as_bytes());
        r[252..256].copy_from_slice(&1i32.to_le_bytes());
        let mut n = vec![0u8; 1016 * 24];
        n[0..5].copy_from_slice(b"hello");
        n[1000..1004].copy_from_slice(&3i32.to_le_bytes());
        let d = from_v1(&r, &n, &[], &[]);
        assert_eq!(d.reminders.len(), 1);
        assert_eq!(d.reminders[0].title, "بیمه");
        assert_eq!(d.reminders[0].minute, 540);
        assert_eq!(d.notes[0].text, "hello");
        assert_eq!(d.notes[0].color, 3);
    }
}
