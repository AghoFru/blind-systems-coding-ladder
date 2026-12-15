use crate::store::Cell;

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Sym {
    Plus,
    Minus,
    Star,
    Slash,
    LParen,
    RParen,
    Comma,
    Colon,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum FuncName {
    Sum,
    Min,
    Max,
    Count,
    If,
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Token {
    Num(i64),
    /// `None` is a well-formed word such as `A100` that names no cell (value `#REF!`).
    Ref(Option<Cell>),
    Func(FuncName),
    Sym(Sym),
}

/// Returns `None` when the text cannot be tokenized.
pub fn lex(src: &[u8]) -> Option<Vec<Token>> {
    let mut tokens = Vec::new();
    let mut i = 0;
    while i < src.len() {
        let c = src[i];
        let next = src.get(i + 1).copied();
        if c == b' ' || c == b'\t' {
            i += 1;
        } else if c.is_ascii_alphanumeric() {
            let end = src[i..]
                .iter()
                .position(|b| !b.is_ascii_alphanumeric())
                .map_or(src.len(), |p| i + p);
            tokens.push(classify(&src[i..end])?);
            i = end;
        } else {
            let (sym, len) = match (c, next) {
                (b'<', Some(b'>')) => (Sym::Ne, 2),
                (b'<', Some(b'=')) => (Sym::Le, 2),
                (b'>', Some(b'=')) => (Sym::Ge, 2),
                (b'<', _) => (Sym::Lt, 1),
                (b'>', _) => (Sym::Gt, 1),
                (b'=', _) => (Sym::Eq, 1),
                (b'+', _) => (Sym::Plus, 1),
                (b'-', _) => (Sym::Minus, 1),
                (b'*', _) => (Sym::Star, 1),
                (b'/', _) => (Sym::Slash, 1),
                (b'(', _) => (Sym::LParen, 1),
                (b')', _) => (Sym::RParen, 1),
                (b',', _) => (Sym::Comma, 1),
                (b':', _) => (Sym::Colon, 1),
                _ => return None,
            };
            tokens.push(Token::Sym(sym));
            i += len;
        }
    }
    Some(tokens)
}

fn classify(word: &[u8]) -> Option<Token> {
    if word.iter().all(u8::is_ascii_digit) {
        let mut n: i64 = 0;
        for d in word {
            n = n.checked_mul(10)?.checked_add(i64::from(d - b'0'))?;
        }
        return Some(Token::Num(n));
    }
    let func = match word {
        b"SUM" => Some(FuncName::Sum),
        b"MIN" => Some(FuncName::Min),
        b"MAX" => Some(FuncName::Max),
        b"COUNT" => Some(FuncName::Count),
        b"IF" => Some(FuncName::If),
        _ => None,
    };
    if let Some(f) = func {
        return Some(Token::Func(f));
    }
    if word.len() > 1 && word[0].is_ascii_uppercase() && word[1..].iter().all(u8::is_ascii_digit) {
        return Some(Token::Ref(Cell::parse(word)));
    }
    None
}
