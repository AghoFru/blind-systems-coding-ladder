#ifndef LEXER_H
#define LEXER_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TOK_WORD, TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_LPAREN, TOK_RPAREN,
    TOK_COMMA, TOK_COLON, TOK_EQ, TOK_NE, TOK_LT, TOK_LE, TOK_GT, TOK_GE
} TokKind;

typedef struct {
    TokKind kind;
    const char *text; /* only for TOK_WORD */
    size_t len;
} Token;

typedef struct {
    Token *items;
    size_t count;
} TokenList;

/* Returns false when the text holds a byte that is not part of any token. */
bool lex(const char *s, size_t n, TokenList *out);

#endif
