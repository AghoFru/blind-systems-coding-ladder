#include "group.h"

#include <string.h>

#include "errors.h"
#include "eval.h"

/* One set of source rows that share the same GROUP BY key values. */
typedef struct {
	Value *key;
	const Value **rows;
	int nrows;
} Group;

/* Verifies that a non-aggregate select expression only uses GROUP BY columns. */
static int check_grouped(const Expr *e, Expr *const *group_by, int ngroup) {
	if (e == NULL) return 0;
	for (int i = 0; i < ngroup; i++)
		if (expr_equal(e, group_by[i])) return 0;
	if (e->kind == EXPR_COLUMN)
		return err_set(ERR_RUNTIME, "column \"%s\" must appear in GROUP BY or be used in an aggregate",
			e->text);
	if (e->kind == EXPR_AGG) return 0;
	return check_grouped(e->left, group_by, ngroup) || check_grouped(e->right, group_by, ngroup);
}

static bool same_key(const Value *a, const Value *b, int n) {
	for (int i = 0; i < n; i++)
		if (!same_value(a[i], b[i])) return false;
	return true;
}

/* Partitions rows by the GROUP BY expressions in order of first appearance. Without GROUP BY
 * all rows form one group, even when there are none. */
static int build_groups(Arena *a, const Schema *schema, const Stmt *st, const Value *const *rows,
	int nrows, Group **out, int *nout) {
	Group *groups = NULL;
	int ng = 0;
	if (st->ngroup_by == 0) {
		groups = arena_alloc(a, sizeof *groups);
		groups[0].rows = (const Value **)rows;
		groups[0].nrows = nrows;
		*out = groups;
		*nout = 1;
		return 0;
	}
	for (int r = 0; r < nrows; r++) {
		Value *key = arena_alloc(a, (size_t)st->ngroup_by * sizeof *key);
		for (int i = 0; i < st->ngroup_by; i++)
			if (eval_expr(st->group_by[i], schema, rows[r], &key[i])) return 1;
		int found = -1;
		for (int g = 0; g < ng && found < 0; g++)
			if (same_key(groups[g].key, key, st->ngroup_by)) found = g;
		if (found < 0) {
			VPUSH(a, groups, ng, (Group){key, NULL, 0});
			found = ng - 1;
		}
		Group *g = &groups[found];
		g->rows = arena_push(a, g->rows, g->nrows, sizeof *g->rows);
		g->rows[g->nrows++] = rows[r];
	}
	*out = groups;
	*nout = ng;
	return 0;
}

/* Folds v into the running value acc (NULL before the first input). */
static int fold_aggregate(AggFunc fn, Value acc, Value v, Value *out) {
	*out = acc;
	if (fn == AGG_SUM) {
		if (v.kind != VAL_INT) return err_set(ERR_TYPE, "type mismatch");
		*out = acc.kind == VAL_NULL ? v : value_int(i64_add(acc.i, v.i));
	} else if (fn == AGG_MIN || fn == AGG_MAX) {
		if (acc.kind == VAL_NULL) {
			*out = v;
			return 0;
		}
		int c;
		if (compare_values(v, acc, &c)) return 1;
		if ((fn == AGG_MIN && c < 0) || (fn == AGG_MAX && c > 0)) *out = v;
	}
	return 0;
}

static int compute_aggregate(const Expr *e, const Schema *schema, const Value **rows, int nrows,
	Value *out) {
	if (e->star) {
		*out = value_int(nrows);
		return 0;
	}
	Value acc = value_null();
	int64_t count = 0;
	for (int r = 0; r < nrows; r++) {
		Value v;
		if (eval_expr(e->left, schema, rows[r], &v)) return 1;
		if (v.kind == VAL_NULL) continue;
		count++;
		if (fold_aggregate(e->agg, acc, v, &acc)) return 1;
	}
	*out = e->agg == AGG_COUNT ? value_int(count) : acc;
	return 0;
}

/* Evaluates an aggregate over the group, or any other expression against its first row. */
static int eval_in_group(const Expr *e, const Schema *schema, const Group *g, Value *out) {
	if (e->kind == EXPR_AGG) return compute_aggregate(e, schema, g->rows, g->nrows, out);
	if (g->nrows == 0) return eval_expr(e, NULL, NULL, out);
	return eval_expr(e, schema, g->rows[0], out);
}

typedef struct {
	const Schema *schema;
	const Stmt *st;
	const Group *g;
} GroupCtx;

static int eval_group_key(void *vctx, const Expr *e, Value *out) {
	GroupCtx *c = vctx;
	if (check_grouped(e, c->st->group_by, c->st->ngroup_by)) return 1;
	return eval_in_group(e, c->schema, c->g, out);
}

int project_groups(Arena *a, const Schema *schema, const Stmt *st, const Value *const *source,
	int nsource, const SelectItem *items, int nitems, const OrderKey *keys, OutRow **out,
	int *nout) {
	for (int i = 0; i < nitems; i++)
		if (check_grouped(items[i].expr, st->group_by, st->ngroup_by)) return 1;
	Group *groups;
	int ng;
	if (build_groups(a, schema, st, source, nsource, &groups, &ng)) return 1;
	OutRow *rows = NULL;
	int n = 0;
	for (int gi = 0; gi < ng; gi++) {
		Value *vals = arena_alloc(a, (size_t)nitems * sizeof *vals);
		for (int i = 0; i < nitems; i++)
			if (eval_in_group(items[i].expr, schema, &groups[gi], &vals[i])) return 1;
		GroupCtx ctx = {schema, st, &groups[gi]};
		Value *ks;
		if (sort_keys_for(a, keys, st->norder_by, vals, eval_group_key, &ctx, &ks)) return 1;
		VPUSH(a, rows, n, (OutRow){vals, ks});
	}
	*out = rows;
	*nout = n;
	return 0;
}
