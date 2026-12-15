# pack-delta

You joined a small project, `packtool`, that reads commands from standard input and writes
the answers to standard output. It implements a git-style binary delta format, a delta
encoder and applier, and a pack container with delta chains. The project exists in the same
form in C, C++, Rust, and Go. Fix the issue at the end of this file in the language you were
given. Do not change the command language or the output format.

## Program contract

The program reads all of standard input and processes it line by line. Blank lines are
ignored. Tokens are separated by spaces or tabs. A line has at most 12 tokens. Each command
prints its result on stdout. A failing command prints `error: <message>` and the program goes
on with the next line. The exit code is always 0.

## Source layout

| Module | Role |
|---|---|
| `bytes` | `Status` codes and their messages, a growable byte buffer, a bounds-checked reader |
| `hex` | Hex decode and encode. The token `-` stands for empty data |
| `varint` | LEB128 codec for 32-bit values (at most 5 bytes) |
| `checksum` | Adler-32, CRC-32, and the FNV-1a block hash used by the encoder |
| `delta_format` | Delta header and op encoding and decoding |
| `delta_encode` | Block-matching delta encoder |
| `delta_apply` | Delta applier with validation, and the op lister |
| `pack` | Pack container: objects, ids, base references |
| `resolver` | Resolves delta chains, computes depth, verifies a pack |
| `store` | Named buffers and the `gen` generator |
| `commands` | Command parsing and dispatch |
| `main` | Reads stdin and writes stdout |

## Formats

Hex is lowercase on output. Input accepts both cases. Empty data is written as `-`.

A delta is two varints, the source size and the target size, followed by ops until the end
of the data.

- Copy op: the command byte has bit 0x80 set. Bits 0x01, 0x02, 0x04, 0x08 say that an offset
  byte follows for byte 0, 1, 2, 3 of the offset (little endian). Bits 0x10, 0x20, 0x40 say
  that a size byte follows for byte 0, 1, 2 of the size. The offset bytes come first. A
  missing byte is zero. A size field of 0 means a copy of 0x10000 bytes (65536).
- Insert op: a command byte from 1 to 127 followed by that many literal bytes.
- The command byte 0 is reserved and is an error.

The applier checks, in this order for each op: the op is complete, the output stays within
the target size, and a copy stays within the source. At the end the output length must equal
the target size. It also checks the source length against the header first.

The encoder indexes the source in blocks of 16 bytes at offsets that are multiples of 16.
The block hash is FNV-1a (32 bit) over the 16 bytes, with 4096 buckets. For each target
position it looks at up to 16 candidates of the bucket (lowest offset first), extends each
match forward up to 65536 bytes, and takes the longest match (the lowest offset on a tie).
A match shorter than 16 bytes is not used. Unmatched bytes become insert ops of at most 127
bytes. The encoder output is deterministic.

A pack holds objects with an id (1 to 32 characters from `A-Za-z0-9_-`). A raw object keeps
its bytes. A delta object keeps a delta and a base id. Adding a delta checks that the base
exists and that the delta source size equals the size of the base content. It does not apply
the delta. Resolving walks the chain of bases (at most 50 links) down to a raw object and
applies the deltas from the root up to the requested object.

## Commands

References in the commands below are either hex data, or `@name` for a named buffer. Buffers
are at most 4 MiB. At most 64 named buffers exist.

| Command | Output |
|---|---|
| `gen <name> <len> <seed>` | `ok <name> <len>`. Stores `len` bytes from xorshift32 (state is the seed, 0 is treated as 1. Each step is `x ^= x << 13; x ^= x >> 17; x ^= x << 5`, the byte is `(x >> 8) & 0xff`) |
| `cat <name> <ref>...` | `ok <name> <len>`. Concatenates |
| `slice <name> <ref> <off> <len>` | `ok <name> <len>` |
| `flip <name> <ref> <pos> <mask>` | `ok <name> <len>`. XOR of one byte |
| `sum <ref>` | `len=<n> adler=<8 hex> crc=<8 hex>` |
| `varint-enc <n>` / `varint-dec <ref>` | hex, or `value=<n> used=<bytes>` |
| `delta <src> <dst>` | hex of the delta |
| `delta-to <name> <src> <dst>` | `ok <name> <len>`. Stores the delta |
| `apply <src> <delta>` | hex of the result |
| `apply-sum <src> <delta>` | `len=.. adler=.. crc=..` of the result |
| `roundtrip <src> <dst>` | `ok delta=<len>` if applying the encoder's delta gives `dst`, else `mismatch delta=<len>` |
| `ops <delta>` | `header src=<n> dst=<n>` and then one line per op: `copy off=<n> size=<n>` or `insert len=<n>` |
| `pack-add <id> raw <ref>` | `ok <id>` |
| `pack-add <id> delta <baseid> <ref>` | `ok <id>` |
| `pack-get <id>` | hex of the resolved content |
| `pack-sum <id>` | `len=.. adler=.. crc=..` of the resolved content |
| `pack-depth <id>` | `depth=<n>` |
| `pack-verify` | `ok <count>`, or `error: <id>: <message>` for the first object that fails to resolve to its recorded size |

Error messages: `odd hex length`, `invalid hex digit`, `truncated varint`, `varint overflow`,
`unexpected end of data`, `source size mismatch`, `target size mismatch`,
`copy out of range`, `reserved opcode`, `output exceeds target size`, `duplicate id`,
`unknown base`, `unknown id`, `chain too deep`, `base size mismatch`, `too large`,
`bad arguments`, `unknown command`, `unknown buffer`, `bad name`.

## Issue: delta of a large unchanged region does not round-trip

The `delta` command produces a delta, but `apply` rejects it when the source and the target
share a long run of identical bytes. The same deltas fail when they are stored in a pack.
Small inputs work. Deltas written by other tools that copy 64 KiB also fail.

Reproduction:

```text
gen a 70000 5
cat b @a @a
roundtrip @a @b
delta-to d @a @b
ops @d
apply-sum @a @d
sum @b
```

Actual output:

```text
ok a 70000
ok b 140000
error: target size mismatch
ok d 16
header src=70000 dst=140000
copy off=0 size=32768
copy off=65536 size=4464
copy off=0 size=32768
copy off=65536 size=4464
error: target size mismatch
len=140000 adler=c117aac4 crc=215fed80
```

Expected output:

```text
ok a 70000
ok b 140000
ok delta=16
ok d 16
header src=70000 dst=140000
copy off=0 size=65536
copy off=65536 size=4464
copy off=0 size=65536
copy off=65536 size=4464
len=140000 adler=c117aac4 crc=215fed80
```

The delta bytes themselves are correct (16 bytes, and an independent decoder accepts them).
Inputs where no single copy is 65536 bytes long are not affected. Fix the program so that the
reproduction prints the expected output and the other behavior stays as described above.
