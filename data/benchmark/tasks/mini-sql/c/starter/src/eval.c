#include "eval.h"

#include "errors.h"

static int eval_unary(const Expr *e, const Schema *schema, const Value *row, Value *out) {
	Value v;
	if (eval_expr(e->left, schema, row, &v)) return 1;
	if (v.kind == VAL_NULL) {
		*out = v;
		return 0;
	}
	if (e->op == OP_NOT) {
		bool truth, known;
		if (truth_of(v, &truth, &known)) return 1;
		*out = value_bool(!truth);
		return 0;
	}
	if (v.kind != VAL_INT) return err_set(ERR_TYPE, "type mismatch");
	*out = value_int(i64_neg(v.i));
	return 0;
}

/* AND and OR use three-valued logic. Both operands are evaluated. */
static int eval_logic(Op op, Value l, Value r, Value *out) {
	bool lt, lknown, rt, rknown;
	if (truth_of(l, &lt, &lknown) || truth_of(r, &rt, &rknown)) return 1;
	if (op == OP_AND) {
		if ((lknown && !lt) || (rknown && !rt)) *out = value_bool(false);
		else if (!lknown || !rknown) *out = value_null();
		else *out = value_bool(true);
	} else if ((lknown && lt) || (rknown && rt)) {
		*out = value_bool(true);
	} else {
		*out = (!lknown || !rknown) ? value_null() : value_bool(false);
	}
	return 0;
}

static int eval_comparison(Op op, Value l, Value r, Value *out) {
	if (l.kind == VAL_NULL || r.kind == VAL_NULL) {
		*out = value_null();
		return 0;
	}
	int c;
	if (compare_values(l, r, &c)) return 1;
	bool ok;
	switch (op) {
	case OP_EQ: ok = c == 0; break;
	case OP_NE: ok = c != 0; break;
	case OP_LT: ok = c < 0; break;
	case OP_LE: ok = c <= 0; break;
	case OP_GT: ok = c > 0; break;
	default: ok = c >= 0; break;
	}
	*out = value_bool(ok);
	return 0;
}

/* Arithmetic works on integers only. Results wrap around on overflow. */
static int eval_arithmetic(Op op, Value l, Value r, Value *out) {
	if (l.kind == VAL_NULL || r.kind == VAL_NULL) {
		*out = value_null();
		return 0;
	}
	if (l.kind != VAL_INT || r.kind != VAL_INT) return err_set(ERR_TYPE, "type mismatch");
	int64_t a = l.i, b = r.i;
	switch (op) {
	case OP_ADD: *out = value_int(i64_add(a, b)); return 0;
	case OP_SUB: *out = value_int(i64_sub(a, b)); return 0;
	case OP_MUL: *out = value_int(i64_mul(a, b)); return 0;
	default: break;
	}
	if (b == 0) return err_set(ERR_RUNTIME, "division by zero");
	if (b == -1) { /* INT64_MIN / -1 would trap, so negation and zero are handled directly */
		*out = value_int(op == OP_DIV ? i64_neg(a) : 0);
		return 0;
	}
	*out = value_int(op == OP_DIV ? a / b : a % b);
	return 0;
}

static int eval_binary(const Expr *e, const Schema *schema, const Value *row, Value *out) {
	Value l, r;
	if (eval_expr(e->left, schema, row, &l) || eval_expr(e->right, schema, row, &r)) return 1;
	switch (e->op) {
	case OP_AND:
	case OP_OR: return eval_logic(e->op, l, r, out);
	case OP_EQ:
	case OP_NE:
	case OP_LT:
	case OP_LE:
	case OP_GT:
	case OP_GE: return eval_comparison(e->op, l, r, out);
	default: return eval_arithmetic(e->op, l, r, out);
	}
}

int eval_expr(const Expr *e, const Schema *schema, const Value *row, Value *out) {
	switch (e->kind) {
	case EXPR_INT: *out = value_int(e->i); return 0;
	case EXPR_TEXT: *out = value_text(e->text); return 0;
	case EXPR_NULL: *out = value_null(); return 0;
	case EXPR_COLUMN: {
		int idx = schema != NULL ? schema_find_column(schema, e->text) : -1;
		if (idx < 0) return err_set(ERR_CATALOG, "no such column \"%s\"", e->text);
		*out = row[idx];
		return 0;
	}
	case EXPR_UNARY: return eval_unary(e, schema, row, out);
	case EXPR_BINARY: return eval_binary(e, schema, row, out);
	case EXPR_ISNULL: {
		Value v;
		if (eval_expr(e->left, schema, row, &v)) return 1;
		*out = value_bool((v.kind == VAL_NULL) != e->negated);
		return 0;
	}
	default: return err_set(ERR_RUNTIME, "aggregate not allowed here");
	}
}
