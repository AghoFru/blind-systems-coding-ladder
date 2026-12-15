# cron-next

Write a command-line program that reads queries from standard input. Each query gives a
5-field cron expression and a start time. The program prints the next times at which the
expression fires. The program reads all of standard input, writes to standard output, and exits
with code 0.

## Input

Each line of input is one query, with this form:

    <cron expr> | <start> | <N>

- Remove spaces, tabs, and carriage returns (`\r`) from both ends of each line. Skip a line that
  is then empty. Every other line is a query. The last line can end without a newline.
- Split the line at every `|`. A query has exactly 3 parts, so a line with fewer or more than two
  `|` characters is an error (`bad query`). Remove spaces and tabs from both ends of each part.
- Part 1 is the cron expression. It has 5 fields separated by one or more spaces or tabs, in
  this order: minute, hour, day-of-month, month, day-of-week.
- Part 2 is the start time. It has exactly the form `YYYY-MM-DD HH:MM`: 16 characters, 4-digit
  year, one space between date and time, and all other positions digits.
- Part 3 is the count N: 1 to 3 decimal digits, with value 1 to 100.

## Cron fields

| Field | Number range | Names |
|---|---|---|
| 1 minute | 0-59 | none |
| 2 hour | 0-23 | none |
| 3 day-of-month | 1-31 | none |
| 4 month | 1-12 | JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC |
| 5 day-of-week | 0-7 (0 and 7 are both Sunday) | SUN MON TUE WED THU FRI SAT (SUN=0 ... SAT=6) |

A field is a list of one or more items separated by `,`. Every item must be non-empty. The set
of the field is the union of the sets of its items. An item has one of these forms:

- `*`: every value in the number range of the field (for day-of-week, 0-7).
- `v`: one value.
- `a-b`: every value from a to b, including both. a must not be greater than b. There is no
  wrap-around (`22-2` is invalid).
- `*/s` and `a-b/s`: from the base set (the whole range, or a to b), the values a, a+s, a+2s, ...
  that are not greater than b (for `*`, a is the low end and b the high end of the range).
- A step `s` has 1 to 3 digits and must be at least 1. `v/s` (a single value with a step) is
  invalid.

A value is 1 to 3 decimal digits (leading zeros allowed, so `007` is 7), or a 3-letter name,
which is case-insensitive. Names are allowed only in their own field (month names in field 4,
day names in field 5), also as the ends of a range (`MON-FRI`, `jan-mar/2`). A step is always
a number. Every value, and both ends of a range, must be inside the number range of the field.

After parsing, day-of-week value 7 means 0 (Sunday). So `5-7` is Friday, Saturday, Sunday.

If a field is not valid, the query is an error `invalid field K`, where K is the number of the
first invalid field (1 to 5), counted from the left.

## Day matching (Vixie cron rule)

A field is "starred" if its text starts with the character `*` (so `*`, `*/2`, and `*,5` are
starred). A day (a date) matches in this way:

- The month of the date must be in the month set.
- If the day-of-month field is starred or the day-of-week field is starred, the date must be in
  the day-of-month set AND its weekday must be in the day-of-week set.
- If neither is starred, the date matches if its day-of-month is in the day-of-month set OR its
  weekday is in the day-of-week set.

A time fires if its date matches, its hour is in the hour set, and its minute is in the minute
set.

## Calendar

Times are naive proleptic Gregorian times. There are no time zones, no daylight saving, and no
leap seconds. A year is a leap year if it is divisible by 4 and not by 100, or if it is
divisible by 400. Valid years are 1 to 9999. 1970-01-01 is a Thursday.

## Output

For each query, print one of these:

- The next N firing times that are strictly after the start time (a time equal to the start time
  does not count), in increasing order, one per line, as `YYYY-MM-DD HH:MM` (4-digit year with
  leading zeros, 2-digit other parts).
- One line `error: <reason>`, and nothing else for that query.

Print a line `--` between two consecutive queries (not before the first or after the last).
Check these in this order and report the first that fails:

| Order | Reason | When |
|---|---|---|
| 1 | `bad query` | the line does not have exactly 3 parts |
| 2 | `field count` | the expression does not have exactly 5 fields |
| 3 | `invalid field K` | field K is invalid (first such K) |
| 4 | `invalid start` | wrong format, year 0, a month, day, hour, or minute that does not exist (for example 2023-02-29 or 24:00) |
| 5 | `invalid count` | N is not 1 to 3 digits with value 1 to 100 |
| 6 | `no match` | see below |

Search limit: only times with a year not greater than min(start year + 5, 9999) are allowed.
If fewer than N times are found inside this limit, the output of the query is only
`error: no match` (print none of the times found).

## Examples

Input:

    */15 9-10 * * MON | 2024-12-30 10:50 | 3
    0 0 29 feb * | 2024-03-01 00:00 | 2
    30 4 1,15 * FRI | 2025-01-01 04:30 | 3

Output:

    2025-01-06 09:00
    2025-01-06 09:15
    2025-01-06 09:30
    --
    error: no match
    --
    2025-01-03 04:30
    2025-01-10 04:30
    2025-01-15 04:30

The first query fires on Mondays only (the start is a Monday, but after 10:45). The second needs
the next two 29 February dates, and the second one (2032) is after the limit year 2029. In the
third query neither day field is starred, so a day matches if it is the 1st, the 15th, or a
Friday. The start time itself (2025-01-01 04:30) is not printed.
