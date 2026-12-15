#include "text.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void die_oom(void) {
    fputs("out of memory\n", stderr);
    exit(2);
}

void *xmalloc(size_t n) {
	void *p = malloc(n ? n : 1);
	if (p == NULL) die_oom();
	return p;
}

void *xcalloc(size_t count, size_t size) {
	void *p = calloc(count ? count : 1, size ? size : 1);
	if (p == NULL) die_oom();
	return p;
}

void *xrealloc(void *p, size_t n) {
	void *q = realloc(p, n ? n : 1);
	if (q == NULL) die_oom();
	return q;
}

char *xstrndup(const char *s, size_t n) {
	char *out = xmalloc(n + 1);
	memcpy(out, s, n);
	out[n] = '\0';
	return out;
}

static char *vformat(const char *fmt, va_list ap) {
	va_list copy;
	va_copy(copy, ap);
	int need = vsnprintf(NULL, 0, fmt, copy);
	va_end(copy);
	if (need < 0) need = 0;
	char *out = xmalloc((size_t)need + 1);
	vsnprintf(out, (size_t)need + 1, fmt, ap);
	return out;
}

void err_set(Err *e, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	char *msg = vformat(fmt, ap);
	va_end(ap);
	free(e->msg);
	e->msg = msg;
}

void line_error(Err *e, int line, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	char *body = vformat(fmt, ap);
	va_end(ap);
	err_set(e, "line %d: %s", line, body);
	free(body);
}

void err_free(Err *e) {
	free(e->msg);
	e->msg = NULL;
}

void intvec_push(IntVec *v, int x) {
	if (v->len == v->cap) {
		v->cap = v->cap ? v->cap * 2 : 4;
		v->data = xrealloc(v->data, (size_t)v->cap * sizeof(int));
	}
	v->data[v->len++] = x;
}

int intvec_contains(const IntVec *v, int x) {
	for (int i = 0; i < v->len; i++) if (v->data[i] == x) return 1;
	return 0;
}

void intvec_free(IntVec *v) {
	free(v->data);
	*v = (IntVec){0};
}

void strvec_push(StrVec *v, char *owned) {
	if (v->len == v->cap) {
		v->cap = v->cap ? v->cap * 2 : 4;
		v->items = xrealloc(v->items, (size_t)v->cap * sizeof(char *));
	}
	v->items[v->len++] = owned;
}

void strvec_free(StrVec *v) {
	for (int i = 0; i < v->len; i++) free(v->items[i]);
	free(v->items);
	*v = (StrVec){0};
}

static void sb_reserve(StrBuf *b, int extra) {
	if (b->len + extra + 1 > b->cap) {
		int cap = b->cap ? b->cap : 64;
		while (cap < b->len + extra + 1) cap *= 2;
		b->data = xrealloc(b->data, (size_t)cap);
		b->cap = cap;
	}
}

void sb_init(StrBuf *b) {
	*b = (StrBuf){0};
	sb_reserve(b, 0);
	b->data[0] = '\0';
}

void sb_add(StrBuf *b, const char *s) {
	int n = (int)strlen(s);
	sb_reserve(b, n);
	memcpy(b->data + b->len, s, (size_t)n + 1);
	b->len += n;
}

void sb_add_int(StrBuf *b, int v) {
	char tmp[32];
	snprintf(tmp, sizeof tmp, "%d", v);
	sb_add(b, tmp);
}

int is_space(char c) {
	return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

int strip_comment(const char *line, int len) {
	for (int i = 0; i < len; i++) if (line[i] == '#') return i;
	return len;
}

void split_fields(const char *line, int len, StrVec *out) {
	int start = -1;
	for (int i = 0; i < len; i++) {
		if (is_space(line[i])) {
			if (start >= 0) {
				strvec_push(out, xstrndup(line + start, (size_t)(i - start)));
				start = -1;
			}
		} else if (start < 0) {
			start = i;
		}
	}
	if (start >= 0) strvec_push(out, xstrndup(line + start, (size_t)(len - start)));
}

void split_list(const char *s, StrVec *out) {
	int n = (int)strlen(s);
	int start = 0;
	for (int i = 0; i <= n; i++) {
		if (i == n || s[i] == ',') {
			strvec_push(out, xstrndup(s + start, (size_t)(i - start)));
			start = i + 1;
		}
	}
}

int split_pair(const char *s, char sep, char **key, char **val) {
	for (int i = 0; s[i] != '\0'; i++) {
		if (s[i] == sep) {
			*key = xstrndup(s, (size_t)i);
			*val = xstrndup(s + i + 1, strlen(s + i + 1));
			return 1;
		}
	}
	*key = xstrndup(s, strlen(s));
	*val = xstrndup("", 0);
	return 0;
}

int parse_int(const char *s, int *out) {
	int i = 0;
	int neg = 0;
	long long v = 0;
	if (s[0] == '\0') return 0;
	if (s[0] == '-') {
		neg = 1;
		i = 1;
	}
	if (s[i] == '\0') return 0;
	for (; s[i] != '\0'; i++) {
		if (s[i] < '0' || s[i] > '9') return 0;
		v = v * 10 + (s[i] - '0');
		if (v > MAX_INT_VALUE) return 0;
	}
	*out = (int)(neg ? -v : v);
	return 1;
}

int is_name_char(char c) {
	if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return 1;
	return c == '_' || c == '-' || c == '.';
}

int valid_name(const char *s) {
	if (s[0] == '\0') return 0;
	for (int i = 0; s[i] != '\0'; i++) if (!is_name_char(s[i])) return 0;
	return 1;
}

int compare_strings(const char *a, const char *b) {
	size_t i = 0;
	while (a[i] != '\0' && b[i] != '\0') {
		if (a[i] != b[i]) return (unsigned char)a[i] < (unsigned char)b[i] ? -1 : 1;
		i++;
	}
	if (a[i] == b[i]) return 0;
	return a[i] == '\0' ? -1 : 1;
}
