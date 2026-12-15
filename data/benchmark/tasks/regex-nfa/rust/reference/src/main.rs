mod compiler;
mod lexer;
mod parser;
mod sim;

use std::io::{Read, Write};

use compiler::{compile_regex, Inst};
use sim::Sim;

/// Compiled pattern state. The program borrows the AST, so main keeps both alive.
fn run_commands<'a>(lines: &mut std::slice::Iter<'a, &'a [u8]>, first: &'a [u8], out: &mut Vec<u8>) -> Option<&'a [u8]> {
    // Returns the next "pattern" line when the block ends, so the caller can continue.
    let ast = match parser::parse_regex(first) {
        Ok(a) => a,
        Err(e) => {
            out.extend_from_slice(format!("error: {} at {}\n", e.reason, e.pos).as_bytes());
            return skip_block(lines);
        }
    };
    let prog: Vec<Inst> = match compile_regex(&ast) {
        Ok(p) => p,
        Err(_) => {
            out.extend_from_slice(b"error: pattern too large at 0\n");
            return skip_block(lines);
        }
    };
    let mut sim = Sim::new(&prog);
    for &line in lines.by_ref() {
        let (word, arg) = split_line(line);
        match word {
            b"pattern" => return Some(arg),
            b"match" => out.extend_from_slice(if sim.full_match(arg) { b"yes\n" } else { b"no\n" }),
            b"search" => match sim.search(arg, 0) {
                Some((s, e)) => out.extend_from_slice(format!("found {} {}\n", s, e).as_bytes()),
                None => out.extend_from_slice(b"none\n"),
            },
            b"count" => out.extend_from_slice(format!("{}\n", sim.count(arg)).as_bytes()),
            _ => {}
        }
    }
    None
}

fn skip_block<'a>(lines: &mut std::slice::Iter<'a, &'a [u8]>) -> Option<&'a [u8]> {
    for &line in lines.by_ref() {
        let (word, arg) = split_line(line);
        if word == b"pattern" {
            return Some(arg);
        }
    }
    None
}

/// Splits a line into its command word and the argument after exactly one space.
fn split_line(line: &[u8]) -> (&[u8], &[u8]) {
    let w = line.iter().position(|&c| c == b' ').unwrap_or(line.len());
    let arg = if w < line.len() { &line[w + 1..] } else { &line[w..] };
    (&line[..w], arg)
}

fn main() {
    let mut input = Vec::new();
    std::io::stdin().read_to_end(&mut input).expect("read stdin");
    let mut lines: Vec<&[u8]> = input.split(|&c| c == b'\n').collect();
    if lines.last().map_or(false, |l| l.is_empty()) {
        lines.pop();
    }
    let mut out = Vec::new();
    let mut it = lines.iter();
    let mut pending = skip_block(&mut it);
    while let Some(pat) = pending {
        pending = run_commands(&mut it, pat, &mut out);
    }
    std::io::stdout().write_all(&out).expect("write stdout");
}
