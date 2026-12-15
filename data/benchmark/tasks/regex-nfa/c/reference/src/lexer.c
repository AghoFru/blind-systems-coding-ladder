#include "lexer.h"

#include <string.h>

#define MAX_REPEAT 100
#define SATURATE 1000

void set_clear(ByteSet *s) { memset(s->bits, 0, sizeof s->bits); }

void set_add(ByteSet *s, int c) { s->bits[c >> 3] |= (unsigned char)(1u << (c & 7)); }

int set_has(const ByteSet *s, int c) { return (s->bits[c >> 3] >> (c & 7)) & 1; }

static void set_add_range(ByteSet *s, int lo, int hi) {
    for (int c = lo; c <= hi; c++) set_add(s, c);
}

static void set_invert(ByteSet *s) {
    for (size_t i = 0; i < sizeof s->bits; i++) s->bits[i] = (unsigned char)~s->bits[i];
}

void lexer_init(Lexer *lx, const char *src, size_t len) {
    lx->src = src;
    lx->len = len;
    lx->pos = 0;
}

static int fail(ReError *err, const char *reason, size_t pos) {
    err->failed = 1;
    err->reason = reason;
    err->pos = pos;
    return -1;
}

static int is_class_escape(int c) { return c == 'd' || c == 'w' || c == 's'; }

static void add_class_escape(ByteSet *s, int e) {
    if (e == 'd') {
        set_add_range(s, '0', '9');
    } else if (e == 'w') {
        set_add_range(s, '0', '9');
        set_add_range(s, 'a', 'z');
        set_add_range(s, 'A', 'Z');
        set_add(s, '_');
    } else {
        const char *ws = " \t\n\r\f\v";
        for (const char *p = ws; *p; p++) set_add(s, *p);
    }
}

/* Byte denoted by a backslash escape that names a single byte, or -1. */
static int escape_byte(int e) {
    if (e == 't') return '\t';
    if (e == 'n') return '\n';
    if (e != 0 && strchr("\\.*+?()[]{}|^$-", e) != NULL) return e;
    return -1;
}

static int lex_escape(Lexer *lx, Token *t, ReError *err) {
    size_t at = lx->pos;
    if (at + 1 >= lx->len) return fail(err, "trailing backslash", at);
    int e = (unsigned char)lx->src[at + 1];
    t->kind = T_SET;
    if (is_class_escape(e)) {
        add_class_escape(&t->set, e);
    } else {
        int b = escape_byte(e);
        if (b < 0) return fail(err, "bad escape", at);
        set_add(&t->set, b);
    }
    lx->pos = at + 2;
    return 0;
}

/* Reads a decimal number at *i, saturating. Returns -1 if there is no digit. */
static int read_number(const Lexer *lx, size_t *i) {
    if (*i >= lx->len || lx->src[*i] < '0' || lx->src[*i] > '9') return -1;
    int v = 0;
    while (*i < lx->len && lx->src[*i] >= '0' && lx->src[*i] <= '9') {
        v = v * 10 + (lx->src[*i] - '0');
        if (v > SATURATE) v = SATURATE;
        (*i)++;
    }
    return v;
}

static int lex_repeat(Lexer *lx, Token *t, ReError *err) {
    size_t at = lx->pos;
    size_t i = at + 1;
    int lo = read_number(lx, &i);
    if (lo < 0) return fail(err, "bad repeat", at);
    int hi = lo;
    if (i < lx->len && lx->src[i] == ',') {
        i++;
        hi = read_number(lx, &i);
    }
    if (i >= lx->len || lx->src[i] != '}') return fail(err, "bad repeat", at);
    i++;
    if (lo > MAX_REPEAT || hi > MAX_REPEAT) return fail(err, "repeat too large", at);
    if (hi >= 0 && lo > hi) return fail(err, "bad repeat", at);
    t->kind = T_REPEAT;
    t->min = lo;
    t->max = hi; /* -1 when the form is {m,} */
    lx->pos = i;
    return 0;
}

/* Reads one range endpoint. Sets *byte, or fails. */
static int class_endpoint(const Lexer *lx, size_t *i, size_t op, int *byte, ReError *err) {
    if (lx->src[*i] != '\\') {
        *byte = (unsigned char)lx->src[*i];
        (*i)++;
        return 0;
    }
    if (*i + 1 >= lx->len) return fail(err, "trailing backslash", *i);
    int e = (unsigned char)lx->src[*i + 1];
    if (is_class_escape(e)) return fail(err, "bad range", op);
    int b = escape_byte(e);
    if (b < 0) return fail(err, "bad escape", *i);
    *byte = b;
    *i += 2;
    return 0;
}

static int lex_class(Lexer *lx, Token *t, ReError *err) {
    size_t start = lx->pos;
    size_t i = start + 1;
    int negate = 0;
    if (i < lx->len && lx->src[i] == '^') {
        negate = 1;
        i++;
    }
    if (i < lx->len && lx->src[i] == ']') return fail(err, "empty class", start);
    int first = 1;
    int prev = -1; /* previous item when it is a single byte */
    for (;;) {
        if (i >= lx->len) return fail(err, "unterminated class", start);
        int c = (unsigned char)lx->src[i];
        if (c == ']') {
            i++;
            break;
        }
        int last = i + 1 < lx->len && lx->src[i + 1] == ']';
        if (c == '-' && !first && !last) {
            size_t op = i;
            if (prev < 0) return fail(err, "bad range", op);
            i++;
            if (i >= lx->len) return fail(err, "unterminated class", start);
            int hi;
            if (class_endpoint(lx, &i, op, &hi, err) != 0) return -1;
            if (prev > hi) return fail(err, "bad range", op);
            set_add_range(&t->set, prev, hi);
            prev = -1;
            continue;
        }
        first = 0;
        if (c != '\\') {
            set_add(&t->set, c);
            prev = c;
            i++;
            continue;
        }
        if (i + 1 >= lx->len) return fail(err, "trailing backslash", i);
        int e = (unsigned char)lx->src[i + 1];
        if (is_class_escape(e)) {
            add_class_escape(&t->set, e);
            prev = -1;
        } else {
            int b = escape_byte(e);
            if (b < 0) return fail(err, "bad escape", i);
            set_add(&t->set, b);
            prev = b;
        }
        i += 2;
    }
    if (negate) set_invert(&t->set);
    t->kind = T_SET;
    lx->pos = i;
    return 0;
}

static int simple(Lexer *lx, Token *t, TokKind kind) {
    t->kind = kind;
    lx->pos++;
    return 0;
}

int lexer_next(Lexer *lx, Token *t, ReError *err) {
    memset(t, 0, sizeof *t);
    t->pos = lx->pos;
    if (lx->pos >= lx->len) {
        t->kind = T_END;
        return 0;
    }
    int c = (unsigned char)lx->src[lx->pos];
    switch (c) {
        case '*': return simple(lx, t, T_STAR);
        case '+': return simple(lx, t, T_PLUS);
        case '?': return simple(lx, t, T_QUEST);
        case '|': return simple(lx, t, T_PIPE);
        case '(': return simple(lx, t, T_LPAREN);
        case ')': return simple(lx, t, T_RPAREN);
        case '^': return simple(lx, t, T_BOL);
        case '$': return simple(lx, t, T_EOL);
        case '{': return lex_repeat(lx, t, err);
        case '[': return lex_class(lx, t, err);
        case '\\': return lex_escape(lx, t, err);
        case '.':
            set_add_range(&t->set, 0, 255);
            t->set.bits['\n' >> 3] &= (unsigned char)~(1u << ('\n' & 7));
            return simple(lx, t, T_SET);
        default:
            set_add(&t->set, c);
            return simple(lx, t, T_SET);
    }
}
