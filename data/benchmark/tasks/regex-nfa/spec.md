# regex-nfa: a regex engine with linear-time matching

Write a command-line program that reads regular-expression tests from standard input and
writes one answer line per test command to standard output. The engine must simulate a
nondeterministic finite automaton (Thompson construction, all states advanced together).
Backtracking engines are too slow: the tests contain patterns such as `(a*)*b` and
`(a|aa)*c` on inputs of tens of thousands of bytes, and each test has a 10 s limit with
sanitizers enabled. Use only the standard library of your language. Do not use a regex
library (no Go `regexp`, no C++ `<regex>`, no POSIX `regex.h`, no Rust `regex` crate).

## Input

Standard input is a list of lines separated by `\n`. The last line may lack the `\n`.
Each line is a command word, then optionally one space, then an argument. The command word is
the longest prefix of the line without a space. The argument is everything after the first
space. It may contain further spaces and may be empty. Nothing is trimmed or unescaped.

| Command | Argument | Effect |
|---|---|---|
| `pattern` | a regular expression | Compile it. It becomes the current pattern. |
| `match` | a text | Whole-string match against the current pattern. |
| `search` | a text | Leftmost-longest match anywhere in the text. |
| `count` | a text | Number of non-overlapping leftmost-longest matches. |

Rules:

- A `pattern` line that is `pattern` with no space has the empty regex. A `match`, `search`,
  or `count` line without argument has the empty text.
- Lines with any other command word (including blank lines) are ignored and print nothing.
- A test command before the first `pattern`, or after a `pattern` that failed to compile,
  is ignored and prints nothing. It stays ignored until the next `pattern` line.
- Pattern and text bytes are ASCII (1 to 127) and never contain `\n`. Patterns are at most
  1000 bytes. Texts are at most 200000 bytes. Group nesting is at most 100 deep. Tests never
  expand to more than 20000 repeated atoms (for example `(a{100}){100}` is the largest).

## Output

- A successful `pattern` line prints nothing. A failed one prints `error: <reason> at <pos>`
  (see Errors) and nothing else.
- `match` prints `yes` or `no`.
- `search` prints `found S E` or `none`.
- `count` prints the number.

## Regex syntax

Bytes are matched as bytes. The grammar from lowest to highest precedence:

- Alternation: `r1|r2` matches what `r1` or `r2` matches. Either side may be empty.
- Concatenation: a sequence of repeated atoms. The empty sequence matches the empty string.
- Repetition (a postfix on one atom): `*` (0 or more), `+` (1 or more), `?` (0 or 1),
  `{m}` (exactly m), `{m,}` (m or more), `{m,n}` (m to n). `m` and `n` are decimal digits
  (leading zeros allowed), at most 100. `x{0}` matches only the empty string.
  Only the set of matched strings matters. There are no lazy or possessive forms.
- Atoms:
  - a literal byte: any byte other than the special bytes `\ . * + ? ( ) [ { | ^ $`.
    The bytes `]`, `}` and `-` are ordinary literals outside a class.
  - `.` any byte except `\n` (byte 10).
  - `( r )` a group. It only groups. There are no captures. `()` matches the empty string.
  - `[...]` a class, see below.
  - `^` matches the empty string only at text offset 0. `$` matches the empty string only at
    the end of the text (offset equal to the text length). They are assertions about the
    whole text, also during `search` and `count`. They may appear anywhere in a pattern
    (`a|^b`, `(^a)*`), but cannot be repeated.
  - Escapes: `\d` is `[0-9]`. `\w` is `[A-Za-z0-9_]`. `\s` is one of space, `\t`, `\n`,
    `\r`, form feed (12), vertical tab (11). `\t` is the tab byte, `\n` is byte 10.
    `\` followed by one of `\ . * + ? ( ) [ ] { } | ^ $ -` is that literal byte.
    Any other escape is an error. There are no `\D \W \S \b` and no back-references.

### Classes

`[abc]` matches one byte from the set. `[^abc]` matches one byte not in the set (any of
the 256 byte values, including `\n`). Items inside a class:

- a literal byte (any byte except `\` and `]`; `[`, `^` after the first position, `.`, `*`
  and so on are plain literals),
- an escape from the list above (`\]`, `\-`, `\\`, `\t`, `\n`, `\d`, `\w`, `\s`, ...),
- a range `a-z`, which is every byte from `a` to `z` inclusive.

The `-` rules: a `-` is a literal if it is the first item (right after `[` or `[^`) or if the
next byte is `]`. Otherwise it is a range operator. The item before it must be one single
byte (a literal byte or a byte escape such as `\t`, and not an item that already ended
a range, and not `\d \w \s`). The item after it must be one single byte (literal or byte
escape, not `\d \w \s`). The low byte must be at most the high byte.
Examples: `[a-c]`, `[-a]`, `[a-]`, `[^-x]`, `[+--]` (range from `+` to `-`), `[\d_]`.
A `]` directly after `[` or `[^` is an error (`empty class`), so write `\]` for a `]`.

## Matching semantics

Let the text have length `L`. A match is a pair `(S, E)` with `0 <= S <= E <= L` such that
the substring from `S` to `E` (end exclusive) is in the language of the regex, where `^` and
`$` are judged against the whole text (offset 0 and offset `L`), not against the substring.

- `match T`: `yes` if `(0, L)` is a match, else `no`.
- `search T`: among all matches, take the smallest `S`. Among the matches with that `S`,
  take the largest `E`. Print `found S E`. If there is no match, print `none`. This is
  leftmost-longest. It is not the leftmost-first rule of Perl-style engines:
  pattern `a|ab` on `ab` gives `found 0 2`.
- `count T`: set `p = 0` and `n = 0`. While `p <= L`: find the leftmost-longest match
  `(S, E)` with `S >= p`, judged against the whole text. If none exists, stop. Otherwise
  add 1 to `n`, and set `p = E` if `E > S`, or `p = S + 1` if the match is empty. Print `n`.
  An empty match directly after a non-empty one counts. For pattern `a*` on `baac` the
  matches are `(0,0)`, `(1,3)`, `(3,3)`, `(4,4)`, so the count is 4.

## Errors

A pattern is scanned left to right as a sequence of tokens. The first error found is reported
as `error: <reason> at <pos>`, where `<pos>` is the 0-based byte offset in the pattern line
argument. A token's own lexical error (`bad escape`, `trailing backslash`, `bad repeat`,
`repeat too large`, and the class errors) is found before any placement error of the same
token. `unmatched (` is found only at the end of the pattern, so any other error wins.

| Reason | When | `<pos>` |
|---|---|---|
| `nothing to repeat` | a `*`, `+`, `?`, or `{...}` that follows nothing: at the start of the pattern, after `(`, after `|`, after `^` or `$`, or directly after another repetition (`a**`, `a{2}+`) | the repetition byte (`{` for a counted repeat) |
| `unmatched (` | a `(` never closed | that `(` (the innermost unclosed one) |
| `unmatched )` | a `)` with no open `(` | that `)` |
| `unterminated class` | `[` without a closing `]` | the `[` |
| `empty class` | `[]` or `[^]` | the `[` |
| `bad range` | a bad `-` as defined under Classes | the `-` |
| `bad escape` | `\` followed by any other byte (letters, digits, ...) | the `\` |
| `trailing backslash` | `\` is the last byte of the pattern, or of a class body | the `\` |
| `bad repeat` | a `{` that is not `{m}`, `{m,}`, or `{m,n}` (`{`, `{x}`, `{,3}`, `{2`, `{2,x}`), or `{m,n}` with `m > n` (checked after `repeat too large`) | the `{` |
| `repeat too large` | `m` or `n` is greater than 100 | the `{` |

The scan order inside a class is left to right: for `[a-\q]` the `bad escape` at the `\`
comes first, and for `[z-a]` the `bad range` is at the `-`. A `-` whose next item is `\d`,
`\w` or `\s` is a `bad range` at the `-`.

## Examples

```text
pattern a(b|c)*d
match abcbd
match ad
match abx
search xxabcdyy
count abdacd
pattern a|ab
search ab
pattern a*
count baac
pattern (a
pattern [z-a]
match a
```

Output:

```text
yes
yes
no
found 2 6
2
found 0 2
4
error: unmatched ( at 0
error: bad range at 2
```

(The last `match a` is ignored because the pattern failed to compile.)

## Suggested module split

1. Lexer: turns the pattern bytes into tokens (byte sets for literals, `.`, classes and
   escapes, repetition bounds, operators, anchors) and reports lexical errors. Produce
   tokens on demand so errors come out in left-to-right order.
2. Parser: recursive descent (alternation, concatenation, repetition) building an AST.
3. Compiler: turns the AST into an NFA program (byte-set, split, jump, begin, end, match).
   Expand `x{m,n}` by copying the body.
4. Simulator: advance a list of threads over the text one byte at a time. Add a new thread
   per text position while searching, and keep the smallest start offset for each state.
   Track empty-transition closure with a visited mark per step (so `(a*)*` cannot loop).
5. Main: read all input, split into lines, dispatch commands, print answers.

Hint: for `search`, one pass over the text is enough if every thread remembers where it
started and, when two threads reach the same state, the one with the smaller start wins.
