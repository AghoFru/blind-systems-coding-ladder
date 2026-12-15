# mini-sheet: a small spreadsheet engine

Write a command-line program. It reads all of standard input as a list of commands. Each
command changes or reads one sheet. The program writes the output of the commands to standard
output and exits with code 0.

## Input

- Split the input at the byte `\n`. A final line without `\n` counts as a line. Remove one
  trailing `\r` from each line if present.
- Whitespace means space (0x20) or tab (0x09) only.
- A line that has only whitespace (or nothing) is skipped and gives no output.
- A line has at most 10000 bytes. Bytes of 0x80 or more can occur in text values. Treat the
  input as bytes.

## Cell references

A cell reference is one uppercase letter `A`-`Z` (the column) followed by a decimal row
number 1 to 99 with no leading zero and no sign. Examples: `A1`, `Z99`, `C10`. The sheet has 26
columns and 99 rows. A range `REF:REF` names the rectangle between two cells. The two corners may
be in any order (`C3:A1` is the same range as `A1:C3`).

## Commands

The first whitespace-delimited word of a line is the command name. Names are lowercase and
case-sensitive.

| Command | Meaning |
|---|---|
| `set REF CONTENT` | Store CONTENT in the cell. |
| `get REF` | Print the value of the cell. |
| `print RANGE` | Print the values of a rectangle of cells. |
| `clear REF` | Make the cell empty. |

- `set`: REF is the second word. CONTENT is everything after the whitespace that follows REF,
  with trailing whitespace removed. Inside CONTENT, bytes are kept as they are.
- `get`, `clear`, `print` need exactly one argument (the second word, and no third word). `set`
  needs a REF and a non-empty CONTENT.
- An unknown command name, or the wrong number of arguments for `get`, `clear`, `print`, or a
  `set` with no REF, gives the output line `error: command`.
- An invalid REF (for `set`, `get`, `clear`) or an invalid RANGE (for `print`: not exactly
  `REF:REF` with two valid references) gives the output line `error: ref`. This check comes after
  the argument count check.
- `set REF` with a valid REF and an empty CONTENT gives `error: parse REF`.
- The program never stops on a bad line. It prints the error line and goes to the next line.

### CONTENT of `set`

1. If CONTENT starts with `=`, it is a formula (see Formulas). The text after `=` must parse.
2. Else if CONTENT matches `-?[0-9]+` (an optional minus sign, then one or more digits, leading
   zeros allowed), it is an integer. If it does not fit in a signed 64-bit integer, the command
   gives `error: parse REF`.
3. Else CONTENT is a text value. It can contain spaces. Text `#DIV/0!` is just text.

If a formula does not parse, or an integer is out of range, the program prints
`error: parse REF` (REF as written in the command) and the cell keeps its old content.
A `set` that succeeds replaces the content of the cell. A `set` prints nothing on success. A
`clear` prints nothing.

## Values

A cell value is one of: empty, integer (signed 64-bit), text, or error. The errors are:

| Error | Meaning |
|---|---|
| `#DIV/0!` | Division by zero. |
| `#REF!` | A reference outside A1..Z99 in a formula (for example `A100`, `A0`, `A01`). |
| `#CYCLE!` | The cell is on a dependency cycle. |
| `#VALUE!` | Text (or a type mismatch) where an integer is needed. |
| `#OVF!` | A result outside the signed 64-bit range. |

After every `set` and `clear`, every formula cell is recalculated. A `get` or `print` always shows
the up-to-date values. Errors are values: they are stored in cells, shown by `get` and `print`,
and spread to every formula that uses them as described below.

## Output formats

- `get REF` prints one line: the display of the cell value. An empty cell prints an empty line.
- `print RANGE` prints one line per row, from the top row of the rectangle to the bottom row. In
  each line the cells of the row appear from left to right, joined with a single tab (0x09). An
  empty cell has an empty display.
- Display: an integer in decimal with a leading `-` if negative and no `+` and no leading zeros;
  text exactly as stored; an error as its name (`#DIV/0!` and so on); empty as the empty string.
- The grader removes trailing whitespace from each output line, so a trailing tab does not matter.

## Formulas

```
formula = cmp
cmp     = sum [ ("=" | "<>" | "<" | "<=" | ">" | ">=") sum ]
sum     = prod { ("+" | "-") prod }
prod    = unary { ("*" | "/") unary }
unary   = "-" unary | primary
primary = NUMBER | REF | "(" cmp ")" | FUNC "(" args ")"
FUNC    = "SUM" | "MIN" | "MAX" | "COUNT" | "IF"
```

- Binary `+ - * /` are left-associative. A comparison is not chainable: `1<2<3` does not parse.
  There is no unary `+`. There is no `%`.
- Whitespace (space, tab) is allowed between any two tokens, and around the formula.
- NUMBER is a run of ASCII digits. A NUMBER larger than 9223372036854775807 does not parse.
  (So `=-9223372036854775808` does not parse. Use `set A1 -9223372036854775808` instead.)
- Lexing: read a maximal run of ASCII letters and digits as a word.
  - If the word is only digits, it is a NUMBER.
  - If the word is one uppercase letter followed by one or more digits, it is a reference. If it
    is not a valid reference (row 0, row over 99, or a leading zero such as `A01`), it still
    parses, and its value is `#REF!`.
  - If the word is one of the five FUNC names, the next token must be `(`, else the formula does
    not parse.
  - Any other word (for example `a1`, `AA1`, `A1B`, `FOO`) means the formula does not parse.
- `:` is a token that is allowed only inside function arguments in the form `REF : REF` (spaces
  allowed around it). A range anywhere else does not parse. Any other character that is not part
  of a token does not parse (this includes text in quotes).
- Function arguments `args` are one or more arguments separated by `,`. `IF` needs exactly three
  arguments, none of which can be a range. An argument of `SUM`, `MIN`, `MAX`, `COUNT` is a
  range (`REF:REF`), or a cmp expression. An argument that is a single reference alone (such as
  `A1`) counts as the 1x1 range `A1:A1`.
- A range with an invalid corner (see `#REF!`) parses and is an argument with value `#REF!`.

## Evaluation

Scalar value of an expression is an integer, text, or error. An empty cell used as a scalar
is the integer 0.

- A number is an integer. A valid reference has the value of that cell (empty becomes 0). An
  invalid reference has the value `#REF!`. A bare reference to a text cell gives the text.
  `=A1` where A1 holds an error gives that error.
- Binary arithmetic: evaluate the left operand, then the right operand. If the left is an error,
  the result is that error. Else if the right is an error, the result is that error. Else if
  either is text, the result is `#VALUE!`. Else compute with 64-bit integers: `+ - *` give
  `#OVF!` when the exact result does not fit. `/` truncates toward zero (`-7/2` is `-3`,
  `7/-2` is `-3`). `/` by zero gives `#DIV/0!`. `-9223372036854775808 / -1` gives `#OVF!`.
- Unary minus: an error stays; text gives `#VALUE!`; the minimum integer gives `#OVF!`.
- Comparison: error rules as in arithmetic (left error, then right error). If both are
  integers, compare numerically. If both are text, compare bytewise (as unsigned bytes, a
  proper prefix is smaller). Integer against text gives `#VALUE!`. The result is the integer 1
  for true and 0 for false.
- `IF(c, a, b)`: evaluate `c`. If it is an error, the result is that error. If it is text, the
  result is `#VALUE!`. If it is an integer, the result is the value of `a` when it is not 0, and
  the value of `b` when it is 0. Only the chosen branch is evaluated. The other branch
  gives no error even when it would be an error.
- `SUM`, `MIN`, `MAX`, `COUNT`: process the arguments from left to right. A range is processed in
  row-major order (top row first, left to right). Each item is one cell value (for a range) or
  the scalar value of an expression.
  - The first item that is an error gives that error as the result of the function. This
    includes the `#REF!` of an invalid range (when it is reached in order). All cells of a
    range count as items even when the function result is an error.
  - Empty range cells are skipped by all four functions. Scalars are never empty.
  - `COUNT` returns the number of integer items. Text items are not counted.
  - `SUM`, `MIN`, `MAX` give `#VALUE!` for the first text item reached, if no error item came
    before it. (Error and text are checked in item order: whichever item comes first decides.)
  - `SUM` is the sum of the integer items (0 when there are none), added from left to right.
    If a partial sum leaves the 64-bit range, the result is `#OVF!` (if no earlier item
    decided the result).
  - `MIN` and `MAX` give the smallest and the largest integer item. With no integer items they
    give 0.

### Dependencies and cycles

A formula cell depends on every valid cell that its formula names. A range names every
cell of the rectangle. This is static: it counts both branches of an `IF`, and cells that are
empty. A cell is on a cycle if it can reach itself by one or more dependency steps (so
`set A1 =A1+1` is a cycle of one cell). Every cell on a cycle has the value `#CYCLE!`, whatever its
formula says. Cells that are not on a cycle but depend on a cycle cell get the value from normal
evaluation: `#CYCLE!` spreads like any other error when the cell is used. Setting a new content
that breaks the cycle removes the `#CYCLE!` values at once.

## Examples

```
set A1 5
set A2 =A1*2
get A2
set A1 7
get A2
```
```
10
14
```

```
set A1 10
set B1 =A1/0
set C1 =B1+1
set D1 abc
set A2 =D1+1
print A1:D2
```
```
10	#DIV/0!	#DIV/0!	abc
#VALUE!
```
(The second row shows `#VALUE!` followed by three empty cells. The trailing tabs are removed by
the grader, and a compliant program may print them.)

```
set A1 =B1
set B1 =A1
set C1 =A1+1
get C1
set B1 3
get C1
set A1 =
```
```
#CYCLE!
4
error: parse A1
```

## Suggested module split

The four language versions use the same split (file names follow the language convention).

1. `lexer`: turns a formula string into tokens.
2. `parser` (with the AST): builds the expression tree and checks the grammar.
3. `store` (cell store and references): reference parsing, cell content, the sheet grid.
4. `eval` (evaluator with dependency graph): finds cycle cells, then evaluates cells.
5. `main`: reads input, splits lines, runs commands, formats output.
