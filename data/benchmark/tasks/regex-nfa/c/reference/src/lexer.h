#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef struct {
    unsigned char bits[32];
} ByteSet;

typedef struct {
    int failed;
    const char *reason;
    size_t pos;
} ReError;

typedef enum {
    T_SET,
    T_STAR,
    T_PLUS,
    T_QUEST,
    T_REPEAT,
    T_PIPE,
    T_LPAREN,
    T_RPAREN,
    T_BOL,
    T_EOL,
    T_END
} TokKind;

typedef struct {
    TokKind kind;
    size_t pos;
    ByteSet set;
    int min;
    int max; /* -1 means unbounded */
} Token;

typedef struct {
    const char *src;
    size_t len;
    size_t pos;
} Lexer;

void set_clear(ByteSet *s);
void set_add(ByteSet *s, int c);
int set_has(const ByteSet *s, int c);

void lexer_init(Lexer *lx, const char *src, size_t len);
/* Returns 0 on success. On error returns -1 and fills err. */
int lexer_next(Lexer *lx, Token *t, ReError *err);

#endif
