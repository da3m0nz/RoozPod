//! Prints city offsets and prayer times, to compare with tests/geo.c.
use roozpod_core::{geo, CITIES};
fn main() {
    let mut day = 19000i64;
    while day < 21000 {
        let t = day * 86400 + (day % 24) * 3600;
        for (i, c) in CITIES.iter().enumerate() { println!("{day} {i} {}", geo::city_offset(c, t)); }
        day += 7;
    }
    for i in (0..CITIES.len()).step_by(3) {
        for m in 1..=12 {
            let o = geo::prayer_times(2026, m, 15, CITIES[i].lat, CITIES[i].lon, i % geo::METHODS.len(), 1 + (i as i32 & 1));
            print!("{i} {m}");
            for v in o { print!(" {v}"); }
            println!();
        }
    }
}
