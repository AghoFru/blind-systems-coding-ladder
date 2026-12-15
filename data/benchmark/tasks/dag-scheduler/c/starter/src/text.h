#pragma once

#include <stddef.h>

#define MAX_INT_VALUE 1000000000

typedef struct {
	char *msg;
} Err;

typedef struct {
	int *data, len, cap;
} IntVec;

typedef struct {
	char **items;
	int len, cap;
} StrVec;

typedef struct {
	char *data;
	int len, cap;
} StrBuf;

void *xmalloc(size_t n);
void *xcalloc(size_t count, size_t size);
void *xrealloc(void *p, size_t n);
char *xstrndup(const char *s, size_t n);

void err_set(Err *e, const char *fmt, ...);
void line_error(Err *e, int line, const char *fmt, ...);
void err_free(Err *e);

void intvec_push(IntVec *v, int x);
int intvec_contains(const IntVec *v, int x);
void intvec_free(IntVec *v);

void strvec_push(StrVec *v, char *owned);
void strvec_free(StrVec *v);

void sb_init(StrBuf *b);
void sb_add(StrBuf *b, const char *s);
void sb_add_int(StrBuf *b, int v);

int is_space(char c);
int strip_comment(const char *line, int len);
void split_fields(const char *line, int len, StrVec *out);
void split_list(const char *s, StrVec *out);
int split_pair(const char *s, char sep, char **key, char **val);
int parse_int(const char *s, int *out);
int is_name_char(char c);
int valid_name(const char *s);
int compare_strings(const char *a, const char *b);

