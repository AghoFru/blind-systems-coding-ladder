use std::io::{Read, Write};

#[derive(Clone, Copy, Default)]
struct Field {
    mask: u64,
    star: bool,
}

const MON: &str = "janfebmaraprmayjunjulaugsepoctnovdec";
const DAY: &str = "sunmontuewedthufrisat";

fn is_ws(c: char) -> bool {
    c == ' ' || c == '\t' || c == '\r'
}

fn all_digits(s: &str) -> bool {
    !s.is_empty() && s.bytes().all(|b| b.is_ascii_digit())
}

fn to_int(s: &str) -> i32 {
    s.bytes().fold(0, |v, b| v * 10 + i32::from(b - b'0'))
}

// kind: 0 number only, 1 month names allowed, 2 day names allowed
fn parse_val(s: &str, kind: u8) -> Option<i32> {
    if all_digits(s) {
        return if s.len() > 3 { None } else { Some(to_int(s)) };
    }
    if s.len() != 3 || kind == 0 || !s.is_ascii() {
        return None;
    }
    let low = s.to_ascii_lowercase();
    let tab = if kind == 1 { MON } else { DAY };
    (0..tab.len() / 3)
        .find(|&i| tab[i * 3..i * 3 + 3] == low)
        .map(|i| if kind == 1 { i as i32 + 1 } else { i as i32 })
}

fn parse_item(s: &str, kind: u8, lo: i32, hi: i32, mask: &mut u64) -> bool {
    let mut step = 1;
    let mut base = s;
    let has_step = s.contains('/');
    if has_step {
        let (b, st) = s.split_once('/').unwrap();
        if st.contains('/') || !all_digits(st) || st.len() > 3 {
            return false;
        }
        step = to_int(st);
        if step < 1 {
            return false;
        }
        base = b;
    }
    let (a, b);
    if base == "*" {
        a = lo;
        b = hi;
    } else if let Some((x, y)) = base.split_once('-') {
        match (parse_val(x, kind), parse_val(y, kind)) {
            (Some(p), Some(q)) => {
                a = p;
                b = q;
            }
            _ => return false,
        }
    } else {
        match parse_val(base, kind) {
            Some(p) if !has_step => {
                a = p;
                b = p;
            }
            _ => return false,
        }
    }
    if a < lo || b > hi || a > b {
        return false;
    }
    let mut v = a;
    while v <= b {
        *mask |= 1u64 << v;
        v += step;
    }
    true
}

fn parse_field(s: &str, kind: u8, lo: i32, hi: i32) -> Option<Field> {
    let mut f = Field { mask: 0, star: s.starts_with('*') };
    for item in s.split(',') {
        if item.is_empty() || !parse_item(item, kind, lo, hi, &mut f.mask) {
            return None;
        }
    }
    if kind == 2 && (f.mask >> 7) & 1 == 1 {
        f.mask = (f.mask & !(1u64 << 7)) | 1;
    }
    Some(f)
}

fn is_leap(y: i32) -> bool {
    (y % 4 == 0 && y % 100 != 0) || y % 400 == 0
}

fn dim(y: i32, m: i32) -> i32 {
    const T: [i32; 12] = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
    if m == 2 && is_leap(y) {
        29
    } else {
        T[(m - 1) as usize]
    }
}

fn days_from_civil(y: i32, m: i32, d: i32) -> i64 {
    let yy = i64::from(if m <= 2 { y - 1 } else { y });
    let era = yy / 400;
    let yoe = yy - era * 400;
    let doy = (153 * i64::from(m + if m > 2 { -3 } else { 9 }) + 2) / 5 + i64::from(d) - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146097 + doe - 719468
}

fn weekday(y: i32, m: i32, d: i32) -> i64 {
    (days_from_civil(y, m, d) + 4).rem_euclid(7)
}

fn parse_start(s: &str) -> Option<[i32; 5]> {
    let b = s.as_bytes();
    if b.len() != 16 || b[4] != b'-' || b[7] != b'-' || b[10] != b' ' || b[13] != b':' {
        return None;
    }
    let pos = [(0, 4), (5, 2), (8, 2), (11, 2), (14, 2)];
    let mut v = [0; 5];
    for (i, &(p, n)) in pos.iter().enumerate() {
        let part = s.get(p..p + n)?;
        if !all_digits(part) {
            return None;
        }
        v[i] = to_int(part);
    }
    let [y, mo, d, h, mi] = v;
    if y < 1 || !(1..=12).contains(&mo) || d < 1 || d > dim(y, mo) || h >= 24 || mi >= 60 {
        return None;
    }
    Some(v)
}

fn run_query(line: &str) -> Result<Vec<String>, String> {
    let parts: Vec<&str> = line.split('|').map(|p| p.trim_matches(is_ws)).collect();
    if parts.len() != 3 {
        return Err("bad query".into());
    }
    let toks: Vec<&str> = parts[0].split(is_ws).filter(|t| !t.is_empty()).collect();
    if toks.len() != 5 {
        return Err("field count".into());
    }
    let kind = [0u8, 0, 0, 1, 2];
    let lo = [0, 0, 1, 1, 0];
    let hi = [59, 23, 31, 12, 7];
    let mut f = [Field::default(); 5];
    for k in 0..5 {
        f[k] = parse_field(toks[k], kind[k], lo[k], hi[k])
            .ok_or_else(|| format!("invalid field {}", k + 1))?;
    }
    let [mut y, mut mo, mut d, h, mi] = parse_start(parts[1]).ok_or("invalid start")?;
    if !all_digits(parts[2]) || parts[2].len() > 3 {
        return Err("invalid count".into());
    }
    let n = to_int(parts[2]) as usize;
    if !(1..=100).contains(&n) {
        return Err("invalid count".into());
    }

    let ylim = (y + 5).min(9999);
    let mut first = true;
    let mut out: Vec<String> = Vec::new();
    while y <= ylim && out.len() < n {
        let dom_ok = (f[2].mask >> d) & 1 == 1;
        let dow_ok = (f[4].mask >> weekday(y, mo, d)) & 1 == 1;
        let day_ok = if f[2].star || f[4].star { dom_ok && dow_ok } else { dom_ok || dow_ok };
        if (f[3].mask >> mo) & 1 == 1 && day_ok {
            'times: for hh in 0..24 {
                if (f[1].mask >> hh) & 1 == 0 {
                    continue;
                }
                for mm in 0..60 {
                    if (f[0].mask >> mm) & 1 == 0 || (first && hh * 60 + mm <= h * 60 + mi) {
                        continue;
                    }
                    out.push(format!("{y:04}-{mo:02}-{d:02} {hh:02}:{mm:02}"));
                    if out.len() == n {
                        break 'times;
                    }
                }
            }
        }
        first = false;
        d += 1;
        if d > dim(y, mo) {
            d = 1;
            mo += 1;
            if mo > 12 {
                mo = 1;
                y += 1;
            }
        }
    }
    if out.len() < n {
        return Err("no match".into());
    }
    Ok(out)
}

fn main() {
    let mut raw = Vec::new();
    let _ = std::io::stdin().read_to_end(&mut raw);
    let text = String::from_utf8_lossy(&raw);
    let mut res = String::new();
    let mut queries = 0;
    for line in text.split('\n') {
        let line = line.trim_matches(is_ws);
        if line.is_empty() {
            continue;
        }
        if queries > 0 {
            res.push_str("--\n");
        }
        queries += 1;
        match run_query(line) {
            Ok(times) => times.iter().for_each(|t| res.push_str(&format!("{t}\n"))),
            Err(e) => res.push_str(&format!("error: {e}\n")),
        }
    }
    let _ = std::io::stdout().write_all(res.as_bytes());
}
