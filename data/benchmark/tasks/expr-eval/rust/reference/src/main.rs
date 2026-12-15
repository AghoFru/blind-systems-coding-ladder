use std::io::{Read, Write};

#[derive(Clone, Copy, PartialEq)]
enum Ev {
    Ok,
    DivZero,
    Overflow,
}

struct Parser<'a> {
    s: &'a [u8],
    pos: usize,
    syn_col: usize, // 0 means no syntax error
    ev: Ev,
}

impl<'a> Parser<'a> {
    fn syntax_error(&mut self) {
        if self.syn_col == 0 {
            self.syn_col = self.pos + 1;
        }
    }

    fn eval_error(&mut self, kind: Ev) {
        if self.ev == Ev::Ok {
            self.ev = kind;
        }
    }

    fn peek(&mut self) -> Option<u8> {
        while self.pos < self.s.len() && (self.s[self.pos] == b' ' || self.s[self.pos] == b'\t') {
            self.pos += 1;
        }
        self.s.get(self.pos).copied()
    }

    fn number(&mut self) -> i64 {
        let mut v: i64 = 0;
        let mut too_big = false;
        while self.pos < self.s.len() && self.s[self.pos].is_ascii_digit() {
            let d = (self.s[self.pos] - b'0') as i64;
            self.pos += 1;
            if too_big {
                continue;
            }
            if v > (i64::MAX - d) / 10 {
                too_big = true;
            } else {
                v = v * 10 + d;
            }
        }
        if too_big {
            self.eval_error(Ev::Overflow);
        }
        v
    }

    fn unary(&mut self) -> i64 {
        match self.peek() {
            Some(c @ (b'-' | b'+')) => {
                self.pos += 1;
                let v = self.unary();
                if c == b'-' && self.syn_col == 0 && self.ev == Ev::Ok {
                    return match v.checked_neg() {
                        Some(n) => n,
                        None => {
                            self.eval_error(Ev::Overflow);
                            0
                        }
                    };
                }
                v
            }
            Some(b'(') => {
                self.pos += 1;
                let v = self.expr();
                if self.syn_col == 0 {
                    if self.peek() == Some(b')') {
                        self.pos += 1;
                    } else {
                        self.syntax_error();
                    }
                }
                v
            }
            Some(c) if c.is_ascii_digit() => self.number(),
            _ => {
                self.syntax_error();
                0
            }
        }
    }

    fn apply(&mut self, op: u8, a: i64, b: i64) -> i64 {
        if self.ev != Ev::Ok {
            return 0;
        }
        let r = match op {
            b'+' => a.checked_add(b),
            b'-' => a.checked_sub(b),
            b'*' => a.checked_mul(b),
            _ if b == 0 => {
                self.eval_error(Ev::DivZero);
                return 0;
            }
            b'/' => a.checked_div(b),
            _ => Some(a.checked_rem(b).unwrap_or(0)),
        };
        r.unwrap_or_else(|| {
            self.eval_error(Ev::Overflow);
            0
        })
    }

    fn binary(&mut self, ops: &[u8], next: fn(&mut Self) -> i64) -> i64 {
        let mut v = next(self);
        loop {
            match self.peek() {
                Some(c) if self.syn_col == 0 && ops.contains(&c) => {
                    self.pos += 1;
                    let rhs = next(self);
                    v = self.apply(c, v, rhs);
                }
                _ => return v,
            }
        }
    }

    fn term(&mut self) -> i64 {
        self.binary(b"*/%", Self::unary)
    }

    fn expr(&mut self) -> i64 {
        self.binary(b"+-", Self::term)
    }
}

fn eval_line(line: &[u8]) -> Option<String> {
    let mut p = Parser { s: line, pos: 0, syn_col: 0, ev: Ev::Ok };
    p.peek()?;
    let v = p.expr();
    if p.syn_col == 0 && p.peek().is_some() {
        p.syntax_error();
    }
    Some(if p.syn_col != 0 {
        format!("error: syntax at column {}", p.syn_col)
    } else {
        match p.ev {
            Ev::DivZero => "error: division by zero".to_string(),
            Ev::Overflow => "error: overflow".to_string(),
            Ev::Ok => v.to_string(),
        }
    })
}

fn main() {
    let mut input = Vec::new();
    std::io::stdin().read_to_end(&mut input).expect("read stdin");
    let mut out = String::new();
    for line in input.split(|&b| b == b'\n') {
        if let Some(r) = eval_line(line) {
            out.push_str(&r);
            out.push('\n');
        }
    }
    std::io::stdout().write_all(out.as_bytes()).expect("write stdout");
}
