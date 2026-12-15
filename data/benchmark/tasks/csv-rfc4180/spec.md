# csv-rfc4180: strict CSV parser and canonical dump

Write a command-line program. It reads all of standard input as a CSV document, parses it
with the strict rules below, and prints a canonical dump to standard output. It always exits
with code 0. Input is UTF-8 but you must treat it as bytes. Never decode or validate it.

## Grammar

- The document is a sequence of records. A record is one or more fields separated by `,`.
- A record ends at a line break or at the end of the input. A line break is `\n` or `\r\n`.
- A line break at the very end of the input does not start a new record. Empty input has zero
  records. Any other empty line is a record with exactly one empty field. So `\n` is one record
  with one empty field, and `\n\n` is two such records.
- A field after a trailing comma is an empty field. So `a,` is two fields, and a final `,`
  at the end of the input (with no line break) also gives a last empty field.
- A field is quoted when its first byte is `"`. A quoted field runs to its closing quote.
  Inside it, `""` is one `"` byte. Any other byte, including `,`, `\n`, and `\r`, is kept as is
  (`\r\n` inside quotes stays two bytes). The surrounding quotes are not part of the value.
- After the closing quote, the next byte must be `,`, `\n`, `\r` followed by `\n`, or the end
  of the input. Anything else (including a lone `\r`) is the error "characters after closing
  quote".
- An unquoted field runs up to the next `,`, `\n`, `\r`, or the end of the input. It must not
  contain `"` (error "quote in unquoted field"). A `\r` in an unquoted field that is not
  followed by `\n` is the error "bare carriage return".

## Positions

Line and column are 1-based and count bytes. The position starts at line 1 col 1. Every byte
moves the column by 1, except that a `\n` byte (alone or as the end of `\r\n`) moves to the
next line at col 1. So a `\r` byte uses one column and a `\r\n` is one line break. This also
applies to line breaks inside quoted fields. A multi-byte UTF-8 character uses one column per
byte.

The position of an error is:
- quote in unquoted field: the `"` byte.
- characters after closing quote: the first byte after the closing quote.
- bare carriage return: the `\r` byte.
- unterminated quoted field: the position just after the last byte of the input.

## Errors and output

Parse records in order. Each record, once complete, must have the same number of fields as
record 1. Otherwise the error is `error: record R has F fields, expected E` (R is the record
number, F its field count, E the count in record 1, all decimal). This check happens when the
record ends, before the next record is read. A syntax error ends parsing at once. When an
error happens, print only the one error line, and nothing else, with no earlier dump.
Syntax errors print as `error: line L col C: MESSAGE` with these exact messages:
`quote in unquoted field`, `characters after closing quote`, `bare carriage return`,
`unterminated quoted field`.

On success, print for each record `record R (F fields)` (always the word "fields", also for
F = 1) and then one line per field: two spaces, `[I]` (I from 1), a space, the byte length of
the value, `:`, and the value. In the value, the bytes `\` `LF` `CR` `TAB` are written as
`\\`, `\n`, `\r`, `\t`. All other bytes are written unchanged. After all records, print
`summary: R records, T fields` (R records, T total fields; both 0 for empty input).
Every line ends with `\n`.

## Examples

Input `a,"b ""q"""\r\nc,\n` (the line break after the first record is CRLF):
```
record 1 (2 fields)
  [1] 1:a
  [2] 5:b "q"
record 2 (2 fields)
  [1] 1:c
  [2] 0:
summary: 2 records, 4 fields
```
Input `a,b\nc"d\n`:
```
error: line 2 col 2: quote in unquoted field
```
Input `a,b\nc\n`:
```
error: record 2 has 1 fields, expected 2
```
