use crate::bytes::{Res, Status};

fn nibble(c: u8) -> Option<u8> {
    match c {
        b'0'..=b'9' => Some(c - b'0'),
        b'a'..=b'f' => Some(c - b'a' + 10),
        b'A'..=b'F' => Some(c - b'A' + 10),
        _ => None,
    }
}

/// Decodes a hex string. The token "-" stands for empty data.
pub fn hex_decode(s: &[u8]) -> Res<Vec<u8>> {
    if s == b"-" {
        return Ok(Vec::new());
    }
    if s.len() % 2 != 0 {
        return Err(Status::OddHex);
    }
    let mut out = Vec::with_capacity(s.len() / 2);
    for pair in s.chunks(2) {
        let hi = nibble(pair[0]).ok_or(Status::BadHex)?;
        let lo = nibble(pair[1]).ok_or(Status::BadHex)?;
        out.push((hi << 4) | lo);
    }
    Ok(out)
}

/// Appends lowercase hex of data to out. Empty data becomes "-".
pub fn hex_encode(data: &[u8], out: &mut Vec<u8>) {
    const DIGITS: &[u8; 16] = b"0123456789abcdef";
    if data.is_empty() {
        out.push(b'-');
        return;
    }
    out.reserve(data.len() * 2);
    for &b in data {
        out.push(DIGITS[(b >> 4) as usize]);
        out.push(DIGITS[(b & 15) as usize]);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn round_trip() {
        let mut out = Vec::new();
        hex_encode(&[0, 255, 16], &mut out);
        assert_eq!(out, b"00ff10");
        assert_eq!(hex_decode(&out), Ok(vec![0, 255, 16]));
    }

    #[test]
    fn errors_and_empty() {
        assert_eq!(hex_decode(b"abc"), Err(Status::OddHex));
        assert_eq!(hex_decode(b"zz"), Err(Status::BadHex));
        assert_eq!(hex_decode(b"-"), Ok(Vec::new()));
    }
}
