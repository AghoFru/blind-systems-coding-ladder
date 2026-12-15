#include "lexer.h"

#include <stdlib.h>
#include <string.h>

static bool is_alnum(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

/* Parallel tables: each operator byte maps to the token kind at the same index. */
static const char SINGLE_OPS[] = "+-*/(),:=<>";
static const TokKind SINGLE_KINDS[] = {TOK_PLUS,  TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_LPAREN, TOK_RPAREN,
                                       TOK_COMMA, TOK_COLON, TOK_EQ,   TOK_LT,    TOK_GT};

bool lex(const char *s, size_t n, TokenList *out) {
    /* Every token takes at least one byte, so n tokens is an upper bound. */
    out->items = malloc((n + 1) * sizeof(Token));
    out->count = 0;
    if (!out->items) abort();
    size_t i = 0;
    while (i < n) {
        char c = s[i];
        if (c == ' ' || c == '\t') {
            i++;
            continue;
        }
        Token t = {.kind = TOK_WORD};
        if (is_alnum(c)) {
            size_t j = i;
            while (j < n && is_alnum(s[j])) j++;
            t.text = s + i;
            t.len = j - i;
            i = j;
        } else {
            char next = i + 1 < n ? s[i + 1] : '\0';
            if (c == '<' && next == '>') {
                t.kind = TOK_NE;
                i += 2;
            } else if (c == '<' && next == '=') {
                t.kind = TOK_LE;
                i += 2;
            } else if (c == '>' && next == '=') {
                t.kind = TOK_GE;
                i += 2;
            } else {
                const char *at = c ? strchr(SINGLE_OPS, c) : NULL;
                if (!at) return false;
                t.kind = SINGLE_KINDS[at - SINGLE_OPS];
                i++;
            }
        }
        out->items[out->count++] = t;
    }
    return true;
}
