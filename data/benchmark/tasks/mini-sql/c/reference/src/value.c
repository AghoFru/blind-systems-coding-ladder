#include "value.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "errors.h"

typedef struct Block {
	struct Block *next;
	size_t used, cap;
	_Alignas(16) char data[];
} Block;

struct Arena {
	Block *head;
};

#define BLOCK_MIN 65536

Arena *arena_new(void) {
	Arena *a = calloc(1, sizeof *a);
	if (a == NULL) abort();
	return a;
}

void arena_reset(Arena *a) {
	while (a->head != NULL) {
		Block *next = a->head->next;
		free(a->head);
		a->head = next;
	}
}

void arena_free(Arena *a) {
	arena_reset(a);
	free(a);
}

void *arena_alloc(Arena *a, size_t size) {
	size = (size + 15) & ~(size_t)15;
	if (a->head == NULL || a->head->cap - a->head->used < size) {
		size_t cap = size > BLOCK_MIN ? size : BLOCK_MIN;
		Block *b = calloc(1, sizeof *b + cap);
		if (b == NULL) abort();
		b->cap = cap;
		b->next = a->head;
		a->head = b;
	}
	void *p = a->head->data + a->head->used;
	a->head->used += size;
	return p;
}

char *arena_strn(Arena *a, const char *s, size_t n) {
	char *p = arena_alloc(a, n + 1);
	memcpy(p, s, n);
	return p;
}

char *arena_str(Arena *a, const char *s) { return arena_strn(a, s, strlen(s)); }

char *arena_fmt(Arena *a, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	char *p = arena_alloc(a, (size_t)n + 1);
	va_start(ap, fmt);
	vsnprintf(p, (size_t)n + 1, fmt, ap);
	va_end(ap);
	return p;
}

void *arena_push(Arena *a, void *v, int n, size_t elt) {
	if (n == 0) return arena_alloc(a, 4 * elt);
	if (n < 4 || (n & (n - 1)) != 0) return v;
	void *grown = arena_alloc(a, 2 * (size_t)n * elt);
	memcpy(grown, v, (size_t)n * elt);
	return grown;
}

Value value_null(void) { return (Value){VAL_NULL, 0, NULL}; }
Value value_int(int64_t n) { return (Value){VAL_INT, n, NULL}; }
Value value_text(const char *s) { return (Value){VAL_TEXT, 0, s}; }
Value value_bool(bool b) { return value_int(b ? 1 : 0); }

/* Renders a value the way result sets print it. */
char *value_str(Arena *a, Value v) {
	if (v.kind == VAL_INT) return arena_fmt(a, "%" PRId64, v.i);
	if (v.kind == VAL_TEXT) return arena_str(a, v.s);
	return arena_str(a, "NULL");
}

/* Compares two non-NULL values of the same kind. */
int compare_values(Value a, Value b, int *out) {
	if (a.kind != b.kind) return err_set(ERR_TYPE, "type mismatch");
	if (a.kind == VAL_INT) {
		*out = a.i < b.i ? -1 : a.i > b.i ? 1 : 0;
		return 0;
	}
	int c = strcmp(a.s, b.s);
	*out = c < 0 ? -1 : c > 0 ? 1 : 0;
	return 0;
}

/* The total order used for sorting: NULL is smaller than every other value. */
int compare_nulls_first(Value a, Value b) {
	if (a.kind == VAL_NULL || b.kind == VAL_NULL) {
		if (a.kind == VAL_NULL && b.kind == VAL_NULL) return 0;
		return a.kind == VAL_NULL ? -1 : 1;
	}
	if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1; /* keep the order total */
	int c;
	compare_values(a, b, &c);
	return c;
}

/* NULL equals NULL here, because grouping treats missing values as one key. */
bool same_value(Value a, Value b) {
	if (a.kind != b.kind) return false;
	if (a.kind == VAL_INT) return a.i == b.i;
	return a.kind == VAL_NULL || strcmp(a.s, b.s) == 0;
}

/* Three-valued truth: known is false for NULL. Text is not a truth value. */
int truth_of(Value v, bool *truth, bool *known) {
	*truth = false;
	*known = false;
	if (v.kind == VAL_NULL) return 0;
	if (v.kind == VAL_INT) {
		*truth = v.i != 0;
		*known = true;
		return 0;
	}
	return err_set(ERR_TYPE, "type mismatch");
}
