# expr-eval: integer expression evaluator

Write a command-line program. It reads all of standard input and evaluates one integer
expression per line. It writes one result line to standard output for each non-blank input line.
It exits with code 0.

## Input lines

- Split the input at the byte `\n`. A final line without `\n` counts as a line.
- A line is **blank** if it has no bytes, or only spaces (0x20) and tabs (0x09). A blank line
  produces no output at all.
- The only whitespace is space and tab. It may appear between any two tokens, and before the
  first and after the last token. Any other byte (including `\r`, and any byte of 0x80 or more)
  is not part of the language. It is a syntax error where it appears.
- A line has at most 10000 bytes. Nesting depth (open parentheses plus unary operators
  that are not yet closed) is at most 1000.

## Grammar

```
expr    = term { ("+" | "-") term }
term    = unary { ("*" | "/" | "%") unary }
unary   = ("-" | "+") unary | primary
primary = NUMBER | "(" expr ")"
NUMBER  = one or more ASCII digits 0-9 (leading zeros allowed)
```

Binary operators are left-associative. A NUMBER is the longest run of digits, so `12 34` is two
tokens. There are no other tokens. In particular there is no `**`: `2 ** 3` is a syntax error.
A whole line must be exactly one `expr` (with optional whitespace around it).

## Values

All values are signed 64-bit integers (range -9223372036854775808 to 9223372036854775807).

- `/` truncates toward zero. `%` has the sign of the dividend, so `a == (a / b) * b + a % b`.
- Unary `+` returns its operand. Unary `-` negates it.
- A NUMBER whose value is more than 9223372036854775807 is an overflow. This also holds under a
  unary minus, so `-9223372036854775808` is an overflow. (Write `-9223372036854775807 - 1`.)
- The result of `+`, `-`, `*` or unary `-` that does not fit in 64 bits is an overflow.
- `x / 0` and `x % 0` are a division by zero.
- `-9223372036854775808 / -1` is an overflow. `-9223372036854775808 % -1` is `0`, not an error.

## Output for each non-blank line

Exactly one of these lines, followed by `\n`:

1. `error: syntax at column N`, if the line is not a valid `expr`. N is the 1-based byte
   position in the line of the first token that can not continue a valid expression. The
   column counts every byte, including spaces and tabs. A byte that is not part of the
   language is itself such a token. If the line ends where more input is required (like `1 +`
   or `(1`), N is the line length in bytes plus 1. The line length counts the whole line, with its trailing spaces.
   Syntax errors take priority over every other error, wherever they are in the line.
   Example: `1 2` gives column 3. `()` gives column 2. `1 )` gives column 3. `(1` gives column 3.
2. Otherwise `error: division by zero` or `error: overflow`, for the first error in evaluation
   order. Evaluation order is the post-order of the parse tree, left operand before right
   operand. A NUMBER is evaluated at its place in that order, and there is no short-cut: every
   operand is evaluated even when an earlier result is not needed. So in `1/0 + 99999999999999999999`
   the division comes first and the result is `error: division by zero`, but in
   `1 + 99999999999999999999 / 0` the number is evaluated first and the result is `error: overflow`.
3. Otherwise the value in decimal: an optional `-` followed by digits, with no leading zeros
   and no `+`.

## Examples

Input:

```
1 + 2 * 3
 (7 - 10) / 2 %  5
-9223372036854775807 - 2
8 / (4 - 4)
3 +
```

Output:

```
7
-1
error: overflow
error: division by zero
error: syntax at column 4
```
