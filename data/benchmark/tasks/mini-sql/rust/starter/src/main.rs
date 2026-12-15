mod ast;
mod errors;
mod eval;
mod exec;
mod format;
mod group;
mod lexer;
mod parser;
mod sort;
mod storage;
mod value;

use std::io::{Read, Write};

use exec::execute;
use format::format_result;
use lexer::{tokenize, TokKind, Token};
use parser::parse_statement;
use storage::Database;

/// Cuts the token stream at semicolons. The second result holds the tokens after the last
/// semicolon.
fn split_statements(toks: &[Token]) -> (Vec<&[Token]>, &[Token]) {
    let mut stmts = Vec::new();
    let mut start = 0;
    for (i, t) in toks.iter().enumerate() {
        if t.kind == TokKind::Semi {
            if i > start {
                stmts.push(&toks[start..i]);
            }
            start = i + 1;
        }
    }
    (stmts, &toks[start..])
}

/// Appends a text to the output, mapping each char back to the byte it stands for.
fn emit(out: &mut Vec<u8>, text: &str) {
    out.extend(text.chars().map(|c| u8::try_from(u32::from(c)).unwrap_or(b'?')));
    out.push(b'\n');
}

fn run_statement(db: &mut Database, toks: &[Token], out: &mut Vec<u8>) {
    let result = parse_statement(toks).and_then(|st| execute(db, &st));
    match result {
        Ok(res) => emit(out, &format_result(&res)),
        Err(e) => emit(out, &format!("error: {}", e.msg)),
    }
}

fn run() -> i32 {
    let mut src = Vec::new();
    if let Err(e) = std::io::stdin().read_to_end(&mut src) {
        eprintln!("cannot read input: {e}");
        return 1;
    }
    let (toks, lex_err) = tokenize(&src);
    let (stmts, rest) = split_statements(&toks);
    let mut db = Database::new();
    let mut out = Vec::new();
    for s in stmts {
        run_statement(&mut db, s, &mut out);
    }
    if let Some(e) = lex_err {
        emit(&mut out, &format!("error: {}", e.msg));
    } else if !rest.is_empty() {
        emit(&mut out, "error: incomplete statement");
    }
    let mut stdout = std::io::stdout().lock();
    if stdout.write_all(&out).and_then(|()| stdout.flush()).is_err() {
        return 1;
    }
    0
}

fn main() {
    // Deeply nested expressions recurse deeply, so run on a thread with a large stack.
    let worker = std::thread::Builder::new().stack_size(1 << 30).spawn(run);
    let code = match worker {
        Ok(handle) => handle.join().unwrap_or(1),
        Err(_) => run(),
    };
    std::process::exit(code);
}
