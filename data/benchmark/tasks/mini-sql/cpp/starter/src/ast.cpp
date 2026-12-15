#include "ast.hpp"

ExprP makeExpr(ExprKind kind) {
  auto e = std::make_shared<Expr>();
  e->kind = kind;
  return e;
}

// Compares two expression trees structurally.
bool exprEqual(const ExprP& a, const ExprP& b) {
  if (!a || !b) return a == b;
  if (a->kind != b->kind || a->intv != b->intv || a->text != b->text || a->op != b->op ||
      a->agg != b->agg || a->negated != b->negated || a->star != b->star) {
    return false;
  }
  return exprEqual(a->left, b->left) && exprEqual(a->right, b->right);
}

bool containsAggregate(const ExprP& e) {
  if (!e) return false;
  if (e->kind == ExprKind::Agg) return true;
  return containsAggregate(e->left) || containsAggregate(e->right);
}
