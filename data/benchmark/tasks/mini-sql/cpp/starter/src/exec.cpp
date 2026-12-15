#include "exec.hpp"

#include <map>

#include "errors.hpp"
#include "eval.hpp"
#include "group.hpp"
#include "sort.hpp"

namespace {
Table& lookupTable(Database& db, const std::string& name) {
  Table* t = db.find(name);
  if (t == nullptr) raise(ErrKind::Catalog, "no such table \"" + name + "\"");
  return *t;
}

// Verifies that v fits the column.
void checkStorable(const Column& col, const Value& v) {
  if (!acceptsValue(col.type, v)) {
    raise(ErrKind::Type, "type mismatch for column \"" + col.name + "\"");
  }
}

Result message(const std::string& text) {
  Result r;
  r.message = text;
  return r;
}

Result execInsert(Database& db, const Stmt& st) {
  Table& t = lookupTable(db, st.table);
  const Schema& schema = t.schema;
  std::vector<size_t> targets;
  if (st.insertCols.empty()) {
    for (size_t i = 0; i < schema.columns.size(); i++) targets.push_back(i);
  }
  for (const std::string& name : st.insertCols) {
    int idx = schema.findColumn(name);
    if (idx < 0) raise(ErrKind::Catalog, "no such column \"" + name + "\"");
    targets.push_back(static_cast<size_t>(idx));
  }
  std::vector<Row> built;
  for (const auto& exprs : st.rows) {
    if (exprs.size() != targets.size()) {
      raise(ErrKind::Syntax, "expected " + std::to_string(targets.size()) + " values but got " +
                                 std::to_string(exprs.size()));
    }
    Row row(schema.columns.size());
    for (size_t i = 0; i < exprs.size(); i++) {
      Value v = evalExpr(exprs[i], nullptr, nullptr);
      checkStorable(schema.columns[targets[i]], v);
      row[targets[i]] = v;
    }
    built.push_back(row);
  }
  for (const Row& row : built) t.append(row);
  return message("INSERT " + std::to_string(built.size()));
}

// A missing clause matches all rows.
bool matches(const ExprP& where, const Schema& schema, const Row& row) {
  if (!where) return true;
  Truth t = truthOf(evalExpr(where, &schema, &row));
  return t.truth && t.known;
}

Result execDelete(Database& db, const Stmt& st) {
  Table& t = lookupTable(db, st.table);
  std::vector<bool> keep;
  for (const Row& row : t.rows) keep.push_back(!matches(st.where, t.schema, row));
  return message("DELETE " + std::to_string(t.retain(keep)));
}

Result execUpdate(Database& db, const Stmt& st) {
  Table& t = lookupTable(db, st.table);
  std::vector<size_t> idx;
  for (const Assignment& set : st.sets) {
    int i = t.schema.findColumn(set.column);
    if (i < 0) raise(ErrKind::Catalog, "no such column \"" + set.column + "\"");
    idx.push_back(static_cast<size_t>(i));
  }
  // Compute every new row first so a failing row leaves the table untouched.
  std::map<size_t, Row> updated;
  for (size_t i = 0; i < t.rows.size(); i++) {
    const Row& row = t.rows[i];
    if (!matches(st.where, t.schema, row)) continue;
    Row next = row;
    for (size_t j = 0; j < st.sets.size(); j++) {
      Value v = evalExpr(st.sets[j].value, &t.schema, &row);
      checkStorable(t.schema.columns[idx[j]], v);
      next[idx[j]] = v;
    }
    updated[i] = next;
  }
  for (auto& [i, row] : updated) t.rows[i] = row;
  return message("UPDATE " + std::to_string(updated.size()));
}

// Replaces * with one column reference per table column.
std::vector<SelectItem> expandItems(const Schema& schema, const std::vector<SelectItem>& items) {
  std::vector<SelectItem> out;
  for (const SelectItem& it : items) {
    if (!it.star) {
      out.push_back(it);
      continue;
    }
    for (const Column& c : schema.columns) {
      SelectItem col;
      col.expr = makeExpr(ExprKind::Column);
      col.expr->text = c.name;
      out.push_back(col);
    }
  }
  return out;
}

// The header shown for a select item.
std::string outputName(const SelectItem& it) {
  if (!it.alias.empty()) return it.alias;
  const ExprP& e = it.expr;
  if (e->kind == ExprKind::Column) return e->text;
  if (e->kind == ExprKind::Agg) {
    static const char* const kNames[] = {"count", "sum", "min", "max"};
    std::string fn = kNames[static_cast<int>(e->agg)];
    if (e->star) return fn + "(*)";
    if (e->left->kind == ExprKind::Column) return fn + "(" + e->left->text + ")";
    return fn + "(expr)";
  }
  return "?column?";
}

std::vector<OrderKey> resolveOrderKeys(const std::vector<OrderItem>& order,
                                       const std::vector<SelectItem>& items,
                                       const std::vector<std::string>& names) {
  std::vector<OrderKey> keys(order.size());
  for (size_t i = 0; i < order.size(); i++) {
    keys[i].expr = order[i].expr;
    if (order[i].expr->kind == ExprKind::Column) {
      for (size_t j = 0; j < names.size(); j++) {
        if (names[j] == order[i].expr->text) {
          keys[i].out = static_cast<int>(j);
          break;
        }
      }
    }
    for (size_t j = 0; j < items.size() && keys[i].out < 0; j++) {
      if (exprEqual(items[j].expr, order[i].expr)) keys[i].out = static_cast<int>(j);
    }
  }
  return keys;
}

std::vector<OutRow> projectRows(const Schema& schema, const std::vector<Row>& source,
                                const std::vector<SelectItem>& items,
                                const std::vector<OrderKey>& keys) {
  std::vector<OutRow> out;
  for (const Row& row : source) {
    Row vals;
    for (const SelectItem& it : items) vals.push_back(evalExpr(it.expr, &schema, &row));
    auto keyEval = [&](const ExprP& e) { return evalExpr(e, &schema, &row); };
    std::vector<Value> ks = sortKeysFor(keys, vals, keyEval);
    out.push_back({vals, ks});
  }
  return out;
}

void applyWindow(std::vector<OutRow>& rows, int64_t limit, int64_t offset) {
  if (offset >= static_cast<int64_t>(rows.size())) {
    rows.clear();
    return;
  }
  rows.erase(rows.begin(), rows.begin() + offset);
  if (limit >= 0 && limit < static_cast<int64_t>(rows.size())) rows.resize(static_cast<size_t>(limit));
}

Result execSelect(Database& db, const Stmt& st) {
  Table& t = lookupTable(db, st.table);
  std::vector<Row> source;
  for (const Row& row : t.rows) {
    if (matches(st.where, t.schema, row)) source.push_back(row);
  }
  std::vector<SelectItem> items = expandItems(t.schema, st.items);
  std::vector<std::string> names;
  bool grouped = !st.groupBy.empty();
  for (const SelectItem& it : items) {
    names.push_back(outputName(it));
    grouped = grouped || containsAggregate(it.expr);
  }
  std::vector<OrderKey> keys = resolveOrderKeys(st.orderBy, items, names);
  std::vector<OutRow> out = grouped ? projectGroups(t.schema, st, source, items, keys)
                                    : projectRows(t.schema, source, items, keys);
  sortRows(out, st.orderBy);
  applyWindow(out, st.limit, st.offset);
  Result res;
  res.isQuery = true;
  res.columns = names;
  for (OutRow& r : out) res.rows.push_back(r.values);
  return res;
}
}  // namespace

std::vector<Value> sortKeysFor(const std::vector<OrderKey>& keys, const Row& vals,
                               const std::function<Value(const ExprP&)>& eval) {
  std::vector<Value> ks;
  for (const OrderKey& k : keys) ks.push_back(k.out >= 0 ? vals[static_cast<size_t>(k.out)] : eval(k.expr));
  return ks;
}

Result execute(Database& db, const Stmt& st) {
  switch (st.kind) {
    case StmtKind::Create:
      db.create(newSchema(st.table, st.columns));
      return message("OK");
    case StmtKind::Insert: return execInsert(db, st);
    case StmtKind::Select: return execSelect(db, st);
    case StmtKind::Delete: return execDelete(db, st);
    default: return execUpdate(db, st);
  }
}
