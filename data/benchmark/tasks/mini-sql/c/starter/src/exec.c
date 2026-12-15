#include "exec.h"

#include <string.h>

#include "errors.h"
#include "eval.h"
#include "group.h"

static int lookup_table(Database *db, const char *name, Table **t) {
	*t = db_find(db, name);
	return *t == NULL ? err_set(ERR_CATALOG, "no such table \"%s\"", name) : 0;
}

static int check_storable(Column col, Value v) {
	if (!accepts_value(col.type, v))
		return err_set(ERR_TYPE, "type mismatch for column \"%s\"", col.name);
	return 0;
}

static int exec_insert(Database *db, const Stmt *st, Arena *a, Result *res) {
	Table *t;
	if (lookup_table(db, st->table, &t)) return 1;
	const Schema *schema = &t->schema;
	int ntargets = st->ninsert_cols > 0 ? st->ninsert_cols : schema->ncols;
	int *targets = arena_alloc(a, (size_t)ntargets * sizeof *targets);
	for (int i = 0; i < ntargets; i++) {
		if (st->ninsert_cols == 0) {
			targets[i] = i;
			continue;
		}
		targets[i] = schema_find_column(schema, st->insert_cols[i]);
		if (targets[i] < 0) return err_set(ERR_CATALOG, "no such column \"%s\"", st->insert_cols[i]);
	}
	Value **built = arena_alloc(a, (size_t)(st->nrows > 0 ? st->nrows : 1) * sizeof *built);
	for (int r = 0; r < st->nrows; r++) {
		const ExprList *exprs = &st->rows[r];
		if (exprs->n != ntargets)
			return err_set(ERR_SYNTAX, "expected %d values but got %d", ntargets, exprs->n);
		built[r] = arena_alloc(a, (size_t)schema->ncols * sizeof **built);
		for (int i = 0; i < exprs->n; i++) {
			Value v;
			if (eval_expr(exprs->v[i], NULL, NULL, &v)) return 1;
			if (check_storable(schema->cols[targets[i]], v)) return 1;
			built[r][targets[i]] = v;
		}
	}
	for (int r = 0; r < st->nrows; r++) table_append(t, built[r]);
	res->message = arena_fmt(a, "INSERT %d", st->nrows);
	return 0;
}

/* Reports whether a row passes the WHERE clause. A missing clause matches all rows. */
static int matches(const Expr *where, const Schema *schema, const Value *row, bool *hit) {
	*hit = true;
	if (where == NULL) return 0;
	Value v;
	bool truth, known;
	if (eval_expr(where, schema, row, &v) || truth_of(v, &truth, &known)) return 1;
	*hit = truth && known;
	return 0;
}

static int exec_delete(Database *db, const Stmt *st, Arena *a, Result *res) {
	Table *t;
	if (lookup_table(db, st->table, &t)) return 1;
	bool *keep = arena_alloc(a, (size_t)(t->nrows > 0 ? t->nrows : 1) * sizeof *keep);
	for (int i = 0; i < t->nrows; i++) {
		bool hit;
		if (matches(st->where, &t->schema, t->rows[i], &hit)) return 1;
		keep[i] = !hit;
	}
	res->message = arena_fmt(a, "DELETE %d", table_retain(t, keep));
	return 0;
}

static int exec_update(Database *db, const Stmt *st, Arena *a, Result *res) {
	Table *t;
	if (lookup_table(db, st->table, &t)) return 1;
	int *idx = arena_alloc(a, (size_t)(st->nsets > 0 ? st->nsets : 1) * sizeof *idx);
	for (int i = 0; i < st->nsets; i++)
		if ((idx[i] = schema_find_column(&t->schema, st->sets[i].column)) < 0)
			return err_set(ERR_CATALOG, "no such column \"%s\"", st->sets[i].column);
	/* Compute every new row first so a failing row leaves the table untouched. */
	Value **updated = arena_alloc(a, (size_t)(t->nrows > 0 ? t->nrows : 1) * sizeof *updated);
	int count = 0;
	for (int i = 0; i < t->nrows; i++) {
		bool hit;
		if (matches(st->where, &t->schema, t->rows[i], &hit)) return 1;
		if (!hit) continue;
		Value *next = arena_alloc(a, (size_t)t->schema.ncols * sizeof *next);
		memcpy(next, t->rows[i], (size_t)t->schema.ncols * sizeof *next);
		for (int j = 0; j < st->nsets; j++) {
			Value v;
			if (eval_expr(st->sets[j].value, &t->schema, t->rows[i], &v)) return 1;
			if (check_storable(t->schema.cols[idx[j]], v)) return 1;
			next[idx[j]] = v;
		}
		updated[i] = next;
		count++;
	}
	for (int i = 0; i < t->nrows; i++)
		if (updated[i] != NULL) table_replace(t, i, updated[i]);
	res->message = arena_fmt(a, "UPDATE %d", count);
	return 0;
}

/* Replaces * with one column reference per table column. */
static SelectItem *expand_items(Arena *a, const Schema *schema, const Stmt *st, int *n) {
	SelectItem *out = NULL;
	*n = 0;
	for (int i = 0; i < st->nitems; i++) {
		if (!st->items[i].star) {
			VPUSH(a, out, *n, st->items[i]);
			continue;
		}
		for (int c = 0; c < schema->ncols; c++) {
			Expr *e = arena_alloc(a, sizeof *e);
			e->kind = EXPR_COLUMN;
			e->text = schema->cols[c].name;
			VPUSH(a, out, *n, (SelectItem){e, false, NULL});
		}
	}
	return out;
}

/* The header shown for a select item. */
static const char *output_name(Arena *a, const SelectItem *it) {
	if (it->alias != NULL) return it->alias;
	const Expr *e = it->expr;
	if (e->kind == EXPR_COLUMN) return e->text;
	if (e->kind != EXPR_AGG) return "?column?";
	static const char *const fns[] = {"count", "sum", "min", "max"};
	const char *fn = fns[e->agg];
	if (e->star) return arena_fmt(a, "%s(*)", fn);
	if (e->left->kind == EXPR_COLUMN) return arena_fmt(a, "%s(%s)", fn, e->left->text);
	return arena_fmt(a, "%s(expr)", fn);
}

static OrderKey *resolve_order_keys(Arena *a, const Stmt *st, const SelectItem *items, int nitems,
	const char **names) {
	OrderKey *keys = arena_alloc(a, (size_t)(st->norder_by > 0 ? st->norder_by : 1) * sizeof *keys);
	for (int i = 0; i < st->norder_by; i++) {
		const Expr *e = st->order_by[i].expr;
		keys[i] = (OrderKey){-1, e};
		if (e->kind == EXPR_COLUMN)
			for (int j = 0; j < nitems && keys[i].out < 0; j++)
				if (strcmp(names[j], e->text) == 0) keys[i].out = j;
		for (int j = 0; j < nitems && keys[i].out < 0; j++)
			if (expr_equal(items[j].expr, e)) keys[i].out = j;
	}
	return keys;
}

typedef struct {
	const Schema *schema;
	const Value *row;
} RowCtx;

static int eval_row_key(void *vctx, const Expr *e, Value *out) {
	RowCtx *c = vctx;
	return eval_expr(e, c->schema, c->row, out);
}

static int project_rows(Arena *a, const Schema *schema, const Stmt *st, const Value *const *source,
	int nsource, const SelectItem *items, int nitems, const OrderKey *keys, OutRow **out,
	int *nout) {
	OutRow *rows = NULL;
	int n = 0;
	for (int r = 0; r < nsource; r++) {
		Value *vals = arena_alloc(a, (size_t)nitems * sizeof *vals);
		for (int i = 0; i < nitems; i++)
			if (eval_expr(items[i].expr, schema, source[r], &vals[i])) return 1;
		RowCtx ctx = {schema, source[r]};
		Value *ks;
		if (sort_keys_for(a, keys, st->norder_by, vals, eval_row_key, &ctx, &ks)) return 1;
		VPUSH(a, rows, n, (OutRow){vals, ks});
	}
	*out = rows;
	*nout = n;
	return 0;
}

static int exec_select(Database *db, const Stmt *st, Arena *a, Result *res) {
	Table *t;
	if (lookup_table(db, st->table, &t)) return 1;
	const Value **source = NULL;
	int nsource = 0;
	for (int i = 0; i < t->nrows; i++) {
		bool hit;
		if (matches(st->where, &t->schema, t->rows[i], &hit)) return 1;
		if (hit) VPUSH(a, source, nsource, t->rows[i]);
	}
	int nitems;
	SelectItem *items = expand_items(a, &t->schema, st, &nitems);
	const char **names = arena_alloc(a, (size_t)nitems * sizeof *names);
	bool grouped = st->ngroup_by > 0;
	for (int i = 0; i < nitems; i++) {
		names[i] = output_name(a, &items[i]);
		grouped = grouped || contains_aggregate(items[i].expr);
	}
	OrderKey *keys = resolve_order_keys(a, st, items, nitems, names);
	OutRow *out = NULL;
	int nout = 0;
	if (grouped) {
		if (project_groups(a, &t->schema, st, source, nsource, items, nitems, keys, &out, &nout))
			return 1;
	} else if (project_rows(a, &t->schema, st, source, nsource, items, nitems, keys, &out, &nout)) {
		return 1;
	}
	sort_rows(a, out, nout, st->order_by, st->norder_by);
	int64_t start = st->offset >= nout ? nout : st->offset;
	int64_t count = nout - start;
	if (st->limit >= 0 && st->limit < count) count = st->limit;
	res->is_query = true;
	res->columns = names;
	res->ncolumns = nitems;
	res->rows = arena_alloc(a, (size_t)(count > 0 ? count : 1) * sizeof *res->rows);
	res->nrows = (int)count;
	for (int i = 0; i < res->nrows; i++) res->rows[i] = out[start + i].vals;
	return 0;
}

int execute(Database *db, const Stmt *st, Arena *a, Result *res) {
	memset(res, 0, sizeof *res);
	switch (st->kind) {
	case STMT_CREATE:
		if (db_create(db, st->table, st->columns, st->ncolumns)) return 1;
		res->message = "OK";
		return 0;
	case STMT_INSERT: return exec_insert(db, st, a, res);
	case STMT_SELECT: return exec_select(db, st, a, res);
	case STMT_DELETE: return exec_delete(db, st, a, res);
	default: return exec_update(db, st, a, res);
	}
}
