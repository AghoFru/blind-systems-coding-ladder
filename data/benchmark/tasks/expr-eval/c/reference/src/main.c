#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { EV_OK = 0, EV_DIV_ZERO = 1, EV_OVERFLOW = 2 };

typedef struct {
    const char *s;
    size_t n;
    size_t pos;
    size_t syn_col; /* 0 when no syntax error */
    int ev;
} Parser;

static int64_t expr(Parser *p);

static void syntax_error(Parser *p) {
    if (p->syn_col == 0) p->syn_col = p->pos + 1;
}

static void eval_error(Parser *p, int kind) {
    if (p->ev == EV_OK) p->ev = kind;
}

static void skip_ws(Parser *p) {
    while (p->pos < p->n && (p->s[p->pos] == ' ' || p->s[p->pos] == '\t')) p->pos++;
}

static int peek(Parser *p) {
    skip_ws(p);
    return p->pos < p->n ? (unsigned char)p->s[p->pos] : -1;
}

static int64_t number(Parser *p) {
    int64_t v = 0;
    int too_big = 0;
    while (p->pos < p->n && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') {
        int d = p->s[p->pos++] - '0';
        if (!too_big) {
            if (v > (INT64_MAX - d) / 10) too_big = 1;
            else v = v * 10 + d;
        }
    }
    if (too_big) eval_error(p, EV_OVERFLOW);
    return v;
}

static int64_t unary(Parser *p) {
    int c = peek(p);
    if (c == '-' || c == '+') {
        p->pos++;
        int64_t v = unary(p);
        if (c == '-' && p->syn_col == 0 && p->ev == EV_OK) {
            if (v == INT64_MIN) eval_error(p, EV_OVERFLOW);
            else v = -v;
        }
        return v;
    }
    if (c == '(') {
        p->pos++;
        int64_t v = expr(p);
        if (p->syn_col == 0 && peek(p) != ')') syntax_error(p);
        else if (p->syn_col == 0) p->pos++;
        return v;
    }
    if (c >= '0' && c <= '9') return number(p);
    syntax_error(p);
    return 0;
}

static int64_t apply(Parser *p, int op, int64_t a, int64_t b) {
    int64_t r = 0;
    if (p->ev != EV_OK) return 0;
    switch (op) {
    case '+': if (__builtin_add_overflow(a, b, &r)) eval_error(p, EV_OVERFLOW); break;
    case '-': if (__builtin_sub_overflow(a, b, &r)) eval_error(p, EV_OVERFLOW); break;
    case '*': if (__builtin_mul_overflow(a, b, &r)) eval_error(p, EV_OVERFLOW); break;
    default:
        if (b == 0) eval_error(p, EV_DIV_ZERO);
        else if (b == -1) {
            if (op == '%') r = 0;
            else if (a == INT64_MIN) eval_error(p, EV_OVERFLOW);
            else r = -a;
        } else r = op == '/' ? a / b : a % b;
    }
    return r;
}

static int64_t term(Parser *p) {
    int64_t v = unary(p);
    for (;;) {
        int c = peek(p);
        if (p->syn_col != 0 || (c != '*' && c != '/' && c != '%')) return v;
        p->pos++;
        v = apply(p, c, v, unary(p));
    }
}

static int64_t expr(Parser *p) {
    int64_t v = term(p);
    for (;;) {
        int c = peek(p);
        if (p->syn_col != 0 || (c != '+' && c != '-')) return v;
        p->pos++;
        v = apply(p, c, v, term(p));
    }
}

static void eval_line(const char *s, size_t n) {
    Parser p = {s, n, 0, 0, EV_OK};
    skip_ws(&p);
    if (p.pos == n) return;
    int64_t v = expr(&p);
    if (p.syn_col == 0 && peek(&p) != -1) syntax_error(&p);
    if (p.syn_col != 0) printf("error: syntax at column %zu\n", p.syn_col);
    else if (p.ev == EV_DIV_ZERO) puts("error: division by zero");
    else if (p.ev == EV_OVERFLOW) puts("error: overflow");
    else printf("%lld\n", (long long)v);
}

int main(void) {
    size_t cap = 4096, len = 0, got;
    char *buf = malloc(cap);
    if (!buf) return 1;
    while ((got = fread(buf + len, 1, cap - len, stdin)) > 0) {
        len += got;
        if (len == cap) {
            cap *= 2;
            buf = realloc(buf, cap);
            if (!buf) return 1;
        }
    }
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i > start) eval_line(buf + start, i - start);
            start = i + 1;
        }
    }
    free(buf);
    return 0;
}
