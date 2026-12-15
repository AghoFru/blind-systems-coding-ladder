use std::io::Write;

use crate::record::RecType;
use crate::store::Store;
use crate::wal::Wal;

#[derive(Default)]
pub struct Session {
    wal: Wal,
    store: Store,
}

fn tokenize(line: &[u8]) -> Vec<&[u8]> {
    line.split(|&b| b == b' ').filter(|t| !t.is_empty()).collect()
}

/// Parses 1 to 9 ASCII digits.
fn parse_number(s: &[u8]) -> Option<usize> {
    if s.is_empty() || s.len() > 9 || !s.iter().all(|c| c.is_ascii_digit()) {
        return None;
    }
    Some(s.iter().fold(0usize, |acc, &c| acc * 10 + (c - b'0') as usize))
}

impl Session {
    /// Runs one command line (no newline) and appends its output lines to `out`.
    pub fn run_line(&mut self, line: &[u8], out: &mut Vec<u8>) {
        let tok = tokenize(line);
        if tok.is_empty() {
            return;
        }
        let args = &tok[1..];
        let name = tok[0];
        let num = if args.len() == 1 { parse_number(args[0]) } else { None };
        match (name, args.len()) {
            (b"put", 2) => {
                self.wal.log_put(args[0], args[1]);
                self.store.put(args[0], args[1]);
                say(out, b"ok");
            }
            (b"del", 1) => {
                self.wal.log_del(args[0]);
                self.store.del(args[0]);
                say(out, b"ok");
            }
            (b"get", 1) => self.cmd_get(args[0], out),
            (b"scan", 0) | (b"scan", 1) => self.cmd_scan(args.first().copied(), out),
            (b"logsize", 0) => say(out, format!("logsize {}", self.wal.size()).as_bytes()),
            (b"begin", 0) => self.cmd_txn(RecType::Begin, out),
            (b"commit", 0) => self.cmd_txn(RecType::Commit, out),
            (b"abort", 0) => self.cmd_txn(RecType::Abort, out),
            (b"checkpoint", 0) => self.cmd_checkpoint(out),
            (b"crash", 1) if num.is_some() => self.cmd_crash(num.unwrap_or(0), out),
            (b"corrupt", 1) if num.is_some() => {
                if self.wal.flip(num.unwrap_or(0)) {
                    say(out, b"ok");
                } else {
                    say(out, b"error: offset out of range");
                }
            }
            (
                b"put" | b"del" | b"get" | b"scan" | b"logsize" | b"crash" | b"begin" | b"commit"
                | b"abort" | b"checkpoint" | b"corrupt",
                _,
            ) => say(out, b"error: bad arguments"),
            _ => say(out, b"error: unknown command"),
        }
    }

    fn cmd_get(&self, key: &[u8], out: &mut Vec<u8>) {
        let mut line = key.to_vec();
        match self.store.get(key) {
            Some(v) => {
                line.push(b'=');
                line.extend_from_slice(v);
            }
            None => line.extend_from_slice(b" not found"),
        }
        say(out, &line);
    }

    fn cmd_scan(&self, prefix: Option<&[u8]>, out: &mut Vec<u8>) {
        let prefix = prefix.unwrap_or(b"");
        let mut any = false;
        for (k, v) in self.store.visible() {
            if k.starts_with(prefix) {
                let mut line = k.clone();
                line.push(b'=');
                line.extend_from_slice(v);
                say(out, &line);
                any = true;
            }
        }
        if !any {
            say(out, b"(none)");
        }
    }

    fn cmd_txn(&mut self, t: RecType, out: &mut Vec<u8>) {
        match (t, self.store.in_txn()) {
            (RecType::Begin, true) => return say(out, b"error: transaction already active"),
            (RecType::Begin, false) => self.store.begin(),
            (_, false) => return say(out, b"error: no active transaction"),
            (RecType::Commit, true) => self.store.commit(),
            (_, true) => self.store.abort(),
        }
        self.wal.log_marker(t);
        say(out, b"ok");
    }

    fn cmd_crash(&mut self, n: usize, out: &mut Vec<u8>) {
        self.wal.truncate(n);
        self.wal.recover(&mut self.store);
        let text = format!(
            "recovered keys={} size={}",
            self.store.committed().len(),
            self.wal.size()
        );
        say(out, text.as_bytes());
    }

    fn cmd_checkpoint(&mut self, out: &mut Vec<u8>) {
        if self.store.in_txn() {
            return say(out, b"error: transaction active");
        }
        self.wal.checkpoint(&self.store);
        say(out, b"ok");
    }
}

fn say(out: &mut Vec<u8>, text: &[u8]) {
    let _ = out.write_all(text);
    out.push(b'\n');
}
