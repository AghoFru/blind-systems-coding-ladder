# semver-range

Write a command-line program that reads commands from standard input and answers each command
with one line on standard output. It implements Semantic Versioning 2.0.0 precedence and
npm-style version ranges. The program exits with code 0.

## Input

Standard input is a list of lines. Ignore leading and trailing whitespace on a line. Skip a
line that is empty after this. Whitespace means spaces and tabs. A line is one of:

- `cmp A B`
- `sat RANGE | V1 V2 ...`
- `max RANGE | V1 V2 ...`

For `sat` and `max`, `RANGE` is the text between the command word and the first occurrence of
the three characters space, `|`, space. The text after that is the version list, split on
whitespace. (The range operator `||` never matches the separator, because the separator needs a
space on both sides of a single `|`.) The version list can be empty. Lines have at most 60000
characters, a version or range term has at most 100 characters, and a range has at most 200 characters.

## Versions

A version is `MAJOR.MINOR.PATCH`, then optionally `-PRERELEASE`, then optionally `+BUILD`.
Nothing else is allowed (no `v` prefix, no spaces).

- `MAJOR`, `MINOR`, `PATCH` are decimal numbers with no leading zero (`0` is valid, `00` is not).
  Each must be at most 18446744073709551615 (2^64 - 1).
- `PRERELEASE` is one or more identifiers separated by `.`. An identifier is one or more of
  `0-9A-Za-z-`. An identifier of only digits is numeric. It has no leading zero and is at most
  2^64 - 1. Other identifiers are alphanumeric (they can have leading zeros, like `0a`).
- `BUILD` is one or more identifiers separated by `.`, each of one or more of `0-9A-Za-z-`.
  Leading zeros are allowed. Build metadata never affects any result.

The first `+` starts the build part. In the text before it, the first `-` starts the prerelease.

## Precedence

Compare two versions in this order. The first difference decides.

1. `MAJOR`, then `MINOR`, then `PATCH`, as numbers.
2. A version with a prerelease is lower than the same `MAJOR.MINOR.PATCH` without one.
3. Two prereleases compare identifier by identifier from the left:
   a numeric identifier is lower than an alphanumeric one. Two numeric identifiers compare as
   numbers. Two alphanumeric identifiers compare by ASCII order (so `A` < `a`). If all shared
   identifiers are equal, the prerelease with fewer identifiers is lower.

Versions that differ only in build are equal.

## Commands

`cmp A B` prints `-1` if A < B, `0` if they are equal, and `1` if A > B. If A is invalid the
output is `error: invalid version A` (the exact text of A). Otherwise, if B is invalid, it is
`error: invalid version B`.

`sat RANGE | V1 ...` parses the range. If it is invalid, print `error: invalid range`. Otherwise
check the versions from left to right. At the first invalid one, print
`error: invalid version <text>` and nothing else for this command. Otherwise print the
versions that satisfy the range, in input order, as written (with build metadata, duplicates
kept), separated by single spaces. Print `none` if no version satisfies it.

`max RANGE | V1 ...` has the same errors. It prints the highest satisfying version by
precedence as written, or `none`. If several satisfying versions are equal by precedence, print
the first of them in input order.

Every command prints exactly one line. The range is checked before the versions.

## Ranges

A range is one or more sets separated by `||`. A version satisfies the range if it satisfies at
least one set. Split the range text on every `||` (before anything else). A set is its text split
on whitespace into tokens. A set that has no tokens (empty or only whitespace, also the range
text itself being empty) means `*`.

A set is a list of terms. A version satisfies a set when it satisfies every comparator that the
terms produce (below) and it passes the prerelease rule.

### Partial versions

Terms use partial versions: `X`, `X.Y` or `X.Y.Z` (1 to 3 dot-separated parts), optionally
followed by `-PRERELEASE` (only after three numeric parts) and then optionally by `+BUILD`
(after any partial, also one with wildcards, such as `1.2.x+b`). A part is a number (same rules as
above) or a wildcard `x`, `X` or `*`. After a wildcard part every later part must also be a
wildcard or absent. Missing parts count as wildcards. So `1`, `1.x`, `1.*.*` mean the same.
A prerelease is only allowed when all three parts are numbers. Anything else is an invalid
range. Build metadata is parsed and ignored.

Let a partial have C numeric leading parts (C = 0 to 3), `M`, `N`, `P` the numbers, and `V`
the full version (with its prerelease) when C = 3. Below, `+1` is arithmetic (it never
exceeds 2^64 - 1 in tests).

### Terms

A term is an optional operator, immediately followed by a partial. No space between them. An
operator is one of `<`, `<=`, `>`, `>=`, `=`, `^`, `~`. No operator means `=`. A term that is
only an operator, or has an unknown operator, is an invalid range. A comparator is an operator
`<`, `<=`, `>`, `>=`, `=` and a full version. `ANY` is the comparator `>=0.0.0`.
`NONE` is the comparator `<0.0.0` (nothing satisfies it).

| C | `=` and no operator | `>=` | `<=` | `>` | `<` |
|---|---|---|---|---|---|
| 0 | ANY | ANY | ANY | NONE | NONE |
| 1 | `>=M.0.0` `<M+1.0.0` | `>=M.0.0` | `<M+1.0.0` | `>=M+1.0.0` | `<M.0.0` |
| 2 | `>=M.N.0` `<M.N+1.0` | `>=M.N.0` | `<M.N+1.0` | `>=M.N+1.0` | `<M.N.0` |
| 3 | `=V` | `>=V` | `<=V` | `>V` | `<V` |

`~` (tilde): C = 0 gives ANY. C = 1 and C = 2 give the same as `=` in the table. C = 3 gives
`>=V` and `<M.N+1.0`.

`^` (caret): C = 0 gives ANY.
- C = 1: `>=M.0.0` and `<M+1.0.0` (so `^0` is `>=0.0.0 <1.0.0`).
- C = 2: if M > 0, `>=M.N.0` and `<M+1.0.0`. If M = 0, `>=0.N.0` and `<0.N+1.0`.
- C = 3: `>=V` and an upper bound. If M > 0: `<M+1.0.0`. If M = 0 and N > 0: `<0.N+1.0`.
  If M = 0 and N = 0: `<0.0.P+1`. So `^0.0.3` is `>=0.0.3 <0.0.4`.

### Hyphen ranges

If the token after a token T is exactly `-`, then `T - U` is a hyphen range, where U is the token
after the `-`. It produces comparators and replaces the three tokens. A `-` token that is not between two tokens, or a hyphen operand with an operator, is an
invalid range. A hyphen operand must be a plain partial. A chain `a - b - c` is invalid.
- Lower bound from T: C = 0 gives ANY. C = 1 or 2 gives `>=` with missing parts as 0 (so `1.2`
  gives `>=1.2.0`). C = 3 gives `>=V`.
- Upper bound from U: C = 0 gives no upper bound. C = 1 gives `<M+1.0.0`. C = 2 gives
  `<M.N+1.0`. C = 3 gives `<=V`.

Other tokens of the set are separate terms and are combined with AND.

If a set produces no comparator at all (only an empty set), it means `*` (ANY).

### Prerelease rule

A comparison with a comparator uses precedence (build ignored). A version that has a prerelease
satisfies a set only if, in addition, the set has at least one comparator with a prerelease whose
`MAJOR.MINOR.PATCH` is the same as the version's. A version without a prerelease needs no such
comparator. ANY from `*` and the bounds in the tables above have no prerelease. Only `V`
values with a prerelease can have one. Thus `*` and `^1.2.3` never match `1.2.4-beta`, and
`^1.2.3-beta.2` matches `1.2.3-rc` and `1.2.3` but not `1.2.4-beta`.

## Examples

```text
cmp 1.0.0-alpha 1.0.0+b5      ->  -1
sat ^1.2.3 | 1.2.3 1.9.0 2.0.0 1.5.0-beta  ->  1.2.3 1.9.0
max 1.0.0 - 1.5 | 1.0.0 1.5.9 1.6.0  ->  1.5.9
sat ^1.2.x | 1.2.0     ->  1.2.0
sat >=1.2 || <0.5 | 0.4.0 0.9.0 1.1.0 1.2.0   ->  0.4.0 1.2.0
sat 1.x.3 | 1.0.0      ->  error: invalid range
cmp 1.0 1.0.0          ->  error: invalid version 1.0
```
(The part after `->` is the output.)
