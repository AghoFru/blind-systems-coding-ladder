#ifndef PARSER_H
#define PARSER_H

#include "lexer.h"
#include "store.h"

typedef enum { N_NUM, N_REF, N_NEG, N_BIN, N_CMP, N_CALL, N_RANGE } NodeKind;
typedef enum { F_SUM, F_MIN, F_MAX, F_COUNT, F_IF } Func;

struct Node {
    NodeKind kind;
    TokKind op;       /* N_BIN, N_CMP */
    int64_t num;      /* N_NUM */
    Func fn;          /* N_CALL */
    bool ok;          /* N_REF, N_RANGE: every corner is a valid cell */
    Ref lo, hi;       /* N_REF uses lo only */
    Node *lhs, *rhs;  /* N_NEG uses lhs */
    Node **args;      /* N_CALL */
    size_t nargs;
};

/* Returns NULL when the text is not a formula of the grammar. */
Node *parse_formula(const char *s, size_t n);

#endif
