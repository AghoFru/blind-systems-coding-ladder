#include "ast.h"

#include <string.h>

/* Structural comparison. A missing text field equals the empty string. */
bool expr_equal(const Expr *a, const Expr *b) {
	if (a == NULL || b == NULL) return a == b;
	const char *at = a->text != NULL ? a->text : "", *bt = b->text != NULL ? b->text : "";
	if (a->kind != b->kind || a->i != b->i || strcmp(at, bt) != 0 || a->op != b->op ||
	    a->agg != b->agg || a->negated != b->negated || a->star != b->star)
		return false;
	return expr_equal(a->left, b->left) && expr_equal(a->right, b->right);
}

bool contains_aggregate(const Expr *e) {
	if (e == NULL) return false;
	if (e->kind == EXPR_AGG) return true;
	return contains_aggregate(e->left) || contains_aggregate(e->right);
}
