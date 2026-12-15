#include "eval.hpp"

#include "errors.hpp"

namespace {
Value evalUnary(const Expr& e, const Schema* schema, const Row* row) {
  Value v = evalExpr(e.left, schema, row);
  if (v.isNull()) return v;
  if (e.op == Op::Not) return boolValue(!truthOf(v).truth);
  if (v.kind != ValKind::Int) raise(ErrKind::Type, "type mismatch");
  // Negation wraps like Go's two's complement arithmetic.
  return intValue(static_cast<int64_t>(0 - static_cast<uint64_t>(v.intv)));
}

// AND and OR with three-valued logic. Both operands are already evaluated.
Value evalLogic(Op op, const Value& l, const Value& r) {
  Truth lt = truthOf(l);
  Truth rt = truthOf(r);
  if (op == Op::And) {
    if ((lt.known && !lt.truth) || (rt.known && !rt.truth)) return boolValue(false);
    if (!lt.known || !rt.known) return nullValue();
    return boolValue(true);
  }
  if ((lt.known && lt.truth) || (rt.known && rt.truth)) return boolValue(true);
  if (!lt.known || !rt.known) return nullValue();
  return boolValue(false);
}

Value evalComparison(Op op, const Value& l, const Value& r) {
  if (l.isNull() || r.isNull()) return nullValue();
  int c = compareValues(l, r);
  switch (op) {
    case Op::Eq: return boolValue(c == 0);
    case Op::Ne: return boolValue(c != 0);
    case Op::Lt: return boolValue(c < 0);
    case Op::Le: return boolValue(c <= 0);
    case Op::Gt: return boolValue(c > 0);
    default: return boolValue(c >= 0);
  }
}

// Integers only. Results wrap around on overflow.
Value evalArithmetic(Op op, const Value& l, const Value& r) {
  if (l.isNull() || r.isNull()) return nullValue();
  if (l.kind != ValKind::Int || r.kind != ValKind::Int) raise(ErrKind::Type, "type mismatch");
  int64_t a = l.intv, b = r.intv;
  uint64_t ua = static_cast<uint64_t>(a), ub = static_cast<uint64_t>(b);
  if (op == Op::Add) return intValue(static_cast<int64_t>(ua + ub));
  if (op == Op::Sub) return intValue(static_cast<int64_t>(ua - ub));
  if (op == Op::Mul) return intValue(static_cast<int64_t>(ua * ub));
  if (b == 0) raise(ErrKind::Runtime, "division by zero");
  // INT64_MIN / -1 overflows, so -1 is handled apart.
  if (b == -1) return intValue(op == Op::Div ? static_cast<int64_t>(0 - ua) : 0);
  return intValue(op == Op::Div ? a / b : a % b);
}

Value evalBinary(const Expr& e, const Schema* schema, const Row* row) {
  Value l = evalExpr(e.left, schema, row);
  Value r = evalExpr(e.right, schema, row);
  switch (e.op) {
    case Op::And:
    case Op::Or: return evalLogic(e.op, l, r);
    case Op::Eq:
    case Op::Ne:
    case Op::Lt:
    case Op::Le:
    case Op::Gt:
    case Op::Ge: return evalComparison(e.op, l, r);
    default: return evalArithmetic(e.op, l, r);
  }
}
}  // namespace

Value evalExpr(const ExprP& e, const Schema* schema, const Row* row) {
  switch (e->kind) {
    case ExprKind::Int: return intValue(e->intv);
    case ExprKind::Text: return textValue(e->text);
    case ExprKind::Null: return nullValue();
    case ExprKind::Column: {
      int idx = schema != nullptr ? schema->findColumn(e->text) : -1;
      if (idx >= 0) return (*row)[static_cast<size_t>(idx)];
      raise(ErrKind::Catalog, "no such column \"" + e->text + "\"");
    }
    case ExprKind::Unary: return evalUnary(*e, schema, row);
    case ExprKind::Binary: return evalBinary(*e, schema, row);
    case ExprKind::IsNull: return boolValue(evalExpr(e->left, schema, row).isNull() != e->negated);
    default: raise(ErrKind::Runtime, "aggregate not allowed here");
  }
}
