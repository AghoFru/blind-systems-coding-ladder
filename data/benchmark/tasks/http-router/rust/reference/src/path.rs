fn hex_value(c: u8) -> Option<u8> {
    match c {
        b'0'..=b'9' => Some(c - b'0'),
        b'a'..=b'f' => Some(c - b'a' + 10),
        b'A'..=b'F' => Some(c - b'A' + 10),
        _ => None,
    }
}

/// Checks that every `%` starts a valid escape that is not `%00`.
pub fn valid_percent(path: &[u8]) -> bool {
    let mut i = 0;
    while i < path.len() {
        if path[i] == b'%' {
            if i + 2 >= path.len() {
                return false;
            }
            match (hex_value(path[i + 1]), hex_value(path[i + 2])) {
                (Some(hi), Some(lo)) if hi * 16 + lo != 0 => {}
                _ => return false,
            }
            i += 2;
        }
        i += 1;
    }
    true
}

/// Expands `%XX` escapes. The input must have passed `valid_percent`.
pub fn decode_segment(seg: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(seg.len());
    let mut i = 0;
    while i < seg.len() {
        if seg[i] == b'%' {
            let hi = hex_value(seg[i + 1]).unwrap_or(0);
            let lo = hex_value(seg[i + 2]).unwrap_or(0);
            out.push(hi * 16 + lo);
            i += 3;
        } else {
            out.push(seg[i]);
            i += 1;
        }
    }
    out
}

/// Removes empty and `.` segments and resolves `..` on the raw path.
/// Returns the kept raw segments and the normalized path.
pub fn normalize(path: &[u8]) -> (Vec<Vec<u8>>, Vec<u8>) {
    let mut kept: Vec<Vec<u8>> = Vec::new();
    for seg in path.split(|&c| c == b'/') {
        match seg {
            b"" | b"." => {}
            b".." => {
                kept.pop();
            }
            _ => kept.push(seg.to_vec()),
        }
    }
    let mut norm = vec![b'/'];
    norm.extend(kept.join(&b'/'));
    (kept, norm)
}
