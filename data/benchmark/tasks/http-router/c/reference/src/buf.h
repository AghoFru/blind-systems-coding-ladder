#ifndef BUF_H
#define BUF_H

#include <stddef.h>

/* Growable byte string. data is always NUL terminated once buf_init has run. */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} Buf;

/* Growable list of owned strings. */
typedef struct {
    char **items;
    size_t len;
    size_t cap;
} StrVec;

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xdup(const char *s, size_t n);

void buf_init(Buf *b);
void buf_free(Buf *b);
void buf_clear(Buf *b);
void buf_push(Buf *b, char c);
void buf_append(Buf *b, const char *s, size_t n);
void buf_append_str(Buf *b, const char *s);

void sv_init(StrVec *v);
void sv_free(StrVec *v);
/* Stores a copy of s[0..n). */
void sv_push(StrVec *v, const char *s, size_t n);
/* Removes and frees the last item. */
void sv_pop(StrVec *v);

#endif
