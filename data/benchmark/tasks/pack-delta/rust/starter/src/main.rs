mod bytes;
mod checksum;
mod commands;
mod delta_apply;
mod delta_encode;
mod delta_format;
mod hex;
mod pack;
mod resolver;
mod store;
mod varint;

use std::io::{Read, Write};

fn main() {
    let mut input = Vec::new();
    if std::io::stdin().read_to_end(&mut input).is_err() {
        std::process::exit(1);
    }
    let out = commands::run_script(&input);
    let mut stdout = std::io::stdout().lock();
    if stdout.write_all(&out).and_then(|_| stdout.flush()).is_err() {
        std::process::exit(1);
    }
}
