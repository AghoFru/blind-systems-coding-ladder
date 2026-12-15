use crate::errors::{new_error, ErrKind, SqlError, SqlResult};

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum TokKind {
    Ident,
    Int,
    Str,
    Symbol,
    Semi,
}

/// One lexical unit. Identifiers and keywords are lower-cased. String tokens hold the
/// unescaped contents without the quotes.
#[derive(Debug, Clone)]
pub struct Token {
    pub kind: TokKind,
    pub text: String,
    pub int: i64,
}

const MAX_INT_DIGITS: usize = 18;

/// All text is kept as one char per input byte so that byte order, byte lengths and
/// invalid UTF-8 behave exactly like raw bytes.
pub fn text_from_bytes(bytes: &[u8]) -> String {
    bytes.iter().map(|&b| char::from(b)).collect()
}

fn is_letter(c: u8) -> bool {
    c == b'_' || c.is_ascii_alphabetic()
}

fn is_digit(c: u8) -> bool {
    c.is_ascii_digit()
}

fn is_space(c: u8) -> bool {
    matches!(c, b' ' | b'\t' | b'\n' | b'\r')
}

fn token(kind: TokKind, text: String) -> Token {
    Token { kind, text, int: 0 }
}

/// Converts the whole input into tokens. On a lexical error it returns the tokens read so
/// far together with the error.
pub fn tokenize(src: &[u8]) -> (Vec<Token>, Option<SqlError>) {
    let mut toks = Vec::new();
    let mut i = 0;
    while i < src.len() {
        let c = src[i];
        if is_space(c) {
            i += 1;
        } else if c == b'-' && src.get(i + 1) == Some(&b'-') {
            while i < src.len() && src[i] != b'\n' {
                i += 1;
            }
        } else if is_letter(c) {
            let start = i;
            while i < src.len() && (is_letter(src[i]) || is_digit(src[i])) {
                i += 1;
            }
            let word = text_from_bytes(&src[start..i]).to_ascii_lowercase();
            toks.push(token(TokKind::Ident, word));
        } else if is_digit(c) {
            let start = i;
            let mut n: i64 = 0;
            while i < src.len() && is_digit(src[i]) {
                n = n.wrapping_mul(10).wrapping_add(i64::from(src[i] - b'0'));
                i += 1;
                if i - start > MAX_INT_DIGITS {
                    return (toks, Some(new_error(ErrKind::Syntax, "integer literal too large")));
                }
            }
            let text = text_from_bytes(&src[start..i]);
            toks.push(Token { kind: TokKind::Int, text, int: n });
        } else if c == b'\'' {
            match lex_string(src, i) {
                Ok((text, next)) => {
                    toks.push(token(TokKind::Str, text));
                    i = next;
                }
                Err(e) => return (toks, Some(e)),
            }
        } else if c == b';' {
            toks.push(token(TokKind::Semi, ";".to_string()));
            i += 1;
        } else if let Some((sym, width)) = lex_symbol(src, i) {
            toks.push(token(TokKind::Symbol, sym));
            i += width;
        } else {
            let mut buf = [0u8; 4];
            let shown = char::from(c).encode_utf8(&mut buf);
            let msg = format!("unexpected character '{}'", text_from_bytes(shown.as_bytes()));
            return (toks, Some(new_error(ErrKind::Syntax, msg)));
        }
    }
    (toks, None)
}

/// Reads a quoted string starting at src[start]. A doubled quote stands for one quote
/// character. It returns the contents and the index after the closing quote.
fn lex_string(src: &[u8], start: usize) -> SqlResult<(String, usize)> {
    let mut buf = Vec::new();
    let mut i = start + 1;
    while i < src.len() {
        if src[i] == b'\'' {
            if src.get(i + 1) == Some(&b'\'') {
                buf.push(b'\'');
                i += 2;
                continue;
            }
            return Ok((text_from_bytes(&buf), i + 1));
        }
        buf.push(src[i]);
        i += 1;
    }
    Err(new_error(ErrKind::Syntax, "unterminated string literal"))
}

/// Recognizes operators and punctuation. It returns the normalized symbol and its width in
/// bytes, or None when the byte starts no symbol.
fn lex_symbol(src: &[u8], i: usize) -> Option<(String, usize)> {
    if let Some(&next) = src.get(i + 1) {
        match (src[i], next) {
            (b'<', b'=') => return Some(("<=".to_string(), 2)),
            (b'>', b'=') => return Some((">=".to_string(), 2)),
            (b'<', b'>') => return Some(("<>".to_string(), 2)),
            (b'!', b'=') => return Some(("<>".to_string(), 2)),
            _ => {}
        }
    }
    if b"(),*+-/%=<>".contains(&src[i]) {
        return Some((char::from(src[i]).to_string(), 1));
    }
    None
}
