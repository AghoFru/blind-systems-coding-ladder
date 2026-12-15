#ifndef VALUE_H
#define VALUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Bump allocator. Everything allocated is zeroed and lives until arena_reset/arena_free. */
typedef struct Arena Arena;
Arena *arena_new(void);
void arena_reset(Arena *a);
void arena_free(Arena *a);
void *arena_alloc(Arena *a, size_t size);
char *arena_strn(Arena *a, const char *s, size_t n);
char *arena_str(Arena *a, const char *s);
char *arena_fmt(Arena *a, const char *fmt, ...);
/* Returns v with room for element n. Capacity is implied by n: 4, then doubling. */
void *arena_push(Arena *a, void *v, int n, size_t elt);

#define VPUSH(a, v, n, ...)                                  \
	do {                                                     \
		(v) = arena_push((a), (v), (n), sizeof *(v));        \
		(v)[(n)++] = (__VA_ARGS__);                          \
	} while (0)

typedef enum { VAL_NULL, VAL_INT, VAL_TEXT } ValKind;

/* A SQL scalar. Booleans are the integers 1 and 0 and an unknown truth value is NULL. */
typedef struct {
	ValKind kind;
	int64_t i;
	const char *s;
} Value;

Value value_null(void);
Value value_int(int64_t n);
Value value_text(const char *s);
Value value_bool(bool b);
char *value_str(Arena *a, Value v);
int compare_values(Value a, Value b, int *out);
int compare_nulls_first(Value a, Value b);
bool same_value(Value a, Value b);
int truth_of(Value v, bool *truth, bool *known);

/* Integer arithmetic wraps around, computed on unsigned values to avoid signed overflow. */
static inline int64_t i64_add(int64_t a, int64_t b) { return (int64_t)((uint64_t)a + (uint64_t)b); }
static inline int64_t i64_sub(int64_t a, int64_t b) { return (int64_t)((uint64_t)a - (uint64_t)b); }
static inline int64_t i64_mul(int64_t a, int64_t b) { return (int64_t)((uint64_t)a * (uint64_t)b); }
static inline int64_t i64_neg(int64_t a) { return (int64_t)(0u - (uint64_t)a); }

#endif
