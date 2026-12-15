# http-router

Write a program that loads a route table from standard input, then routes a stream of raw
HTTP/1.1 requests (no network, just text) and prints one result line per request.

## Input

Standard input is a sequence of bytes split into lines at `\n`. One `\r` directly before a
`\n` is removed from every line (so CRLF input works). Lines are numbered from 1 over the whole
input.

### Route table

The input starts with the route table. Each line is processed until the first line that is
exactly `---` (that line ends the table and is not a route). In the table:

- A blank line (empty or only spaces), or a line whose first byte is `#`, is ignored (it still counts in the line numbers).
- Any other line is `route METHOD PATTERN HANDLER`: four fields separated by one or more spaces.
  Leading and trailing spaces are allowed. Table lines are always well formed.
- METHOD is one of `GET POST PUT DELETE PATCH OPTIONS` (uppercase).
- PATTERN starts with `/` and has no empty segments and no trailing `/`, except the pattern `/`,
  which has zero segments. Split PATTERN at `/` into segments. A segment that starts with `:`
  is a parameter (the rest is its name). A segment that starts with `*` is a wildcard
  (the rest is its name). A wildcard is always the last segment. Any other segment is a static
  segment: a literal without `%`. Names use `[A-Za-z0-9_]`. HANDLER is one word.
- The shape of a pattern is its segment list where every parameter becomes `:` and every
  wildcard becomes `*` (names are ignored). If an earlier route has the same METHOD and the same
  shape, the new route is a duplicate: print `error: duplicate route N` (N is its line number),
  and ignore the new route. The earlier route stays. All these error lines are printed first,
  in table order, before any request result.

### Requests

After the `---` line, the rest of the input is a series of request blocks:

1. Blank lines before a block are skipped.
2. A block is the lines up to the next blank line (a line that is empty after `\r` removal) or
   end of input. The first line is the request line, the other lines are header lines.
3. After the blank line that ends the block, skip a body of BODYLEN raw bytes (they may contain
   newlines and anything else). If fewer bytes remain, skip to the end of input. A block that
   ends because of end of input has no body.
4. BODYLEN is the value of the first header whose name is `content-length` (ASCII
   case-insensitive) if that value is valid (see below), else 0. This is used for every
   request, also when the request is rejected with a 400.

Each block produces exactly one output line (the rules are in order, the first that applies
wins).

## Validation (400 lines)

The output is `400 ` followed by one fixed reason.

1. Request line: split at single space characters. If the result is not exactly 3 non-empty
   parts (METHOD, TARGET, VERSION): `400 bad request line`.
2. METHOD must be one or more ASCII uppercase letters `A-Z`, else `400 bad method`.
3. VERSION must be exactly `HTTP/1.1`, else `400 bad version`.
4. TARGET must start with `/`, else `400 bad target`.
5. Header lines are checked in order. A header line must contain `:`. The part before the first
   `:` is the name. It must be non-empty and use only `A-Za-z0-9-`, else `400 bad header`
   (so a space in or before the name, and a line without `:`, are bad headers). If the name is
   `content-length` (ASCII case-insensitive), the value (the text after the first `:`, with
   leading and trailing spaces and tabs removed) must be 1 to 9 ASCII digits, else
   `400 bad content-length`. After all header lines passed, if there is more than one
   `content-length` header, the result is `400 bad content-length`.
6. PATH is TARGET up to (not including) the first `?`, or all of TARGET if there is no `?`.
   The query is ignored completely (it is not validated). `#` has no special meaning.
   Every `%` in PATH must be followed by two hex digits (`0-9a-fA-F`), else
   `400 bad percent-encoding`. `%00` is also `400 bad percent-encoding`.

## Normalization (301 line)

Split PATH at `/` (raw, not decoded). Build the normalized segment list: drop empty segments,
drop segments that are exactly `.`, and for a segment exactly `..` remove the last kept
segment (if there is none, nothing happens). All other segments are kept as they are
(still percent-encoded; `%2e` is not a dot segment). The normalized path is `/` followed by the
kept segments joined with `/`. So the normalized path never has a trailing slash, except the
path `/` itself. If the normalized path is not equal to PATH, print
`301 Location: ` followed by the normalized path. This happens before routing, for every
method, also if no route exists. The query is not part of the Location.

## Routing

The normalized segments are decoded one by one: `%XX` becomes the byte XX. Decoding is done
per segment, after the split, so `%2F` gives a `/` inside one segment.

The effective method is the request METHOD, except that `HEAD` is treated as `GET`.
Only routes with the effective method are considered. A route matches the segment list
`s1..sn` like this:

- A static pattern segment matches a decoded segment that is byte-equal to it.
- A parameter matches any one decoded segment and captures it.
- A wildcard matches one or more remaining segments (not zero) and captures them joined by `/`.
- The pattern has no wildcard: it needs exactly n segments. The pattern `/` matches only the
  path `/` (n = 0).
- Matching is segment by segment from the left. At each segment the choices are tried in this
  order: static, then parameter, then wildcard. If a choice leads to no complete match,
  the next choice is tried (backtracking). The first complete match found is the result.
  Static segments are case-sensitive.

Results:

- A match: `200 HANDLER` followed by one ` NAME=VALUE` for each parameter and wildcard of the
  matched route, in pattern order.
- No match, but some other registered method matches the same path with the same rules (HEAD
  included in the GET rule): `405 Allow: ` and the list of those methods sorted by ASCII order
  and joined by `, `. If GET is in the list, HEAD is added to it first. The request method
  itself is never in the list. An unknown method, such as `PURGE`, follows the same rules.
- Otherwise `404`.

VALUE is the captured bytes with these bytes written as `\xHH` (lowercase hex): bytes 0x00 to
0x20, 0x7f and the backslash 0x5c. All other bytes, also those 0x80 and above, are written
as they are.

Output lines end with `\n`. Nothing else is printed.

## Examples

```
route GET /users/:id/posts/*rest posts
route GET /users/me me
route POST /users/:id/posts newpost
---
GET /users/me HTTP/1.1          -> 200 me
GET /users/a%2Fb/posts/x/y HTTP/1.1 -> 200 posts id=a/b rest=x/y
PUT /users/4/posts HTTP/1.1     -> 405 Allow: POST
GET /users//me/ HTTP/1.1        -> 301 Location: /users/me
GET /users/%zz HTTP/1.1         -> 400 bad percent-encoding
```

## Suggested module split

- `request`: read the input bytes, split lines, cut request blocks, skip bodies, validate the
  request line and headers.
- `path`: percent validation and decoding, normalization of the raw path.
- `trie` (router): segment trie with static children, one parameter child and wildcard
  entries, per-method match with backtracking, and the list of methods that match.
- `table`: parse route lines, shapes, duplicate detection.
- `main`: glue and output formatting (VALUE escaping, 200, 301, 405, 404 and 400 lines).
