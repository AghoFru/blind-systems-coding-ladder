#include "parser.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    Lexer lx;
    Token tok;
    ReError *err;
    Ast *ast;
} Parser;

static Node *new_node(Parser *p, NodeKind kind) {
    Ast *a = p->ast;
    if (a->count == a->cap) {
        size_t ncap = a->cap ? a->cap * 2 : 16;
        Node **n = realloc(a->nodes, ncap * sizeof *n);
        if (!n) abort();
        a->nodes = n;
        a->cap = ncap;
    }
    Node *nd = calloc(1, sizeof *nd);
    if (!nd) abort();
    nd->kind = kind;
    a->nodes[a->count++] = nd;
    return nd;
}

static Node *fail(Parser *p, const char *reason, size_t pos) {
    p->err->failed = 1;
    p->err->reason = reason;
    p->err->pos = pos;
    return NULL;
}

static int advance(Parser *p) { return lexer_next(&p->lx, &p->tok, p->err) == 0; }

static int is_quant(TokKind k) {
    return k == T_STAR || k == T_PLUS || k == T_QUEST || k == T_REPEAT;
}

static Node *binary(Parser *p, NodeKind kind, Node *a, Node *b) {
    Node *n = new_node(p, kind);
    n->a = a;
    n->b = b;
    return n;
}

/* The current token is a quantifier that applies to atom. */
static Node *apply_quant(Parser *p, Node *atom) {
    Node *r = binary(p, N_REPEAT, atom, NULL);
    switch (p->tok.kind) {
        case T_STAR:
            r->min = 0;
            r->max = -1;
            break;
        case T_PLUS:
            r->min = 1;
            r->max = -1;
            break;
        case T_QUEST:
            r->min = 0;
            r->max = 1;
            break;
        default:
            r->min = p->tok.min;
            r->max = p->tok.max;
            break;
    }
    if (!advance(p)) return NULL;
    if (is_quant(p->tok.kind)) return fail(p, "nothing to repeat", p->tok.pos);
    return r;
}

static Node *parse_alt(Parser *p);

/* Parses one atom and consumes it. Sets *anchor for ^ and $. */
static Node *parse_atom(Parser *p, int *anchor) {
    *anchor = 0;
    Node *atom = NULL;
    switch (p->tok.kind) {
        case T_SET:
            atom = new_node(p, N_SET);
            atom->set = p->tok.set;
            return advance(p) ? atom : NULL;
        case T_BOL:
        case T_EOL:
            *anchor = 1;
            atom = new_node(p, p->tok.kind == T_BOL ? N_BOL : N_EOL);
            return advance(p) ? atom : NULL;
        case T_LPAREN: {
            size_t open = p->tok.pos;
            if (!advance(p)) return NULL;
            atom = parse_alt(p);
            if (!atom) return NULL;
            if (p->tok.kind != T_RPAREN) return fail(p, "unmatched (", open);
            return advance(p) ? atom : NULL;
        }
        default:
            return fail(p, "nothing to repeat", p->tok.pos);
    }
}

static Node *parse_cat(Parser *p) {
    Node *left = NULL;
    while (p->tok.kind != T_PIPE && p->tok.kind != T_RPAREN && p->tok.kind != T_END) {
        int anchor;
        Node *atom = parse_atom(p, &anchor);
        if (!atom) return NULL;
        if (is_quant(p->tok.kind)) {
            if (anchor) return fail(p, "nothing to repeat", p->tok.pos);
            atom = apply_quant(p, atom);
            if (!atom) return NULL;
        }
        left = left ? binary(p, N_CAT, left, atom) : atom;
    }
    return left ? left : new_node(p, N_EMPTY);
}

static Node *parse_alt(Parser *p) {
    Node *left = parse_cat(p);
    while (left && p->tok.kind == T_PIPE) {
        if (!advance(p)) return NULL;
        Node *right = parse_cat(p);
        if (!right) return NULL;
        left = binary(p, N_ALT, left, right);
    }
    return left;
}

int parse_regex(const char *src, size_t len, Ast *ast, ReError *err) {
    memset(ast, 0, sizeof *ast);
    memset(err, 0, sizeof *err);
    Parser p;
    p.err = err;
    p.ast = ast;
    lexer_init(&p.lx, src, len);
    if (!advance(&p)) return -1;
    Node *root = parse_alt(&p);
    if (!root) return -1;
    if (p.tok.kind == T_RPAREN) {
        fail(&p, "unmatched )", p.tok.pos);
        return -1;
    }
    ast->root = root;
    return 0;
}

void ast_free(Ast *ast) {
    for (size_t i = 0; i < ast->count; i++) free(ast->nodes[i]);
    free(ast->nodes);
    memset(ast, 0, sizeof *ast);
}
