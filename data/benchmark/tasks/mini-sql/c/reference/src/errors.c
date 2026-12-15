#include "errors.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

static ErrKind g_kind;
static char *g_msg;
static size_t g_len;

int err_set(ErrKind kind, const char *fmt, ...) {
	va_list ap, ap2;
	va_start(ap, fmt);
	va_copy(ap2, ap);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n < 0) abort();
	free(g_msg);
	g_msg = malloc((size_t)n + 1);
	if (g_msg == NULL) abort();
	vsnprintf(g_msg, (size_t)n + 1, fmt, ap2);
	va_end(ap2);
	g_kind = kind;
	g_len = (size_t)n;
	return 1;
}

ErrKind err_kind(void) { return g_kind; }

const char *err_msg(size_t *len) {
	*len = g_len;
	return g_msg;
}

void err_free(void) {
	free(g_msg);
	g_msg = NULL;
	g_len = 0;
}
