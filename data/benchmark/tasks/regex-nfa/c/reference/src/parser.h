#ifndef PARSER_H
#define PARSER_H

#include <stddef.h>

#include "lexer.h"

typedef enum { N_EMPTY, N_SET, N_CAT, N_ALT, N_REPEAT, N_BOL, N_EOL } NodeKind;

typedef struct Node {
    NodeKind kind;
    ByteSet set;
    struct Node *a;
    struct Node *b;
    int min;
    int max; /* -1 means unbounded */
} Node;

/* Owns every node, so error paths cannot leak. */
typedef struct {
    Node **nodes;
    size_t count;
    size_t cap;
    Node *root;
} Ast;

/* Returns 0 on success. On error returns -1 and fills err. */
int parse_regex(const char *src, size_t len, Ast *ast, ReError *err);
void ast_free(Ast *ast);

#endif
