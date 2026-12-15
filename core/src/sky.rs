//! Sky facts for a civil day: the Sun's sign, the Moon's sign and phase,
//! equinoxes and solstices.
//!
//! Algorithms from Jean Meeus, "Astronomical Algorithms" (2nd ed.):
//!  - Moon: chapter 47, the largest periodic terms (error well under 0.05°).
//!  - Sun: chapter 25, low accuracy (about 0.01°).
//!  - Equinoxes and solstices: chapter 27 (about a minute).
//! Times are Unix seconds.

pub const PI: f64 = std::f64::consts::PI;
pub fn rad(d: f64) -> f64 { d * PI / 180.0 }
pub fn norm(d: f64) -> f64 { let d = d % 360.0; if d < 0.0 { d + 360.0 } else { d } }

/// Julian Ephemeris Day for a Unix time (Delta T from the 2005–2050 fit).
pub fn jde(t: i64) -> f64 {
    let jd = t as f64 / 86400.0 + 2440587.5;
    let y = 2000.0 + (jd - 2451545.0) / 365.25;
    let u = y - 2000.0;
    jd + (62.92 + 0.32217 * u + 0.005589 * u * u) / 86400.0
}
fn centuries(jde: f64) -> f64 { (jde - 2451545.0) / 36525.0 }

/// Apparent geocentric ecliptic longitude of the Sun, degrees.
pub fn sun_longitude(jde: f64) -> f64 {
    let t = centuries(jde);
    let l0 = 280.46646 + 36000.76983 * t + 0.0003032 * t * t;
    let m = rad(357.52911 + 35999.05029 * t - 0.0001537 * t * t);
    let c = (1.914602 - 0.004817 * t - 0.000014 * t * t) * m.sin() + (0.019993 - 0.000101 * t) * (2.0 * m).sin() + 0.000289 * (3.0 * m).sin();
    let omega = rad(125.04 - 1934.136 * t);
    norm(l0 + c - 0.00569 - 0.00478 * omega.sin())
}

const ARG: [[i8; 4]; 50] = [
    [0,0,1,0],[2,0,-1,0],[2,0,0,0],[0,0,2,0],[0,1,0,0],[0,0,0,2],[2,0,-2,0],[2,-1,-1,0],[2,0,1,0],[2,-1,0,0],
    [0,1,-1,0],[1,0,0,0],[0,1,1,0],[2,0,0,-2],[0,0,1,2],[0,0,1,-2],[4,0,-1,0],[0,0,3,0],[4,0,-2,0],[2,1,-1,0],
    [2,1,0,0],[1,0,-1,0],[1,1,0,0],[2,-1,1,0],[2,0,2,0],[4,0,0,0],[2,0,-3,0],[0,1,-2,0],[2,0,-1,2],[2,-1,-2,0],
    [1,0,1,0],[2,-2,0,0],[0,1,2,0],[0,2,0,0],[2,-2,-1,0],[2,0,1,-2],[2,0,0,2],[4,-1,-1,0],[0,0,2,2],[3,0,-1,0],
    [2,1,1,0],[4,-1,-2,0],[0,2,-1,0],[2,2,-1,0],[2,1,-2,0],[2,-1,0,-2],[4,0,1,0],[0,0,4,0],[4,-1,0,0],[1,0,-2,0]];
const COEFF: [i32; 50] = [
    6288774,1274027,658314,213618,-185116,-114332,58793,57066,53322,45758,
    -40923,-34720,-30383,15327,-12528,10980,10675,10034,8548,-7888,
    -6766,-5163,4987,4036,3994,3861,3665,-2689,-2602,2390,
    -2348,2236,-2120,-2069,2048,-1773,-1595,1215,-1110,-892,
    -810,759,-713,-700,691,596,549,537,520,-487];

/// Apparent geocentric ecliptic longitude of the Moon, degrees.
pub fn moon_longitude(jde: f64) -> f64 {
    let t = centuries(jde);
    let (t2, t3) = (t * t, t * t * t);
    let t4 = t3 * t;
    let lp = 218.3164477 + 481267.88123421 * t - 0.0015786 * t2 + t3 / 538841.0 - t4 / 65194000.0;
    let d = 297.8501921 + 445267.1114034 * t - 0.0018819 * t2 + t3 / 545868.0 - t4 / 113065000.0;
    let m = 357.5291092 + 35999.0502909 * t - 0.0001536 * t2 + t3 / 24490000.0;
    let mp = 134.9633964 + 477198.8675055 * t + 0.0087414 * t2 + t3 / 69699.0 - t4 / 14712000.0;
    let f = 93.2720950 + 483202.0175233 * t - 0.0036539 * t2 - t3 / 3526000.0 + t4 / 863310000.0;
    let a1 = 119.75 + 131.849 * t;
    let e = 1.0 - 0.002516 * t - 0.0000074 * t2;
    let mut sum = 0.0;
    for i in 0..COEFF.len() {
        let g = ARG[i];
        let a = g[0] as f64 * d + g[1] as f64 * m + g[2] as f64 * mp + g[3] as f64 * f;
        let mut c = COEFF[i] as f64;
        match g[1].abs() { 1 => c *= e, 2 => c *= e * e, _ => {} }
        sum += c * rad(a).sin();
    }
    sum += 3958.0 * rad(a1).sin() + 1962.0 * rad(lp - f).sin();
    let omega = rad(125.04452 - 1934.136261 * t);
    norm(lp + sum / 1e6 - 0.004778 * omega.sin())
}

/// Elongation of the Moon from the Sun, 0..360 (0 new, 180 full).
pub fn elongation(t: i64) -> f64 { let j = jde(t); norm(moon_longitude(j) - sun_longitude(j)) }

/// Equinox or solstice of a Gregorian year as a Unix time. season: 0 March, 1 June, 2 September, 3 December.
pub fn season_start(year: i32, season: usize) -> i64 {
    const BASE: [[f64; 5]; 4] = [
        [2451623.80984, 365242.37404, 0.05169, -0.00411, -0.00057],
        [2451716.56767, 365241.62603, 0.00325, 0.00888, -0.00030],
        [2451810.21715, 365242.01767, -0.11575, 0.00337, 0.00078],
        [2451900.05952, 365242.74049, -0.06223, -0.00823, 0.00032]];
    const A: [f64; 24] = [485.,203.,199.,182.,156.,136.,77.,74.,70.,58.,52.,50.,45.,44.,29.,18.,17.,16.,14.,12.,12.,12.,9.,8.];
    const B: [f64; 24] = [324.96,337.23,342.08,27.85,73.14,171.52,222.54,296.72,243.58,119.81,297.17,21.02,
        247.54,325.15,60.93,155.12,288.79,198.04,199.76,95.39,287.11,320.81,227.73,15.45];
    const C: [f64; 24] = [1934.136,32964.467,20.186,445267.112,45036.886,22518.443,65928.934,3034.906,9037.513,
        33718.147,150.678,2281.226,29929.562,31555.956,4443.417,67555.328,4562.452,62894.029,31436.921,14577.848,
        31931.756,34777.259,1222.114,16859.074];
    let b = BASE[season & 3];
    let y = (year - 2000) as f64 / 1000.0;
    let j0 = b[0] + b[1] * y + b[2] * y * y + b[3] * y * y * y + b[4] * y * y * y * y;
    let t = centuries(j0);
    let w = rad(35999.373 * t - 2.47);
    let dl = 1.0 + 0.0334 * w.cos() + 0.0007 * (2.0 * w).cos();
    let s: f64 = (0..24).map(|i| A[i] * rad(B[i] + C[i] * t).cos()).sum();
    let j = j0 + 0.00001 * s / dl;
    let u = (j - 2451545.0) / 365.25;
    let dt = (62.92 + 0.32217 * u + 0.005589 * u * u) / 86400.0;
    ((j - dt - 2440587.5) * 86400.0).round() as i64
}

/// First second in [a,b) where `before` turns false; `before` is monotone there.
pub fn crossing(mut a: i64, mut b: i64, before: impl Fn(i64) -> bool) -> i64 {
    while b - a > 1 { let m = a + (b - a) / 2; if before(m) { a = m } else { b = m } }
    b
}
