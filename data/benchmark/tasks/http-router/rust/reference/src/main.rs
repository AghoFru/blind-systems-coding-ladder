mod output;
mod path;
mod request;
mod table;
mod trie;

use request::{LineReader, Request};
use std::io::{Read, Write};
use trie::Trie;

fn respond(routes: &Trie, req: &Request) -> Vec<u8> {
    if !req.reason.is_empty() {
        return format!("400 {}", req.reason).into_bytes();
    }
    if !path::valid_percent(&req.path) {
        return b"400 bad percent-encoding".to_vec();
    }
    let (segs, norm) = path::normalize(&req.path);
    if norm != req.path {
        let mut out = b"301 Location: ".to_vec();
        out.extend_from_slice(&norm);
        return out;
    }
    let decoded: Vec<Vec<u8>> = segs.iter().map(|s| path::decode_segment(s)).collect();
    let method: &[u8] = if req.method == b"HEAD" {
        b"GET"
    } else {
        &req.method
    };
    if let Some(m) = routes.lookup(method, &decoded) {
        return output::format_match(&m);
    }
    let allowed = routes.matching_methods(&decoded);
    if allowed.is_empty() {
        return b"404".to_vec();
    }
    output::format_allow(allowed)
}

fn main() {
    let mut data = Vec::new();
    if std::io::stdin().read_to_end(&mut data).is_err() {
        std::process::exit(1);
    }
    let mut reader = LineReader::new(data);
    let mut routes = Trie::new();
    let mut out: Vec<u8> = Vec::new();
    for line in table::load_table(&mut reader, &mut routes) {
        out.extend_from_slice(line.as_bytes());
        out.push(b'\n');
    }
    while let Some(req) = reader.next_request() {
        out.extend_from_slice(&respond(&routes, &req));
        out.push(b'\n');
    }
    let stdout = std::io::stdout();
    let mut lock = stdout.lock();
    let _ = lock.write_all(&out);
}
