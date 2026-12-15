#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *p;
    size_t len, cap;
} Buf;

static void put(Buf *b, const char *s, size_t n) {
    if (b->len + n + 1 > b->cap) {
        b->cap = (b->len + n + 1) * 2;
        b->p = realloc(b->p, b->cap);
        if (!b->p) exit(1);
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
}

static void putc_(Buf *b, char c) { put(b, &c, 1); }

static void putf(Buf *b, const char *fmt, long x, long y) {
    char tmp[64];
    int n = snprintf(tmp, sizeof tmp, fmt, x, y);
    put(b, tmp, (size_t)n);
}

static void put_escaped(Buf *b, const Buf *v) {
    for (size_t i = 0; i < v->len; i++) {
        char c = v->p[i];
        if (c == '\\') put(b, "\\\\", 2);
        else if (c == '\n') put(b, "\\n", 2);
        else if (c == '\r') put(b, "\\r", 2);
        else if (c == '\t') put(b, "\\t", 2);
        else putc_(b, c);
    }
}

static void fail(long line, long col, const char *msg) {
    printf("error: line %ld col %ld: %s\n", line, col, msg);
}

static char *read_all(size_t *n) {
    size_t cap = 4096, len = 0;
    char *d = malloc(cap);
    size_t got;
    if (!d) exit(1);
    while ((got = fread(d + len, 1, cap - len, stdin)) > 0) {
        len += got;
        if (len == cap) {
            cap *= 2;
            d = realloc(d, cap);
            if (!d) exit(1);
        }
    }
    *n = len;
    return d;
}

int main(void) {
    size_t n, i = 0;
    char *d = read_all(&n);
    long line = 1, col = 1, rec = 0, total = 0, first = -1;
    Buf out = {0}, body = {0}, val = {0};
    while (i < n) {
        long nf = 0;
        rec++;
        body.len = 0;
        for (;;) {
            val.len = 0;
            if (i < n && d[i] == '"') {
                i++, col++;
                for (;;) {
                    if (i >= n) { fail(line, col, "unterminated quoted field"); goto done; }
                    char c = d[i];
                    if (c == '"') {
                        if (i + 1 < n && d[i + 1] == '"') {
                            putc_(&val, '"');
                            i += 2, col += 2;
                            continue;
                        }
                        i++, col++;
                        break;
                    }
                    putc_(&val, c);
                    i++;
                    if (c == '\n') line++, col = 1;
                    else col++;
                }
                if (i < n && d[i] != ',' && d[i] != '\n' &&
                    !(d[i] == '\r' && i + 1 < n && d[i + 1] == '\n'))
                    { fail(line, col, "characters after closing quote"); goto done; }
            } else {
                while (i < n && d[i] != ',' && d[i] != '\n' && d[i] != '\r') {
                    if (d[i] == '"') { fail(line, col, "quote in unquoted field"); goto done; }
                    putc_(&val, d[i++]);
                    col++;
                }
                if (i < n && d[i] == '\r' && !(i + 1 < n && d[i + 1] == '\n'))
                    { fail(line, col, "bare carriage return"); goto done; }
            }
            nf++;
            putf(&body, "  [%ld] %ld:", nf, (long)val.len);
            put_escaped(&body, &val);
            putc_(&body, '\n');
            if (i < n && d[i] == ',') {
                i++, col++;
                continue;
            }
            if (i < n) {
                i += (d[i] == '\r') ? 2 : 1;
                line++, col = 1;
            }
            break;
        }
        if (first < 0) first = nf;
        if (nf != first) {
            printf("error: record %ld has %ld fields, expected %ld\n", rec, nf, first);
            goto done;
        }
        total += nf;
        putf(&out, "record %ld (%ld fields)\n", rec, nf);
        put(&out, body.p, body.len);
    }
    fwrite(out.p, 1, out.len, stdout);
    printf("summary: %ld records, %ld fields\n", rec, total);
done:
    free(d);
    free(out.p);
    free(body.p);
    free(val.p);
    return 0;
}
