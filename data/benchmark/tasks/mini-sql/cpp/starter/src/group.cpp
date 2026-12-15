#include "group.hpp"

#include "errors.hpp"
#include "eval.hpp"

namespace {
// One set of source rows that share the same GROUP BY key values.
struct Group {
  std::vector<Value> key;
  std::vector<Row> rows;
};

// Verifies that a non-aggregate select expression only uses GROUP BY columns.
void checkGrouped(const ExprP& e, const std::vector<ExprP>& groupBy) {
  if (!e) return;
  for (const ExprP& g : groupBy) {
    if (exprEqual(e, g)) return;
  }
  if (e->kind == ExprKind::Column) {
    raise(ErrKind::Runtime,
          "column \"" + e->text + "\" must appear in GROUP BY or be used in an aggregate");
  }
  if (e->kind == ExprKind::Agg) return;
  checkGrouped(e->left, groupBy);
  checkGrouped(e->right, groupBy);
}

bool sameKey(const std::vector<Value>& a, const std::vector<Value>& b) {
  for (size_t i = 0; i < a.size(); i++) {
    if (!sameValue(a[i], b[i])) return false;
  }
  return true;
}

// Partitions rows by the GROUP BY expressions in order of first appearance. Without GROUP BY
// all rows form one group, even when there are none.
std::vector<Group> buildGroups(const Schema& schema, const std::vector<ExprP>& groupBy,
                               const std::vector<Row>& rows) {
  std::vector<Group> groups;
  if (groupBy.empty()) {
    groups.push_back({{}, rows});
    return groups;
  }
  for (const Row& row : rows) {
    std::vector<Value> key;
    for (const ExprP& e : groupBy) key.push_back(evalExpr(e, &schema, &row));
    Group* found = nullptr;
    for (Group& g : groups) {
      if (sameKey(g.key, key)) {
        found = &g;
        break;
      }
    }
    if (found == nullptr) {
      groups.push_back({key, {}});
      found = &groups.back();
    }
    found->rows.push_back(row);
  }
  return groups;
}

// Combines the running value acc (NULL before the first input) with v.
Value foldAggregate(AggFunc fn, const Value& acc, const Value& v) {
  if (fn == AggFunc::Sum) {
    if (v.kind != ValKind::Int) raise(ErrKind::Type, "type mismatch");
    if (acc.isNull()) return v;
    return intValue(static_cast<int64_t>(static_cast<uint64_t>(acc.intv) +
                                         static_cast<uint64_t>(v.intv)));
  }
  if (fn == AggFunc::Min || fn == AggFunc::Max) {
    if (acc.isNull()) return v;
    int c = compareValues(v, acc);
    if ((fn == AggFunc::Min && c < 0) || (fn == AggFunc::Max && c > 0)) return v;
  }
  return acc;
}

Value computeAggregate(const ExprP& e, const Schema& schema, const std::vector<Row>& rows) {
  if (e->star) return intValue(static_cast<int64_t>(rows.size()));
  Value acc;
  int64_t count = 0;
  for (const Row& row : rows) {
    Value v = evalExpr(e->left, &schema, &row);
    if (v.isNull()) continue;
    count++;
    acc = foldAggregate(e->agg, acc, v);
  }
  if (e->agg == AggFunc::Count) return intValue(count);
  return acc;
}

// Evaluates an aggregate over the group, or any other expression against the first row.
Value evalInGroup(const ExprP& e, const Schema& schema, const Group& g) {
  if (e->kind == ExprKind::Agg) return computeAggregate(e, schema, g.rows);
  if (g.rows.empty()) return evalExpr(e, nullptr, nullptr);
  return evalExpr(e, &schema, &g.rows[0]);
}
}  // namespace

std::vector<OutRow> projectGroups(const Schema& schema, const Stmt& st, const std::vector<Row>& source,
                                  const std::vector<SelectItem>& items,
                                  const std::vector<OrderKey>& keys) {
  for (const SelectItem& it : items) checkGrouped(it.expr, st.groupBy);
  std::vector<Group> groups = buildGroups(schema, st.groupBy, source);
  std::vector<OutRow> out;
  for (const Group& g : groups) {
    Row vals;
    for (const SelectItem& it : items) vals.push_back(evalInGroup(it.expr, schema, g));
    auto keyEval = [&](const ExprP& e) {
      checkGrouped(e, st.groupBy);
      return evalInGroup(e, schema, g);
    };
    std::vector<Value> ks = sortKeysFor(keys, vals, keyEval);
    out.push_back({vals, ks});
  }
  return out;
}
