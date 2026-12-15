use std::cmp::Ordering;

pub const MAX_INT_VALUE: i64 = 1_000_000_000;

/// Reports whether c separates tokens on an input line.
fn is_space(c: u8) -> bool {
    c == b' ' || c == b'\t' || c == b'\r' || c == b'\n'
}

/// Removes everything from the first '#' onward.
pub fn strip_comment(line: &str) -> &str {
    match line.find('#') {
        Some(i) => &line[..i],
        None => line,
    }
}

/// Splits a line on runs of whitespace.
pub fn split_fields(line: &str) -> Vec<&str> {
    let bytes = line.as_bytes();
    let mut out = Vec::new();
    let mut start: Option<usize> = None;
    for (i, &c) in bytes.iter().enumerate() {
        if is_space(c) {
            if let Some(s) = start {
                out.push(&line[s..i]);
                start = None;
            }
        } else if start.is_none() {
            start = Some(i);
        }
    }
    if let Some(s) = start {
        out.push(&line[s..]);
    }
    out
}

/// Splits on commas and keeps empty items so callers can reject them.
pub fn split_list(s: &str) -> Vec<&str> {
    let bytes = s.as_bytes();
    let mut out = Vec::new();
    let mut start = 0;
    for i in 0..=bytes.len() {
        if i == bytes.len() || bytes[i] == b',' {
            out.push(&s[start..i]);
            start = i + 1;
        }
    }
    out
}

/// Splits "key<sep>value" at the first separator.
pub fn split_pair(s: &str, sep: u8) -> Option<(&str, &str)> {
    let bytes = s.as_bytes();
    for (i, &c) in bytes.iter().enumerate() {
        if c == sep {
            return Some((&s[..i], &s[i + 1..]));
        }
    }
    None
}

/// Parses an optionally signed decimal integer with a bounded magnitude.
pub fn parse_int(s: &str) -> Option<i64> {
    let bytes = s.as_bytes();
    if bytes.is_empty() {
        return None;
    }
    let mut neg = false;
    let mut i = 0;
    if bytes[0] == b'-' {
        neg = true;
        i = 1;
    }
    if i >= bytes.len() {
        return None;
    }
    let mut v: i64 = 0;
    while i < bytes.len() {
        let c = bytes[i];
        if !c.is_ascii_digit() {
            return None;
        }
        v = v * 10 + i64::from(c - b'0');
        if v > MAX_INT_VALUE {
            return None;
        }
        i += 1;
    }
    if neg {
        v = -v;
    }
    Some(v)
}

/// Reports whether c may appear in a job or resource name.
fn is_name_char(c: u8) -> bool {
    if c.is_ascii_alphanumeric() {
        return true;
    }
    c == b'_' || c == b'-' || c == b'.'
}

/// Reports whether s is a non-empty identifier.
pub fn valid_name(s: &str) -> bool {
    if s.is_empty() {
        return false;
    }
    s.bytes().all(is_name_char)
}

/// Orders strings bytewise.
pub fn compare_strings(a: &str, b: &str) -> Ordering {
    let (x, y) = (a.as_bytes(), b.as_bytes());
    let n = x.len().min(y.len());
    for i in 0..n {
        if x[i] != y[i] {
            return x[i].cmp(&y[i]);
        }
    }
    x.len().cmp(&y.len())
}

/// Builds a parse error that carries the 1-based input line.
pub fn line_error(line: usize, msg: String) -> String {
    format!("line {}: {}", line, msg)
}
