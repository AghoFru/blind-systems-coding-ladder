# mini-sql: codebase overview and issue

## Part 1: codebase overview

`mini-sql` is a small in-memory SQL engine. The program reads all of standard input, runs every
statement in it in order, and writes one block of output per statement. Nothing persists
between runs. The project has 12 source files with the same split in every language
(Go names shown, the other languages use the same basenames):

| File | Role |
|---|---|
| `errors` | The single error type: a kind plus a message. |
| `lexer` | Turns the input text into tokens. Keywords and identifiers are lower-cased. |
| `ast` | Expression and statement node types, structural expression equality. |
| `parser` | Recursive-descent parser from the tokens of one statement to a statement node. |
| `value` | The scalar value type (NULL, integer, text), comparison and truth helpers. |
| `storage` | Table schemas (column names and types) and the in-memory table store. |
| `eval` | Expression evaluator with three-valued NULL logic and integer arithmetic. |
| `sort` | Row ordering for ORDER BY (stable sort over precomputed sort keys). |
| `group` | GROUP BY partitioning and the aggregates COUNT, SUM, MIN, MAX. |
| `exec` | Statement executor: CREATE, INSERT, UPDATE, DELETE and the SELECT pipeline (scan, filter, project or group, sort, limit and offset). |
| `format` | Renders a result as text. |
| `main` | Reads stdin, splits it into statements at `;`, runs each, prints the output. |

### SQL subset

Statements end with `;`. Keywords are case-insensitive. Identifiers are case-insensitive and
printed in lower case. `--` starts a comment that runs to the end of the line.

```sql
CREATE TABLE t (col INT, col2 TEXT, ...);             -- INT (or INTEGER) and TEXT
INSERT INTO t [(col, ...)] VALUES (expr, ...), (...); -- unnamed columns get NULL
SELECT * | expr [AS alias], ... FROM t
  [WHERE expr] [GROUP BY expr, ...]
  [ORDER BY expr [ASC|DESC], ...] [LIMIT n [OFFSET m]];
UPDATE t SET col = expr, ... [WHERE expr];
DELETE FROM t [WHERE expr];
```

Expressions: integer literals, `'text'` literals (a doubled `''` is one quote), `NULL`, column
names, `+ - * / %`, unary `-`, comparisons `= <> != < <= > >=`, `AND`, `OR`, `NOT`,
`IS [NOT] NULL`, parentheses, and the aggregates `COUNT(*)`, `COUNT(x)`, `SUM(x)`, `MIN(x)`,
`MAX(x)`. NULL logic is three-valued: a comparison with NULL is NULL, and `WHERE` keeps a
row only when the condition is true. Truth values are the integers 1 and 0, so
`SELECT a > 1` prints 1, 0 or NULL. Integer arithmetic wraps on overflow and `/` truncates
toward zero.

Ordering rules: NULL sorts before every other value in ascending order and after every other
value in descending order. Each ORDER BY key has its own direction and a key without `ASC` or
`DESC` is ascending. Ties keep their scan order (the sort is stable). An ORDER BY item is
resolved first as an output column name or alias, then as an expression equal to a select
item, and otherwise it is evaluated on the source row. A query with an aggregate or a
GROUP BY produces one row per group, in order of first appearance, before sorting. Groups
are formed by identical key values, and NULL keys form one group.

### Output format

- `CREATE TABLE`: `OK`. `INSERT`, `UPDATE`, `DELETE`: `INSERT n`, `UPDATE n`, `DELETE n`.
- `SELECT`: a header line, a separator line, one line per row, then `(n rows)` or `(1 row)`.
  Cells are padded with spaces to the column width, joined with ` | `. The separator joins
  runs of `-` with `-+-`. Line-end spaces are trimmed. NULL prints as `NULL`. Column
  headers are the alias, the column name, `count(*)` or `sum(col)` style for aggregates,
  and `?column?` for other expressions.
- Errors: one line `error: <message>`, and execution continues with the next statement.
  Examples: `no such table "x"`, `no such column "x"`, `table "t" already exists`,
  `type mismatch`, `division by zero`, `syntax error near 'tok'`,
  `syntax error at end of statement`, `unterminated string literal`,
  `incomplete statement` (input ends without `;`).

## Part 2: issue report

### ORDER BY ... DESC puts NULLs first and sorts later keys backwards

Sorting with `DESC` does not follow the documented ordering rules. I see two symptoms.

1. NULLs come out first with `DESC`. The rule says NULL sorts last in a descending sort.
2. In a multi-key sort, a key without `ASC` or `DESC` that follows a `DESC` key is
   sorted descending too. The rule says it is ascending.

Reproduction input:

```sql
create table emp (id int, name text, dept text, score int);
insert into emp values (1,'ann','eng',90),(2,'bob','eng',NULL),(3,'cy','ops',70),(4,'di','ops',85),(5,'ed','eng',75);
select name, score from emp order by score desc;
select dept, name from emp order by dept desc, name;
```

Actual output:

```text
OK
INSERT 5
name | score
-----+------
bob  | NULL
ann  | 90
di   | 85
ed   | 75
cy   | 70
(5 rows)
dept | name
-----+-----
ops  | di
ops  | cy
eng  | ed
eng  | bob
eng  | ann
(5 rows)
```

Expected output:

```text
OK
INSERT 5
name | score
-----+------
ann  | 90
di   | 85
ed   | 75
cy   | 70
bob  | NULL
(5 rows)
dept | name
-----+-----
ops  | cy
ops  | di
eng  | ann
eng  | bob
eng  | ed
(5 rows)
```

Ascending sorts and descending sorts without NULLs, as well as `GROUP BY`, `WHERE`, and the
aggregates, look right. The same wrong order shows up when the sort key is a grouped
column or an aggregate, for example `GROUP BY score ORDER BY count(*) DESC, score DESC`.
Please fix the engine so that all ORDER BY queries follow the ordering rules above. Do not
change the output format or any other behavior.
