#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>
#include <stdint.h>

#include "value.h"

typedef enum { TOK_IDENT, TOK_INT, TOK_STRING, TOK_SYMBOL, TOK_SEMI } TokKind;

/* Identifiers and keywords are lower-cased. String tokens hold the unescaped contents. */
typedef struct {
	TokKind kind;
	const char *text;
	int64_t i;
} Token;

/* Token text lives in arena a. The token array is malloc'd and owned by the caller, and holds
 * the tokens read so far even when the call fails. */
int tokenize(Arena *a, const char *src, size_t n, Token **toks, int *ntoks);

#endif
