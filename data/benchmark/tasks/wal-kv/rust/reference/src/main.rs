mod commands;
mod crc32;
mod record;
mod store;
mod wal;

use std::io::{Read, Write};

fn main() {
    let mut input = Vec::new();
    std::io::stdin().read_to_end(&mut input).expect("read stdin");
    let mut session = commands::Session::default();
    let mut out = Vec::new();
    for line in input.split(|&b| b == b'\n') {
        session.run_line(line, &mut out);
    }
    std::io::stdout().write_all(&out).expect("write stdout");
}
