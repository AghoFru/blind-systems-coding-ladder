#ifndef SORT_H
#define SORT_H

#include "ast.h"

/* One result row together with the values it is ordered by. */
typedef struct {
	Value *vals;
	Value *keys;
} OutRow;

/* Says where the sort value of one ORDER BY item comes from: an output column when out >= 0,
 * otherwise the expression evaluated against the source. */
typedef struct {
	int out;
	const Expr *expr;
} OrderKey;

typedef int (*EvalFn)(void *ctx, const Expr *e, Value *out);

int sort_keys_for(Arena *a, const OrderKey *keys, int nkeys, const Value *vals, EvalFn eval,
	void *ctx, Value **out);
void sort_rows(Arena *a, OutRow *rows, int n, const OrderItem *order, int norder);

#endif
