#pragma once
#include "ast.hpp"
#include "storage.hpp"

// Evaluates e against one row of schema. A null schema means a constant context in which
// column references are errors. Aggregates are handled by the executor, not here.
Value evalExpr(const ExprP& e, const Schema* schema, const Row* row);
