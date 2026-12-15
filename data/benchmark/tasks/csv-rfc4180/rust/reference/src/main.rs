use std::io::{Read, Write};

fn escaped(v: &[u8]) -> Vec<u8> {
    let mut r = Vec::new();
    for &c in v {
        match c {
            b'\\' => r.extend_from_slice(b"\\\\"),
            b'\n' => r.extend_from_slice(b"\\n"),
            b'\r' => r.extend_from_slice(b"\\r"),
            b'\t' => r.extend_from_slice(b"\\t"),
            _ => r.push(c),
        }
    }
    r
}

struct Parser<'a> {
    d: &'a [u8],
    i: usize,
    line: usize,
    col: usize,
}

impl<'a> Parser<'a> {
    fn fail<T>(&self, msg: &str) -> Result<T, String> {
        Err(format!("error: line {} col {}: {}", self.line, self.col, msg))
    }

    fn at(&self, off: usize) -> Option<u8> {
        self.d.get(self.i + off).copied()
    }

    fn quoted(&mut self) -> Result<Vec<u8>, String> {
        let mut v = Vec::new();
        self.i += 1;
        self.col += 1;
        loop {
            let c = match self.at(0) {
                Some(c) => c,
                None => return self.fail("unterminated quoted field"),
            };
            if c == b'"' {
                if self.at(1) == Some(b'"') {
                    v.push(b'"');
                    self.i += 2;
                    self.col += 2;
                    continue;
                }
                self.i += 1;
                self.col += 1;
                break;
            }
            v.push(c);
            self.i += 1;
            if c == b'\n' {
                self.line += 1;
                self.col = 1;
            } else {
                self.col += 1;
            }
        }
        let ok = match self.at(0) {
            None | Some(b',') | Some(b'\n') => true,
            Some(b'\r') => self.at(1) == Some(b'\n'),
            _ => false,
        };
        if !ok {
            return self.fail("characters after closing quote");
        }
        Ok(v)
    }

    fn unquoted(&mut self) -> Result<Vec<u8>, String> {
        let mut v = Vec::new();
        while let Some(c) = self.at(0) {
            if c == b',' || c == b'\n' || c == b'\r' {
                break;
            }
            if c == b'"' {
                return self.fail("quote in unquoted field");
            }
            v.push(c);
            self.i += 1;
            self.col += 1;
        }
        if self.at(0) == Some(b'\r') && self.at(1) != Some(b'\n') {
            return self.fail("bare carriage return");
        }
        Ok(v)
    }

    fn record(&mut self, body: &mut Vec<u8>) -> Result<usize, String> {
        let mut nf = 0;
        loop {
            let v = if self.at(0) == Some(b'"') { self.quoted()? } else { self.unquoted()? };
            nf += 1;
            body.extend_from_slice(format!("  [{}] {}:", nf, v.len()).as_bytes());
            body.extend_from_slice(&escaped(&v));
            body.push(b'\n');
            match self.at(0) {
                Some(b',') => {
                    self.i += 1;
                    self.col += 1;
                }
                Some(c) => {
                    self.i += if c == b'\r' { 2 } else { 1 };
                    self.line += 1;
                    self.col = 1;
                    return Ok(nf);
                }
                None => return Ok(nf),
            }
        }
    }

    fn run(&mut self) -> Result<Vec<u8>, String> {
        let mut out = Vec::new();
        let (mut rec, mut total, mut first) = (0usize, 0usize, None);
        while self.i < self.d.len() {
            rec += 1;
            let mut body = Vec::new();
            let nf = self.record(&mut body)?;
            let expected = *first.get_or_insert(nf);
            if nf != expected {
                return Err(format!("error: record {} has {} fields, expected {}", rec, nf, expected));
            }
            total += nf;
            out.extend_from_slice(format!("record {} ({} fields)\n", rec, nf).as_bytes());
            out.extend_from_slice(&body);
        }
        out.extend_from_slice(format!("summary: {} records, {} fields", rec, total).as_bytes());
        Ok(out)
    }
}

fn main() {
    let mut input = Vec::new();
    std::io::stdin().read_to_end(&mut input).unwrap();
    let mut p = Parser { d: &input, i: 0, line: 1, col: 1 };
    let mut out = match p.run() {
        Ok(o) => o,
        Err(m) => m.into_bytes(),
    };
    out.push(b'\n');
    std::io::stdout().write_all(&out).unwrap();
}
