use crate::trie::Match;

const HEX_DIGITS: &[u8; 16] = b"0123456789abcdef";

/// Writes control bytes, space, DEL and backslash as `\xHH`.
fn escape_value(value: &[u8], out: &mut Vec<u8>) {
    for &c in value {
        if c <= 0x20 || c == 0x7f || c == b'\\' {
            out.extend_from_slice(b"\\x");
            out.push(HEX_DIGITS[usize::from(c >> 4)]);
            out.push(HEX_DIGITS[usize::from(c & 15)]);
        } else {
            out.push(c);
        }
    }
}

pub fn format_match(m: &Match) -> Vec<u8> {
    let mut out = b"200 ".to_vec();
    out.extend_from_slice(&m.handler);
    for (name, value) in &m.params {
        out.push(b' ');
        out.extend_from_slice(name);
        out.push(b'=');
        escape_value(value, &mut out);
    }
    out
}

pub fn format_allow(mut methods: Vec<Vec<u8>>) -> Vec<u8> {
    if methods.iter().any(|m| m == b"GET") {
        methods.push(b"HEAD".to_vec());
    }
    methods.sort();
    let mut out = b"405 Allow: ".to_vec();
    out.extend_from_slice(&methods.join(&b", "[..]));
    out
}
