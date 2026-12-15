#include "store.h"

#include <stdlib.h>
#include <string.h>

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

RefClass ref_classify(const char *s, size_t n, Ref *out) {
    if (n < 2 || s[0] < 'A' || s[0] > 'Z') return REF_NONE;
    for (size_t i = 1; i < n; i++) {
        if (!is_digit(s[i])) return REF_NONE;
    }
    if (n > 3 || s[1] == '0') return REF_INVALID;
    int row = s[1] - '0';
    if (n == 3) row = row * 10 + (s[2] - '0');
    if (out) {
        out->col = s[0] - 'A';
        out->row = row - 1;
    }
    return REF_VALID;
}

int ref_index(Ref r) { return r.row * SHEET_COLS + r.col; }

Rect rect_of(Ref a, Ref b) {
    return (Rect){a.col < b.col ? a.col : b.col, a.col < b.col ? b.col : a.col,
                  a.row < b.row ? a.row : b.row, a.row < b.row ? b.row : a.row};
}

IntClass parse_integer(const char *s, size_t n, int64_t *out) {
    size_t i = 0;
    bool neg = false;
    if (n > 0 && s[0] == '-') {
        neg = true;
        i = 1;
    }
    if (i == n) return INT_NOT;
    for (size_t k = i; k < n; k++) {
        if (!is_digit(s[k])) return INT_NOT;
    }
    /* Magnitude in unsigned so that INT64_MIN is representable. */
    uint64_t limit = neg ? (uint64_t)INT64_MAX + 1 : (uint64_t)INT64_MAX;
    uint64_t acc = 0;
    for (; i < n; i++) {
        uint64_t d = (uint64_t)(s[i] - '0');
        if (acc > (limit - d) / 10) return INT_RANGE;
        acc = acc * 10 + d;
    }
    *out = neg ? (int64_t)(0 - acc) : (int64_t)acc;
    return INT_OK;
}

Value value_empty(void) { return (Value){.kind = V_EMPTY}; }
Value value_int(int64_t n) { return (Value){.kind = V_INT, .num = n}; }
Value value_text(const char *s, size_t n) {
    return (Value){.kind = V_TEXT, .text = s, .len = n};
}
Value value_err(ErrKind e) { return (Value){.kind = V_ERR, .err = e}; }

const char *err_name(ErrKind e) {
    static const char *const names[] = {"#DIV/0!", "#REF!", "#CYCLE!", "#VALUE!", "#OVF!"};
    return names[e];
}

Store *store_new(void) {
    Store *st = calloc(1, sizeof *st);
    if (!st) abort();
    return st;
}

void store_clear(Store *st, Ref r) {
    Cell *c = &st->cells[ref_index(r)];
    free(c->text);
    memset(c, 0, sizeof *c);
}

void store_set_int(Store *st, Ref r, int64_t n) {
    store_clear(st, r);
    Cell *c = &st->cells[ref_index(r)];
    c->kind = C_INT;
    c->num = n;
}

void store_set_text(Store *st, Ref r, const char *s, size_t n) {
    store_clear(st, r);
    Cell *c = &st->cells[ref_index(r)];
    c->text = malloc(n + 1);
    if (!c->text) abort();
    memcpy(c->text, s, n);
    c->text[n] = '\0';
    c->kind = C_TEXT;
    c->len = n;
}

void store_set_formula(Store *st, Ref r, Node *f) {
    store_clear(st, r);
    Cell *c = &st->cells[ref_index(r)];
    c->kind = C_FORMULA;
    c->formula = f;
}
