#include "parser.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    const Token *tok;
    size_t count, pos;
} Parser;

static Node *parse_cmp(Parser *p);

static Node *new_node(NodeKind kind) {
    Node *n = calloc(1, sizeof *n);
    if (!n) abort();
    n->kind = kind;
    return n;
}

static bool at_op(const Parser *p, size_t ahead, TokKind k) {
    size_t i = p->pos + ahead;
    return i < p->count && p->tok[i].kind == k;
}

static bool word_is(const Token *t, const char *name) {
    return t->len == strlen(name) && memcmp(t->text, name, t->len) == 0;
}

static bool word_is_ref(const Parser *p, size_t ahead, Ref *r, bool *valid) {
    size_t i = p->pos + ahead;
    if (i >= p->count || p->tok[i].kind != TOK_WORD) return false;
    RefClass c = ref_classify(p->tok[i].text, p->tok[i].len, r);
    *valid = c == REF_VALID;
    return c != REF_NONE;
}

static bool parse_number(const Token *t, int64_t *out) {
    uint64_t acc = 0;
    for (size_t i = 0; i < t->len; i++) {
        uint64_t d = (uint64_t)(t->text[i] - '0');
        if (acc > ((uint64_t)INT64_MAX - d) / 10) return false;
        acc = acc * 10 + d;
    }
    *out = (int64_t)acc;
    return true;
}

static bool all_digits(const Token *t) {
    for (size_t i = 0; i < t->len; i++) {
        if (t->text[i] < '0' || t->text[i] > '9') return false;
    }
    return true;
}

/* An argument of SUM, MIN, MAX, COUNT may be a range; IF never takes one. */
static Node *parse_arg(Parser *p, bool allow_range) {
    Ref a, b;
    bool va, vb;
    if (allow_range && word_is_ref(p, 0, &a, &va)) {
        if (at_op(p, 1, TOK_COLON)) {
            if (!word_is_ref(p, 2, &b, &vb)) return NULL;
            if (!at_op(p, 3, TOK_COMMA) && !at_op(p, 3, TOK_RPAREN)) return NULL;
            p->pos += 3;
        } else if (at_op(p, 1, TOK_COMMA) || at_op(p, 1, TOK_RPAREN)) {
            b = a;
            vb = va;
            p->pos += 1;
        } else {
            return parse_cmp(p);
        }
        Node *n = new_node(N_RANGE);
        n->ok = va && vb;
        n->lo = a;
        n->hi = b;
        return n;
    }
    return parse_cmp(p);
}

static bool func_from_word(const Token *t, Func *f) {
    static const struct {
        const char *name;
        Func fn;
    } table[] = {{"SUM", F_SUM}, {"MIN", F_MIN}, {"MAX", F_MAX},
                 {"COUNT", F_COUNT}, {"IF", F_IF}};
    for (size_t i = 0; i < sizeof table / sizeof table[0]; i++) {
        if (word_is(t, table[i].name)) {
            *f = table[i].fn;
            return true;
        }
    }
    return false;
}

static Node *parse_call(Parser *p, Func f) {
    if (!at_op(p, 0, TOK_LPAREN)) return NULL;
    p->pos++;
    Node *n = new_node(N_CALL);
    n->fn = f;
    /* Each argument needs at least one token, so count bounds the array. */
    n->args = malloc((p->count + 1) * sizeof(Node *));
    if (!n->args) abort();
    for (;;) {
        Node *arg = parse_arg(p, f != F_IF);
        if (!arg) return NULL;
        n->args[n->nargs++] = arg;
        if (at_op(p, 0, TOK_COMMA)) {
            p->pos++;
        } else if (at_op(p, 0, TOK_RPAREN)) {
            p->pos++;
            break;
        } else {
            return NULL;
        }
    }
    if (f == F_IF && n->nargs != 3) return NULL;
    return n;
}

static Node *parse_primary(Parser *p) {
    if (p->pos >= p->count) return NULL;
    const Token *t = &p->tok[p->pos];
    if (t->kind == TOK_LPAREN) {
        p->pos++;
        Node *e = parse_cmp(p);
        if (!e || !at_op(p, 0, TOK_RPAREN)) return NULL;
        p->pos++;
        return e;
    }
    if (t->kind != TOK_WORD) return NULL;
    p->pos++;
    Func f;
    Ref r;
    bool valid;
    if (all_digits(t)) {
        Node *n = new_node(N_NUM);
        return parse_number(t, &n->num) ? n : NULL;
    }
    if (func_from_word(t, &f)) return parse_call(p, f);
    p->pos--;
    if (word_is_ref(p, 0, &r, &valid)) {
        p->pos++;
        Node *n = new_node(N_REF);
        n->ok = valid;
        n->lo = r;
        return n;
    }
    return NULL;
}

static Node *parse_unary(Parser *p) {
    if (!at_op(p, 0, TOK_MINUS)) return parse_primary(p);
    p->pos++;
    Node *inner = parse_unary(p);
    if (!inner) return NULL;
    Node *n = new_node(N_NEG);
    n->lhs = inner;
    return n;
}

static Node *binary(NodeKind kind, TokKind op, Node *l, Node *r) {
    Node *n = new_node(kind);
    n->op = op;
    n->lhs = l;
    n->rhs = r;
    return n;
}

static Node *parse_prod(Parser *p) {
    Node *l = parse_unary(p);
    while (l && (at_op(p, 0, TOK_STAR) || at_op(p, 0, TOK_SLASH))) {
        TokKind op = p->tok[p->pos++].kind;
        Node *r = parse_unary(p);
        l = r ? binary(N_BIN, op, l, r) : NULL;
    }
    return l;
}

static Node *parse_sum(Parser *p) {
    Node *l = parse_prod(p);
    while (l && (at_op(p, 0, TOK_PLUS) || at_op(p, 0, TOK_MINUS))) {
        TokKind op = p->tok[p->pos++].kind;
        Node *r = parse_prod(p);
        l = r ? binary(N_BIN, op, l, r) : NULL;
    }
    return l;
}

static bool is_cmp_op(TokKind k) {
    return k >= TOK_EQ && k <= TOK_GE;
}

/* Comparisons do not chain: at most one operator is consumed here. */
static Node *parse_cmp(Parser *p) {
    Node *l = parse_sum(p);
    if (!l || p->pos >= p->count || !is_cmp_op(p->tok[p->pos].kind)) return l;
    TokKind op = p->tok[p->pos++].kind;
    Node *r = parse_sum(p);
    return r ? binary(N_CMP, op, l, r) : NULL;
}

Node *parse_formula(const char *s, size_t n) {
    TokenList list;
    if (!lex(s, n, &list)) return NULL;
    Parser p = {.tok = list.items, .count = list.count, .pos = 0};
    Node *e = parse_cmp(&p);
    if (!e || p.pos != p.count) return NULL;
    return e;
}
