use std::cmp::Ordering;
use std::io::{self, Read};

#[derive(Clone, Default)]
struct Ver {
    n: [u64; 3],
    pre: Vec<String>,
}

struct Part {
    cnt: usize,
    v: Ver,
}

#[derive(Clone)]
struct Cmp {
    op: char, // '<', 'l' (<=), '>', 'g' (>=), '='
    v: Ver,
}

fn to_u64(s: &str) -> Option<u64> {
    if s.is_empty() || !s.bytes().all(|b| b.is_ascii_digit()) || (s.len() > 1 && s.starts_with('0'))
    {
        return None;
    }
    s.parse().ok()
}

fn ids_ok(s: &str, is_pre: bool) -> bool {
    s.split('.').all(|id| {
        let chars_ok = !id.is_empty() && id.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-');
        let digits = !id.is_empty() && id.bytes().all(|b| b.is_ascii_digit());
        chars_ok && !(is_pre && digits && to_u64(id).is_none())
    })
}

// Parses a full version (rng = false) or a partial version with wildcards (rng = true).
fn parse_part(text: &str, rng: bool) -> Option<Part> {
    let (rest, build) = match text.split_once('+') {
        Some((a, b)) => (a, Some(b)),
        None => (text, None),
    };
    if build.map_or(false, |b| !ids_ok(b, false)) {
        return None;
    }
    let (core, pre) = match rest.split_once('-') {
        Some((a, b)) => (a, Some(b)),
        None => (rest, None),
    };
    let parts: Vec<&str> = core.split('.').collect();
    if parts.len() > 3 || (!rng && parts.len() != 3) {
        return None;
    }
    let mut p = Part {
        cnt: 0,
        v: Ver::default(),
    };
    let mut wild = false;
    for s in parts {
        if rng && matches!(s, "x" | "X" | "*") {
            wild = true;
            continue;
        }
        let n = to_u64(s)?;
        if wild {
            return None;
        }
        p.v.n[p.cnt] = n;
        p.cnt += 1;
    }
    if let Some(pre) = pre {
        if p.cnt != 3 || !ids_ok(pre, true) {
            return None;
        }
        p.v.pre = pre.split('.').map(String::from).collect();
    }
    Some(p)
}

fn cmp_ver(a: &Ver, b: &Ver) -> Ordering {
    let r = a.n.cmp(&b.n);
    if r != Ordering::Equal {
        return r;
    }
    if a.pre.is_empty() || b.pre.is_empty() {
        return b.pre.is_empty().cmp(&a.pre.is_empty()).reverse();
    }
    for (x, y) in a.pre.iter().zip(&b.pre) {
        let r = match (to_u64(x), to_u64(y)) {
            (Some(i), Some(j)) => i.cmp(&j),
            (Some(_), None) => Ordering::Less,
            (None, Some(_)) => Ordering::Greater,
            (None, None) => x.as_bytes().cmp(y.as_bytes()),
        };
        if r != Ordering::Equal {
            return r;
        }
    }
    a.pre.len().cmp(&b.pre.len())
}

fn mk(op: char, a: u64, b: u64, c: u64) -> Cmp {
    Cmp {
        op,
        v: Ver {
            n: [a, b, c],
            pre: vec![],
        },
    }
}

fn add_term(out: &mut Vec<Cmp>, op: &str, p: &Part) {
    let [m, n, z] = p.v.n;
    let o = match op {
        "<=" => 'l',
        ">=" => 'g',
        _ => op.chars().next().unwrap_or('='),
    };
    if p.cnt == 0 {
        out.push(if o == '<' || o == '>' {
            mk('<', 0, 0, 0)
        } else {
            mk('g', 0, 0, 0)
        });
    } else if p.cnt == 3 {
        if o == '~' || o == '^' {
            out.push(Cmp {
                op: 'g',
                v: p.v.clone(),
            });
            out.push(match (o, m, n) {
                ('~', _, _) => mk('<', m, n + 1, 0),
                (_, 0, 0) => mk('<', 0, 0, z + 1),
                (_, 0, _) => mk('<', 0, n + 1, 0),
                _ => mk('<', m + 1, 0, 0),
            });
        } else {
            out.push(Cmp {
                op: o,
                v: p.v.clone(),
            });
        }
    } else {
        let one = p.cnt == 1;
        let lo = mk('g', m, if one { 0 } else { n }, 0);
        let up = mk(
            '<',
            if one { m + 1 } else { m },
            if one { 0 } else { n + 1 },
            0,
        );
        match o {
            '=' | '~' => out.extend([lo, up]),
            '^' => out.extend([
                lo,
                if !one && m == 0 {
                    up
                } else {
                    mk('<', m + 1, 0, 0)
                },
            ]),
            'g' => out.push(lo),
            'l' => out.push(up),
            '>' => out.push(Cmp { op: 'g', v: up.v }),
            _ => out.push(Cmp { op: '<', v: lo.v }),
        }
    }
}

fn parse_set(text: &str) -> Option<Vec<Cmp>> {
    let toks: Vec<&str> = text.split_whitespace().collect();
    let mut out = Vec::new();
    let mut i = 0;
    while i < toks.len() {
        if toks.get(i + 1) == Some(&"-") {
            let a = parse_part(toks[i], true)?;
            let b = parse_part(toks.get(i + 2)?, true)?;
            add_term(&mut out, ">=", &a);
            if b.cnt > 0 {
                add_term(&mut out, "<=", &b);
            }
            i += 3;
            continue;
        }
        let ops = [">=", "<=", ">", "<", "=", "^", "~"];
        let op = ops
            .iter()
            .find(|o| toks[i].starts_with(**o))
            .copied()
            .unwrap_or("=");
        let p = parse_part(toks[i].strip_prefix(op).unwrap_or(toks[i]), true)?;
        add_term(&mut out, op, &p);
        i += 1;
    }
    if out.is_empty() {
        out.push(mk('g', 0, 0, 0));
    }
    Some(out)
}

fn sat_set(set: &[Cmp], v: &Ver) -> bool {
    let mut pre_ok = v.pre.is_empty();
    for c in set {
        let r = cmp_ver(v, &c.v);
        let ok = match c.op {
            '<' => r == Ordering::Less,
            'l' => r != Ordering::Greater,
            '>' => r == Ordering::Greater,
            'g' => r != Ordering::Less,
            _ => r == Ordering::Equal,
        };
        if !ok {
            return false;
        }
        if !c.v.pre.is_empty() && c.v.n == v.n {
            pre_ok = true;
        }
    }
    pre_ok
}

fn query(rest: &str, want_max: bool) -> Option<String> {
    let (rtext, list) = rest.split_once(" | ")?;
    let sets: Option<Vec<Vec<Cmp>>> = rtext.split("||").map(parse_set).collect();
    let Some(sets) = sets else {
        return Some("error: invalid range".into());
    };
    let mut found: Vec<(&str, Ver)> = Vec::new();
    for t in list.split_whitespace() {
        let Some(p) = parse_part(t, false) else {
            return Some(format!("error: invalid version {t}"));
        };
        if sets.iter().any(|s| sat_set(s, &p.v)) {
            found.push((t, p.v));
        }
    }
    let mut best: Option<&(&str, Ver)> = None;
    for f in &found {
        if best.map_or(true, |b| cmp_ver(&f.1, &b.1) == Ordering::Greater) {
            best = Some(f);
        }
    }
    Some(match best {
        None => "none".into(),
        Some(b) if want_max => b.0.into(),
        Some(_) => found.iter().map(|f| f.0).collect::<Vec<_>>().join(" "),
    })
}

fn run_line(line: &str) -> Option<String> {
    let line = line.trim();
    let (cmd, rest) = line.split_once(char::is_whitespace)?;
    match cmd {
        "cmp" => {
            let w: Vec<&str> = rest.split_whitespace().collect();
            let a = parse_part(w.first()?, false);
            let b = parse_part(w.get(1)?, false);
            let (Some(a), Some(b)) = (a, b) else {
                let bad = if parse_part(w[0], false).is_none() {
                    w[0]
                } else {
                    w[1]
                };
                return Some(format!("error: invalid version {bad}"));
            };
            Some(match cmp_ver(&a.v, &b.v) {
                Ordering::Less => "-1".into(),
                Ordering::Equal => "0".into(),
                Ordering::Greater => "1".into(),
            })
        }
        "sat" | "max" => query(&format!(" {rest}"), cmd == "max"),
        _ => None,
    }
}

fn main() {
    let mut input = String::new();
    if io::stdin().read_to_string(&mut input).is_err() {
        return;
    }
    for line in input.lines() {
        if let Some(out) = run_line(line) {
            println!("{out}");
        }
    }
}
