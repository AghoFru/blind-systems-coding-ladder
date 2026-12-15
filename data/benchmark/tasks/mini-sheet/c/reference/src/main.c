#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "eval.h"
#include "parser.h"
#include "store.h"

typedef struct {
    const char *p;
    size_t n;
} Span;

static bool is_ws(char c) { return c == ' ' || c == '\t'; }

static char *read_all(size_t *len_out) {
    size_t cap = 1 << 16, len = 0;
    char *buf = malloc(cap);
    if (!buf) abort();
    for (;;) {
        len += fread(buf + len, 1, cap - len, stdin);
        if (len < cap) break;
        cap *= 2;
        buf = realloc(buf, cap);
        if (!buf) abort();
    }
    *len_out = len;
    return buf;
}

static Span next_word(const char *s, size_t n, size_t *pos) {
    while (*pos < n && is_ws(s[*pos])) (*pos)++;
    size_t start = *pos;
    while (*pos < n && !is_ws(s[*pos])) (*pos)++;
    return (Span){s + start, *pos - start};
}

static bool span_is(Span w, const char *name) {
    return w.n == strlen(name) && memcmp(w.p, name, w.n) == 0;
}

static void write_value(Value v) {
    switch (v.kind) {
    case V_EMPTY: break;
    case V_INT: printf("%lld", (long long)v.num); break;
    case V_TEXT: fwrite(v.text, 1, v.len, stdout); break;
    case V_ERR: fputs(err_name(v.err), stdout); break;
    }
}

typedef struct {
    Store *store;
    Eval *eval;
    bool dirty;
} Sheet;

static Eval *fresh_eval(Sheet *s) {
    if (s->dirty) {
        eval_prepare(s->eval, s->store);
        s->dirty = false;
    }
    return s->eval;
}

static void cmd_set(Sheet *s, Span ref_word, const char *rest, size_t n) {
    Ref ref;
    if (ref_classify(ref_word.p, ref_word.n, &ref) != REF_VALID) {
        puts("error: ref");
        return;
    }
    size_t start = 0;
    while (start < n && is_ws(rest[start])) start++;
    while (n > start && is_ws(rest[n - 1])) n--;
    const char *content = rest + start;
    size_t len = n - start;
    int64_t num;
    IntClass ic = len ? parse_integer(content, len, &num) : INT_RANGE;
    if (len && content[0] == '=') {
        Node *f = parse_formula(content + 1, len - 1);
        if (f) {
            store_set_formula(s->store, ref, f);
            s->dirty = true;
            return;
        }
    } else if (ic == INT_OK) {
        store_set_int(s->store, ref, num);
        s->dirty = true;
        return;
    } else if (ic == INT_NOT && len) {
        store_set_text(s->store, ref, content, len);
        s->dirty = true;
        return;
    }
    printf("error: parse %.*s\n", (int)ref_word.n, ref_word.p);
}

static void cmd_print(Sheet *s, Span range) {
    const char *colon = memchr(range.p, ':', range.n);
    Ref a, b;
    if (!colon || ref_classify(range.p, (size_t)(colon - range.p), &a) != REF_VALID ||
        ref_classify(colon + 1, range.n - (size_t)(colon - range.p) - 1, &b) != REF_VALID) {
        puts("error: ref");
        return;
    }
    Eval *ev = fresh_eval(s);
    Rect q = rect_of(a, b);
    for (int r = q.r0; r <= q.r1; r++) {
        for (int c = q.c0; c <= q.c1; c++) {
            if (c > q.c0) putchar('\t');
            write_value(eval_cell(ev, r * SHEET_COLS + c));
        }
        putchar('\n');
    }
}

static void run_line(Sheet *s, const char *line, size_t n) {
    size_t pos = 0;
    Span cmd = next_word(line, n, &pos);
    if (cmd.n == 0) return;
    Span arg = next_word(line, n, &pos);
    if (span_is(cmd, "set")) {
        if (arg.n == 0) puts("error: command");
        else cmd_set(s, arg, line + pos, n - pos);
        return;
    }
    bool known = span_is(cmd, "get") || span_is(cmd, "clear") || span_is(cmd, "print");
    size_t after = pos;
    if (!known || arg.n == 0 || next_word(line, n, &after).n != 0) {
        puts("error: command");
        return;
    }
    if (span_is(cmd, "print")) {
        cmd_print(s, arg);
        return;
    }
    Ref ref;
    if (ref_classify(arg.p, arg.n, &ref) != REF_VALID) {
        puts("error: ref");
    } else if (span_is(cmd, "clear")) {
        store_clear(s->store, ref);
        s->dirty = true;
    } else {
        write_value(eval_cell(fresh_eval(s), ref_index(ref)));
        putchar('\n');
    }
}

int main(void) {
    size_t len;
    char *input = read_all(&len);
    Sheet sheet = {.store = store_new(), .eval = calloc(1, sizeof(Eval)), .dirty = true};
    if (!sheet.eval) abort();
    size_t start = 0;
    while (start < len) {
        const char *nl = memchr(input + start, '\n', len - start);
        size_t end = nl ? (size_t)(nl - input) : len;
        size_t line_len = end - start;
        if (line_len > 0 && input[end - 1] == '\r') line_len--;
        run_line(&sheet, input + start, line_len);
        start = end + 1;
    }
    free(input);
    return 0;
}
