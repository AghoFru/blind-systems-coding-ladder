const MAX_REPEAT: u32 = 100;
const SATURATE: u32 = 1000;

#[derive(Clone, Copy)]
pub struct ByteSet {
    bits: [u8; 32],
}

impl ByteSet {
    pub fn new() -> ByteSet {
        ByteSet { bits: [0; 32] }
    }

    pub fn add(&mut self, c: u8) {
        self.bits[(c >> 3) as usize] |= 1u8 << (c & 7);
    }

    pub fn has(&self, c: u8) -> bool {
        (self.bits[(c >> 3) as usize] >> (c & 7)) & 1 == 1
    }

    fn add_range(&mut self, lo: u8, hi: u8) {
        for c in lo..=hi {
            self.add(c);
        }
    }

    fn invert(&mut self) {
        for b in self.bits.iter_mut() {
            *b = !*b;
        }
    }
}

#[derive(Debug)]
pub struct ReError {
    pub reason: &'static str,
    pub pos: usize,
}

fn fail<T>(reason: &'static str, pos: usize) -> Result<T, ReError> {
    Err(ReError { reason, pos })
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum TokKind {
    Set,
    Star,
    Plus,
    Quest,
    Repeat,
    Pipe,
    LParen,
    RParen,
    Bol,
    Eol,
    End,
}

#[derive(Clone, Copy)]
pub struct Token {
    pub kind: TokKind,
    pub pos: usize,
    pub set: ByteSet,
    pub min: u32,
    pub max: Option<u32>,
}

pub struct Lexer<'a> {
    src: &'a [u8],
    pos: usize,
}

fn is_class_escape(c: u8) -> bool {
    c == b'd' || c == b'w' || c == b's'
}

fn add_class_escape(s: &mut ByteSet, e: u8) {
    match e {
        b'd' => s.add_range(b'0', b'9'),
        b'w' => {
            s.add_range(b'0', b'9');
            s.add_range(b'a', b'z');
            s.add_range(b'A', b'Z');
            s.add(b'_');
        }
        _ => {
            for &c in b" \t\n\r\x0c\x0b" {
                s.add(c);
            }
        }
    }
}

/// Byte denoted by a backslash escape that names a single byte.
fn escape_byte(e: u8) -> Option<u8> {
    match e {
        b't' => Some(b'\t'),
        b'n' => Some(b'\n'),
        _ if b"\\.*+?()[]{}|^$-".contains(&e) => Some(e),
        _ => None,
    }
}

impl<'a> Lexer<'a> {
    pub fn new(src: &'a [u8]) -> Lexer<'a> {
        Lexer { src, pos: 0 }
    }

    fn token(&self, kind: TokKind, pos: usize) -> Token {
        Token { kind, pos, set: ByteSet::new(), min: 0, max: None }
    }

    fn simple(&mut self, kind: TokKind) -> Result<Token, ReError> {
        let t = self.token(kind, self.pos);
        self.pos += 1;
        Ok(t)
    }

    fn lex_escape(&mut self) -> Result<Token, ReError> {
        let at = self.pos;
        if at + 1 >= self.src.len() {
            return fail("trailing backslash", at);
        }
        let e = self.src[at + 1];
        let mut t = self.token(TokKind::Set, at);
        if is_class_escape(e) {
            add_class_escape(&mut t.set, e);
        } else {
            match escape_byte(e) {
                Some(b) => t.set.add(b),
                None => return fail("bad escape", at),
            }
        }
        self.pos = at + 2;
        Ok(t)
    }

    /// Reads a decimal number at *i, saturating. None if there is no digit.
    fn read_number(&self, i: &mut usize) -> Option<u32> {
        if *i >= self.src.len() || !self.src[*i].is_ascii_digit() {
            return None;
        }
        let mut v: u32 = 0;
        while *i < self.src.len() && self.src[*i].is_ascii_digit() {
            v = (v * 10 + u32::from(self.src[*i] - b'0')).min(SATURATE);
            *i += 1;
        }
        Some(v)
    }

    fn lex_repeat(&mut self) -> Result<Token, ReError> {
        let at = self.pos;
        let mut i = at + 1;
        let lo = match self.read_number(&mut i) {
            Some(v) => v,
            None => return fail("bad repeat", at),
        };
        let mut hi = Some(lo);
        if i < self.src.len() && self.src[i] == b',' {
            i += 1;
            hi = self.read_number(&mut i);
        }
        if i >= self.src.len() || self.src[i] != b'}' {
            return fail("bad repeat", at);
        }
        i += 1;
        if lo > MAX_REPEAT || hi.map_or(false, |h| h > MAX_REPEAT) {
            return fail("repeat too large", at);
        }
        if hi.map_or(false, |h| lo > h) {
            return fail("bad repeat", at);
        }
        let mut t = self.token(TokKind::Repeat, at);
        t.min = lo;
        t.max = hi;
        self.pos = i;
        Ok(t)
    }

    /// Reads one range endpoint at *i.
    fn class_endpoint(&self, i: &mut usize, op: usize) -> Result<u8, ReError> {
        if self.src[*i] != b'\\' {
            *i += 1;
            return Ok(self.src[*i - 1]);
        }
        if *i + 1 >= self.src.len() {
            return fail("trailing backslash", *i);
        }
        let e = self.src[*i + 1];
        if is_class_escape(e) {
            return fail("bad range", op);
        }
        match escape_byte(e) {
            Some(b) => {
                *i += 2;
                Ok(b)
            }
            None => fail("bad escape", *i),
        }
    }

    fn lex_class(&mut self) -> Result<Token, ReError> {
        let start = self.pos;
        let n = self.src.len();
        let mut i = start + 1;
        let mut t = self.token(TokKind::Set, start);
        let mut negate = false;
        if i < n && self.src[i] == b'^' {
            negate = true;
            i += 1;
        }
        if i < n && self.src[i] == b']' {
            return fail("empty class", start);
        }
        let mut first = true;
        let mut prev: Option<u8> = None; // previous item when it is a single byte
        loop {
            if i >= n {
                return fail("unterminated class", start);
            }
            let c = self.src[i];
            if c == b']' {
                i += 1;
                break;
            }
            let last = i + 1 < n && self.src[i + 1] == b']';
            if c == b'-' && !first && !last {
                let op = i;
                let lo = match prev {
                    Some(p) => p,
                    None => return fail("bad range", op),
                };
                i += 1;
                if i >= n {
                    return fail("unterminated class", start);
                }
                let hi = self.class_endpoint(&mut i, op)?;
                if lo > hi {
                    return fail("bad range", op);
                }
                t.set.add_range(lo, hi);
                prev = None;
                continue;
            }
            first = false;
            if c != b'\\' {
                t.set.add(c);
                prev = Some(c);
                i += 1;
                continue;
            }
            if i + 1 >= n {
                return fail("trailing backslash", i);
            }
            let e = self.src[i + 1];
            if is_class_escape(e) {
                add_class_escape(&mut t.set, e);
                prev = None;
            } else {
                match escape_byte(e) {
                    Some(b) => {
                        t.set.add(b);
                        prev = Some(b);
                    }
                    None => return fail("bad escape", i),
                }
            }
            i += 2;
        }
        if negate {
            t.set.invert();
        }
        self.pos = i;
        Ok(t)
    }

    pub fn next_token(&mut self) -> Result<Token, ReError> {
        if self.pos >= self.src.len() {
            return Ok(self.token(TokKind::End, self.pos));
        }
        let c = self.src[self.pos];
        match c {
            b'*' => self.simple(TokKind::Star),
            b'+' => self.simple(TokKind::Plus),
            b'?' => self.simple(TokKind::Quest),
            b'|' => self.simple(TokKind::Pipe),
            b'(' => self.simple(TokKind::LParen),
            b')' => self.simple(TokKind::RParen),
            b'^' => self.simple(TokKind::Bol),
            b'$' => self.simple(TokKind::Eol),
            b'{' => self.lex_repeat(),
            b'[' => self.lex_class(),
            b'\\' => self.lex_escape(),
            b'.' => {
                let mut t = self.token(TokKind::Set, self.pos);
                t.set.add_range(0, 255);
                t.set.bits[(b'\n' >> 3) as usize] &= !(1u8 << (b'\n' & 7));
                self.pos += 1;
                Ok(t)
            }
            _ => {
                let mut t = self.token(TokKind::Set, self.pos);
                t.set.add(c);
                self.pos += 1;
                Ok(t)
            }
        }
    }
}
