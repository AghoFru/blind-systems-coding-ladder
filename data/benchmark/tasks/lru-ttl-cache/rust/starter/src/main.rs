mod cache;
mod clock;
mod dump;
mod expiry;
mod heap;
mod list;
mod map;
mod parser;
mod stats;

use std::io::{Read, Write};

use cache::{Cache, SetOutcome};
use parser::{parse_line, Command};

const BAD_COMMAND: &str = "ERR bad command";

fn execute(cache: &mut Cache, command: Command, out: &mut Vec<String>) {
    match command {
        Command::Blank => {}
        Command::Cap { entries, bytes } => {
            cache.set_capacity(entries, bytes);
            out.push("OK".to_string());
        }
        Command::Tick(delta) => {
            cache.advance(delta);
            out.push("OK".to_string());
        }
        Command::Set { key, value, ttl } => match cache.set(&key, &value, ttl) {
            SetOutcome::Stored => out.push("OK".to_string()),
            SetOutcome::TooLarge => out.push("ERR too large".to_string()),
        },
        Command::Get(key) => match cache.get(&key) {
            Some(value) => out.push(format!("VALUE {}", value)),
            None => out.push("MISS".to_string()),
        },
        Command::Touch { key, ttl } => {
            let found = cache.touch(&key, ttl);
            out.push(if found { "OK" } else { "NOTFOUND" }.to_string());
        }
        Command::Del(key) => {
            let found = cache.del(&key);
            out.push(if found { "OK" } else { "NOTFOUND" }.to_string());
        }
        Command::Stats => {
            cache.reap();
            out.push(dump::stats_line(cache));
        }
        Command::Dump => {
            cache.reap();
            out.extend(dump::render(cache));
        }
    }
}

fn main() {
    let mut raw = Vec::new();
    if std::io::stdin().read_to_end(&mut raw).is_err() {
        return;
    }
    let text = String::from_utf8_lossy(&raw);
    let mut cache = Cache::new();
    let mut out: Vec<String> = Vec::new();
    for line in text.split('\n') {
        match parse_line(line) {
            Ok(command) => execute(&mut cache, command, &mut out),
            Err(_) => out.push(BAD_COMMAND.to_string()),
        }
    }
    let mut rendered = out.join("\n");
    if !out.is_empty() {
        rendered.push('\n');
    }
    let stdout = std::io::stdout();
    let mut handle = stdout.lock();
    let _ = handle.write_all(rendered.as_bytes());
    if let Err(reason) = cache.audit() {
        eprintln!("ERR invariant: {}", reason);
    }
}
