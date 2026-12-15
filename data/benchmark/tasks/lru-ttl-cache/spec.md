# lru-ttl-cache: codebase overview and issue

## Codebase overview

`lru-ttl-cache` is a small in-memory cache driven by commands on standard input. It limits the
number of entries and the number of bytes, evicts the least recently used entry when a limit is
exceeded, and supports per-entry time to live (TTL) on a logical clock that only moves when the
`tick` command runs. The program reads all of standard input, runs one command per line, prints
one result per command, and exits with code 0.

### Modules

Every module has a header (or the language equivalent) and one implementation file.

| Module | Role |
| --- | --- |
| `parser` | Splits a line on whitespace and turns it into a command. Wrong arity, bad numbers, or an unknown name give a bad command. |
| `clock` | The logical clock. Holds `now`, computes a deadline from a TTL, tells whether a deadline has passed, and gives the remaining time. |
| `list` | Intrusive doubly linked list of entries. The head is the most recently used (MRU) entry, the tail is the least recently used (LRU) entry. |
| `map` | Hand-written chained hash map from key to entry. It starts with 8 buckets and doubles when the load passes 3/4. |
| `heap` | Binary min-heap of `(deadline, key)` items, ordered by deadline and then by insertion order. |
| `cache` | The cache core: entries, byte accounting, the lookup helpers, the eviction loop, and an invariant audit that `main` runs at exit (it reports to standard error only). |
| `expiry` | The sweep that removes entries whose scheduled deadline has passed. |
| `stats` | The counters (hits, misses, evictions, expirations) and the `stats` line formatter. |
| `dump` | The formatter for the `dump` command. |
| `main` | Reads input, dispatches commands, prints results. |

### Commands

Tokens (keys and values) contain no whitespace. A key has 1 to 64 characters and a value has 1 to
256 characters. Numbers are decimal digits only, at most 10 digits, and at most 1000000000. Blank
lines produce no output. Any other malformed line prints `ERR bad command`.

The initial capacity is 8 entries and 256 bytes. The size of an entry is `len(key) + len(value)`.
The clock starts at 0. A TTL of 0 means the entry never expires. An entry with deadline `d` is
expired when `d <= now`.

| Command | Behavior | Output |
| --- | --- | --- |
| `cap N BYTES` | Set the limits (`N >= 1`, `BYTES >= 1`). Sweeps expired entries, then evicts LRU entries until both limits hold. | `OK` |
| `tick T` | Advance the clock by `T`. | `OK` |
| `set k v ttl` | Store the value as the MRU entry with deadline `now + ttl` (or none when `ttl` is 0). A new value replaces the old entry. If `len(k) + len(v)` is greater than the byte limit, nothing changes. Sweeps expired entries first and evicts LRU entries afterward until both limits hold. | `OK` or `ERR too large` |
| `get k` | Look up a live key. A hit makes the entry MRU and counts a hit. A missing or expired key counts a miss. An expired key is removed and counted as an expiration. | `VALUE <v>` or `MISS` |
| `touch k ttl` | Set a new deadline on a live key and make it MRU. | `OK` or `NOTFOUND` |
| `del k` | Remove a live key. An expired key is removed as an expiration and reported as not found. | `OK` or `NOTFOUND` |
| `stats` | Sweeps expired entries, then prints the counters. | `hits=H misses=M evictions=E expirations=X entries=N bytes=B` |
| `dump` | Sweeps expired entries, then prints one line per entry from MRU to LRU. | `key=value ttl=R` per entry, or `(empty)` |

In `dump`, `R` is the time left (`deadline - now`), or `-` when the entry has no deadline.
`get`, `touch`, and `del` only check the key they use. `set`, `cap`, `stats`, and `dump` sweep the
whole cache.

### Build and run

The program takes no arguments. Example, with `ttl` shown by `dump`:

```text
set a 1 10
tick 4
dump
```

prints

```text
OK
OK
a=1 ttl=6
```

## Issue: entries disappear while their TTL has not run out

A user stores session tokens with a short TTL and refreshes them by writing the key again with a
longer TTL. After the original short TTL has passed, the refreshed entry vanishes from `stats`
and `dump`, and the `expirations` counter goes up, even though the new deadline is far away.
`get` on the same key still returns the value if it runs before the next `stats`, `dump`, `set`,
or `cap` command, so the problem looks random. `touch` with a longer TTL shows the same problem.

### Reproduction

Input:

```text
set session abc 5
tick 3
set session xyz 100
tick 4
stats
get session
dump
```

Actual output:

```text
OK
OK
OK
OK
hits=0 misses=0 evictions=0 expirations=1 entries=0 bytes=0
MISS
(empty)
```

Expected output:

```text
OK
OK
OK
OK
hits=0 misses=0 evictions=0 expirations=0 entries=1 bytes=10
VALUE xyz
session=xyz ttl=96
```

The entry `session` was refreshed at time 3 with a deadline of 103. At time 7 it must still be
live, and nothing has expired.

Fix the defect. Keep the output format and all other behavior unchanged.
