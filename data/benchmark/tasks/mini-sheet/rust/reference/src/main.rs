mod eval;
mod lexer;
mod parser;
mod store;

use std::io::{Read, Write};

use eval::Evaluator;
use store::{Cell, Content, Sheet};

fn is_blank(b: u8) -> bool {
    b == b' ' || b == b'\t'
}

fn trim_start(s: &[u8]) -> &[u8] {
    &s[s.iter().take_while(|b| is_blank(**b)).count()..]
}

fn trim_end(s: &[u8]) -> &[u8] {
    &s[..s.len() - s.iter().rev().take_while(|b| is_blank(**b)).count()]
}

/// The text after `set REF`, without surrounding blanks. Interior bytes stay as written.
fn set_content(line: &[u8]) -> &[u8] {
    let after_name = trim_start(&trim_start(line)[3..]);
    let ref_len = after_name
        .iter()
        .position(|b| is_blank(*b))
        .unwrap_or(after_name.len());
    trim_end(trim_start(&after_name[ref_len..]))
}

struct Session {
    sheet: Sheet,
    // Rebuilt lazily so a run of `get` commands shares one cycle search.
    evaluator: Option<Evaluator>,
    out: Vec<u8>,
}

impl Session {
    fn line(&mut self, line: &[u8]) {
        let words: Vec<&[u8]> = line
            .split(|b| is_blank(*b))
            .filter(|w| !w.is_empty())
            .collect();
        let Some(&name) = words.first() else {
            return;
        };
        match name {
            b"set" => self.set(line, &words),
            b"get" | b"clear" | b"print" if words.len() == 2 => self.query(name, words[1]),
            _ => self.error(b"error: command"),
        }
    }

    fn error(&mut self, message: &[u8]) {
        self.out.extend_from_slice(message);
        self.out.push(b'\n');
    }

    fn set(&mut self, line: &[u8], words: &[&[u8]]) {
        let Some(&ref_text) = words.get(1) else {
            return self.error(b"error: command");
        };
        let Some(cell) = Cell::parse(ref_text) else {
            return self.error(b"error: ref");
        };
        match Content::parse(set_content(line)) {
            Some(content) => {
                self.sheet.set(cell, Some(content));
                self.evaluator = None;
            }
            None => {
                let mut message = b"error: parse ".to_vec();
                message.extend_from_slice(ref_text);
                self.error(&message);
            }
        }
    }

    fn query(&mut self, name: &[u8], arg: &[u8]) {
        match name {
            b"get" => match Cell::parse(arg) {
                Some(cell) => {
                    let text = self.display(cell);
                    self.out.extend_from_slice(&text);
                    self.out.push(b'\n');
                }
                None => self.error(b"error: ref"),
            },
            b"clear" => match Cell::parse(arg) {
                Some(cell) => {
                    self.sheet.set(cell, None);
                    self.evaluator = None;
                }
                None => self.error(b"error: ref"),
            },
            _ => self.print(arg),
        }
    }

    fn print(&mut self, arg: &[u8]) {
        let mut parts = arg.split(|b| *b == b':');
        let corners = (parts.next(), parts.next(), parts.next());
        let (Some(a), Some(b), None) = corners else {
            return self.error(b"error: ref");
        };
        let (Some(a), Some(b)) = (Cell::parse(a), Cell::parse(b)) else {
            return self.error(b"error: ref");
        };
        for row in store::rows(a, b) {
            let texts: Vec<Vec<u8>> = row.map(|cell| self.display(cell)).collect();
            self.out.extend(texts.join(&b'\t'));
            self.out.push(b'\n');
        }
    }

    fn display(&mut self, cell: Cell) -> Vec<u8> {
        let sheet = &self.sheet;
        let evaluator = self.evaluator.get_or_insert_with(|| Evaluator::new(sheet));
        evaluator.display(sheet, cell)
    }
}

fn run(input: &[u8]) -> Vec<u8> {
    let mut session = Session {
        sheet: Sheet::new(),
        evaluator: None,
        out: Vec::new(),
    };
    for raw in input.split(|b| *b == b'\n') {
        session.line(raw.strip_suffix(b"\r").unwrap_or(raw));
    }
    session.out
}

fn main() {
    let mut input = Vec::new();
    std::io::stdin()
        .read_to_end(&mut input)
        .expect("read stdin");
    // Formula nesting and long dependency chains recurse deeply.
    let worker = std::thread::Builder::new()
        .stack_size(256 << 20)
        .spawn(move || run(&input))
        .expect("spawn worker");
    let out = worker.join().expect("worker panicked");
    std::io::stdout().write_all(&out).expect("write stdout");
}
