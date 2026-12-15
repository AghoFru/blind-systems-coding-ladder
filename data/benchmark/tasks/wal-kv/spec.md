# wal-kv: key-value store with a write-ahead log

Write a command-line program. It reads all of standard input and runs one command per line
against an in-memory key-value store. The store keeps a write-ahead log (WAL) as a byte
buffer in memory. The program reads no files. It writes one or more output lines per command
(see the tables) and exits with code 0.

## Input

- Split the input at the byte `\n`. A final line without `\n` counts as a line.
- Split each line into tokens at runs of spaces (byte 0x20). Ignore leading and trailing
  spaces. A line with no tokens is blank and produces no output.
- Keys and values are non-empty byte strings. They contain no space and no `\n`. A key or
  value has at most 1000 bytes. A line has at most 10000 bytes. The log never exceeds
  10 MB. All tokens are ASCII in the tests, but treat them as bytes.
- The first token is the command name. It is case-sensitive.

## Log record format

The log is a sequence of records. All integers are unsigned and little-endian (LE).
`crc` is the CRC-32 (IEEE 802.3, reflected, polynomial 0xEDB88320, initial value 0xFFFFFFFF,
final XOR 0xFFFFFFFF, so that CRC-32 of the ASCII bytes `123456789` is 0xCBF43926) of all
bytes of the record that come before the `crc` field. The `crc` field is 4 bytes, LE.

| Type byte | Name   | Layout                                                          | Size       |
|-----------|--------|-----------------------------------------------------------------|------------|
| 1         | PUT    | type, klen (u32), vlen (u32), key bytes, value bytes, crc       | 13+klen+vlen |
| 2         | DEL    | type, klen (u32), key bytes, crc                                | 9+klen     |
| 3         | BEGIN  | type, crc                                                       | 5          |
| 4         | COMMIT | type, crc                                                       | 5          |
| 5         | ABORT  | type, crc                                                       | 5          |

Example: `put a b` on an empty log appends the 15 bytes
`01 01000000 01000000 61 62 crc` where `crc` is the CRC-32 of the first 11 bytes.

## State

The store has a committed map from key to value, the log, and an optional active transaction.
Inside a transaction, commands see the committed map plus the writes made in the
transaction (reads see the transaction's own writes). Keys compare as byte strings
(unsigned bytes, shorter prefix first).

## Commands and output

Every successful write command prints `ok`. A command that fails prints one error line and
changes nothing (it appends nothing to the log). Write commands append their records to the
log immediately, also inside a transaction.

| Command | Effect | Output |
|---|---|---|
| `put K V` | Outside a transaction: append one PUT record and set K to V. Inside: append one PUT record and set K to V in the transaction's view only. | `ok` |
| `del K` | Same as put, with one DEL record. The key need not exist. | `ok` |
| `begin` | Append a BEGIN record and start a transaction. | `ok` |
| `commit` | Append a COMMIT record. The transaction's writes become committed. | `ok` |
| `abort` | Append an ABORT record. The transaction's writes are discarded. | `ok` |
| `get K` | Read K (in the transaction's view if one is active). | `K=V` or `K not found` |
| `scan` or `scan P` | All entries whose key starts with the bytes P (all entries if P is absent), in key order, in the transaction's view. | one `K=V` line per entry, or the line `(none)` if there are no entries |
| `logsize` | Print the current length of the log in bytes. | `logsize N` |
| `corrupt OFFSET` | Replace the log byte at OFFSET (0-based) with its bitwise complement (XOR 0xFF). Memory state does not change. Fails if OFFSET is not smaller than the log length. | `ok` |
| `crash N` | Truncate the log to its first N bytes (keep it all if N is at least the length). Then discard all memory state, including any active transaction, and run recovery (below) on the log. | `recovered keys=K size=S` |
| `checkpoint` | Replace the log with a compact log of the committed state (below). Memory state does not change. | `ok` |

`N` and `OFFSET` are decimal numbers: 1 to 9 ASCII digits (leading zeros allowed).

### Errors

Check in this order: the command name, then the argument count and syntax, then state.

| Condition | Output |
|---|---|
| Unknown command name | `error: unknown command` |
| Wrong number of arguments, or a number that is not 1 to 9 digits | `error: bad arguments` |
| `begin` while a transaction is active | `error: transaction already active` |
| `commit` or `abort` with no active transaction | `error: no active transaction` |
| `checkpoint` while a transaction is active | `error: transaction active` |
| `corrupt OFFSET` with OFFSET at least the log length | `error: offset out of range` |

Argument counts: `put` 2, `del` 1, `get` 1, `corrupt` 1, `crash` 1, `scan` 0 or 1, and
`begin commit abort checkpoint logsize` 0. `crash` is allowed inside a transaction.

## Recovery

Recovery starts with an empty store and replays the log from offset 0, record by record.
At each offset it reads one record. The record is **valid** if all of these hold:

1. The type byte is 1 to 5.
2. All bytes of the record (the size follows from the type and the length fields) lie inside the
   log. A record that runs past the end of the log is torn.
3. The stored `crc` equals the CRC-32 of the record's earlier bytes.
4. The record fits the transaction state: BEGIN only with no open transaction, COMMIT and
   ABORT only with an open transaction. PUT and DEL are valid in both states.

Replay stops at the first offset where there is no more data or the record is not valid.
Replay applies records like the live commands do: PUT and DEL outside a transaction change the
committed map at once. BEGIN opens a transaction, PUT and DEL inside it change only the
transaction's view, COMMIT makes the view the committed map, ABORT discards the view.

After replay, recovery truncates the log to the end of the last record at which no
transaction was open (offset 0 if there is none). So a transaction that is open when replay
stops (no COMMIT or ABORT was read) is dropped, with its records, and only whole earlier
work stays in the log. The recovered store has no active transaction. The `crash` command
prints `recovered keys=K size=S`, where K is the number of keys in the committed map and S
is the log length after truncation.

## Checkpoint

`checkpoint` replaces the log with this: if the committed map is empty, the empty log.
Otherwise a BEGIN record, one PUT record for every key in key order, and a COMMIT record.
It does not read the old log, so it also repairs a corrupted log.

## Examples

```
put a 1
put b 2
logsize
get a
get c
scan
crash 15
get a
get b
```
prints
```
ok
ok
logsize 30
a=1
c not found
a=1
b=2
recovered keys=1 size=15
a=1
b not found
```
(`put a 1` is 15 bytes; `crash 15` keeps the first record only.)

```
begin
put x 1
crash 1000
scan
```
prints `ok`, `ok`, `recovered keys=0 size=0`, `(none)`: the open transaction is dropped
and the log is truncated to offset 0.

## Suggested module split

- `crc32`: the CRC-32 function.
- `record`: encode PUT, DEL and marker records into bytes. Decode one record at an offset.
- `wal`: the log byte buffer (append, size, truncate, flip a byte) and recovery replay.
- `store`: committed map plus the transaction view (begin, commit, abort, put, del, get, scan).
- `commands`: line parsing, validation, dispatch and output. `main` reads stdin and calls it.
