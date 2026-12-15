#ifndef EVAL_H
#define EVAL_H

#include "ast.h"
#include "storage.h"

/* Evaluates e against one row of schema. A NULL schema means a constant context in which
 * column references are errors. Aggregates are handled by the executor, not here. */
int eval_expr(const Expr *e, const Schema *schema, const Value *row, Value *out);

#endif
