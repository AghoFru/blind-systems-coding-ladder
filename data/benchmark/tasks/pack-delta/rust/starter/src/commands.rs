use crate::bytes::{Reader, Res, Status, MAX_BUFFER_BYTES};
use crate::checksum::{adler32, crc32};
use crate::delta_apply::{delta_apply, delta_list_ops};
use crate::delta_encode::delta_encode;
use crate::hex::{hex_decode, hex_encode};
use crate::pack::Pack;
use crate::resolver::{resolve_depth, resolve_object, resolve_verify};
use crate::store::Store;
use crate::varint::{varint_decode, varint_encode};

const MAX_ARGS: usize = 12;

struct Ctx {
    store: Store,
    pack: Pack,
    out: Vec<u8>,
}

type Handler = fn(&mut Ctx, &[&str]) -> Res<()>;

fn parse_u32(s: &str) -> Res<u32> {
    if s.is_empty() || s.len() > 10 {
        return Err(Status::BadArgs);
    }
    let mut v: u64 = 0;
    for c in s.bytes() {
        if !c.is_ascii_digit() {
            return Err(Status::BadArgs);
        }
        v = v * 10 + u64::from(c - b'0');
    }
    u32::try_from(v).map_err(|_| Status::BadArgs)
}

/// A reference is either @name for a stored buffer or hex data ("-" is empty).
fn resolve_ref(ctx: &Ctx, tok: &str) -> Res<Vec<u8>> {
    if let Some(name) = tok.strip_prefix('@') {
        return ctx.store.get(name).cloned().ok_or(Status::UnknownBuf);
    }
    hex_decode(tok.as_bytes())
}

fn say(ctx: &mut Ctx, text: &str) {
    ctx.out.extend_from_slice(text.as_bytes());
}

fn say_hex(ctx: &mut Ctx, data: &[u8]) {
    hex_encode(data, &mut ctx.out);
    ctx.out.push(b'\n');
}

fn need_args(argv: &[&str], n: usize) -> Res<()> {
    if argv.len() == n {
        Ok(())
    } else {
        Err(Status::BadArgs)
    }
}

fn sum_line(data: &[u8]) -> String {
    format!(
        "len={} adler={:08x} crc={:08x}\n",
        data.len(),
        adler32(data),
        crc32(data)
    )
}

fn cmd_gen(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 4)?;
    let len = parse_u32(argv[2])?;
    let seed = parse_u32(argv[3])?;
    ctx.store.gen(argv[1], len, seed)?;
    say(ctx, &format!("ok {} {}\n", argv[1], len));
    Ok(())
}

fn cmd_cat(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    if argv.len() < 3 {
        return Err(Status::BadArgs);
    }
    let mut all: Vec<u8> = Vec::new();
    for tok in &argv[2..] {
        let part = resolve_ref(ctx, tok)?;
        all.extend_from_slice(&part);
        if all.len() > MAX_BUFFER_BYTES {
            return Err(Status::TooLarge);
        }
    }
    ctx.store.put(argv[1], &all)?;
    say(ctx, &format!("ok {} {}\n", argv[1], all.len()));
    Ok(())
}

fn cmd_slice(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 5)?;
    let off = parse_u32(argv[3])? as usize;
    let len = parse_u32(argv[4])? as usize;
    let src = resolve_ref(ctx, argv[2])?;
    if off + len > src.len() {
        return Err(Status::BadArgs);
    }
    ctx.store.put(argv[1], &src[off..off + len])?;
    say(ctx, &format!("ok {} {}\n", argv[1], len));
    Ok(())
}

fn cmd_flip(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 5)?;
    let pos = parse_u32(argv[3])? as usize;
    let mask = parse_u32(argv[4])?;
    if mask > 255 {
        return Err(Status::BadArgs);
    }
    let mut src = resolve_ref(ctx, argv[2])?;
    if pos >= src.len() {
        return Err(Status::BadArgs);
    }
    src[pos] ^= mask as u8;
    ctx.store.put(argv[1], &src)?;
    say(ctx, &format!("ok {} {}\n", argv[1], src.len()));
    Ok(())
}

fn cmd_sum(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 2)?;
    let data = resolve_ref(ctx, argv[1])?;
    say(ctx, &sum_line(&data));
    Ok(())
}

fn cmd_varint_enc(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 2)?;
    let v = parse_u32(argv[1])?;
    let mut b = Vec::new();
    varint_encode(&mut b, v);
    say_hex(ctx, &b);
    Ok(())
}

fn cmd_varint_dec(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 2)?;
    let b = resolve_ref(ctx, argv[1])?;
    let mut r = Reader::new(&b);
    let v = varint_decode(&mut r)?;
    say(ctx, &format!("value={} used={}\n", v, r.position()));
    Ok(())
}

/// Reads the two buffers named by argv[a] and argv[b].
fn load_pair(ctx: &Ctx, argv: &[&str], a: usize, b: usize) -> Res<(Vec<u8>, Vec<u8>)> {
    let x = resolve_ref(ctx, argv[a])?;
    let y = resolve_ref(ctx, argv[b])?;
    Ok((x, y))
}

fn cmd_delta(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 3)?;
    let (a, b) = load_pair(ctx, argv, 1, 2)?;
    let mut d = Vec::new();
    delta_encode(&a, &b, &mut d)?;
    say_hex(ctx, &d);
    Ok(())
}

fn cmd_delta_to(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 4)?;
    let (a, b) = load_pair(ctx, argv, 2, 3)?;
    let mut d = Vec::new();
    delta_encode(&a, &b, &mut d)?;
    ctx.store.put(argv[1], &d)?;
    say(ctx, &format!("ok {} {}\n", argv[1], d.len()));
    Ok(())
}

fn apply_common(ctx: &mut Ctx, argv: &[&str], summary: bool) -> Res<()> {
    let (a, d) = load_pair(ctx, argv, 1, 2)?;
    let out = delta_apply(&a, &d)?;
    if summary {
        say(ctx, &sum_line(&out));
    } else {
        say_hex(ctx, &out);
    }
    Ok(())
}

fn cmd_apply(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 3)?;
    apply_common(ctx, argv, false)
}

fn cmd_apply_sum(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 3)?;
    apply_common(ctx, argv, true)
}

fn cmd_roundtrip(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 3)?;
    let (a, b) = load_pair(ctx, argv, 1, 2)?;
    let mut d = Vec::new();
    delta_encode(&a, &b, &mut d)?;
    let out = delta_apply(&a, &d)?;
    let verdict = if out == b { "ok" } else { "mismatch" };
    say(ctx, &format!("{} delta={}\n", verdict, d.len()));
    Ok(())
}

fn cmd_ops(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 2)?;
    let d = resolve_ref(ctx, argv[1])?;
    delta_list_ops(&d, &mut ctx.out)
}

fn cmd_pack_add(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    if argv.len() < 4 {
        return Err(Status::BadArgs);
    }
    if argv[2] == "raw" && argv.len() == 4 {
        let data = resolve_ref(ctx, argv[3])?;
        ctx.pack.add_raw(argv[1], &data)?;
    } else if argv[2] == "delta" && argv.len() == 5 {
        let data = resolve_ref(ctx, argv[4])?;
        ctx.pack.add_delta(argv[1], argv[3], &data)?;
    } else {
        return Err(Status::BadArgs);
    }
    say(ctx, &format!("ok {}\n", argv[1]));
    Ok(())
}

fn pack_lookup(ctx: &Ctx, argv: &[&str]) -> Res<usize> {
    need_args(argv, 2)?;
    ctx.pack.find(argv[1]).ok_or(Status::UnknownId)
}

fn cmd_pack_get(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    let idx = pack_lookup(ctx, argv)?;
    let out = resolve_object(&ctx.pack, idx)?;
    say_hex(ctx, &out);
    Ok(())
}

fn cmd_pack_sum(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    let idx = pack_lookup(ctx, argv)?;
    let out = resolve_object(&ctx.pack, idx)?;
    say(ctx, &sum_line(&out));
    Ok(())
}

fn cmd_pack_depth(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    let idx = pack_lookup(ctx, argv)?;
    let depth = resolve_depth(&ctx.pack, idx);
    say(ctx, &format!("depth={}\n", depth));
    Ok(())
}

fn cmd_pack_verify(ctx: &mut Ctx, argv: &[&str]) -> Res<()> {
    need_args(argv, 1)?;
    match resolve_verify(&ctx.pack) {
        Ok(()) => {
            let n = ctx.pack.objs.len();
            say(ctx, &format!("ok {}\n", n));
        }
        Err((bad, st)) => {
            let line = format!("error: {}: {}\n", ctx.pack.objs[bad].id, st);
            say(ctx, &line);
        }
    }
    Ok(())
}

const COMMANDS: &[(&str, Handler)] = &[
    ("gen", cmd_gen),
    ("cat", cmd_cat),
    ("slice", cmd_slice),
    ("flip", cmd_flip),
    ("sum", cmd_sum),
    ("varint-enc", cmd_varint_enc),
    ("varint-dec", cmd_varint_dec),
    ("delta", cmd_delta),
    ("delta-to", cmd_delta_to),
    ("apply", cmd_apply),
    ("apply-sum", cmd_apply_sum),
    ("roundtrip", cmd_roundtrip),
    ("ops", cmd_ops),
    ("pack-add", cmd_pack_add),
    ("pack-get", cmd_pack_get),
    ("pack-sum", cmd_pack_sum),
    ("pack-depth", cmd_pack_depth),
    ("pack-verify", cmd_pack_verify),
];

fn run_line(ctx: &mut Ctx, line: &str) {
    let argv: Vec<&str> = line
        .split([' ', '\t', '\r'])
        .filter(|t| !t.is_empty())
        .collect();
    if argv.len() > MAX_ARGS {
        say(ctx, &format!("error: {}\n", Status::BadArgs));
        return;
    }
    if argv.is_empty() {
        return;
    }
    let Some((_, handler)) = COMMANDS.iter().find(|(name, _)| *name == argv[0]) else {
        say(ctx, &format!("error: {}\n", Status::UnknownCmd));
        return;
    };
    if let Err(st) = handler(ctx, &argv) {
        say(ctx, &format!("error: {}\n", st));
    }
}

/// Runs every line of input and returns the text output.
pub fn run_script(input: &[u8]) -> Vec<u8> {
    let mut ctx = Ctx {
        store: Store::new(),
        pack: Pack::new(),
        out: Vec::new(),
    };
    for raw in input.split(|&c| c == b'\n') {
        let line = String::from_utf8_lossy(raw);
        run_line(&mut ctx, &line);
    }
    ctx.out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn run(text: &str) -> String {
        String::from_utf8(run_script(text.as_bytes())).unwrap()
    }

    #[test]
    fn small_script() {
        assert_eq!(
            run("varint-enc 300\nbogus\n"),
            "ac02\nerror: unknown command\n"
        );
        assert_eq!(run("sum -\n"), "len=0 adler=00000001 crc=00000000\n");
    }

    #[test]
    fn pack_flow() {
        let out = run("pack-add r raw 616263\npack-get r\npack-depth r\npack-verify\n");
        assert_eq!(out, "ok r\n616263\ndepth=0\nok 1\n");
    }

    #[test]
    fn parse_numbers() {
        assert_eq!(parse_u32("4294967295"), Ok(u32::MAX));
        assert_eq!(parse_u32("4294967296"), Err(Status::BadArgs));
        assert_eq!(parse_u32("1x"), Err(Status::BadArgs));
    }
}
