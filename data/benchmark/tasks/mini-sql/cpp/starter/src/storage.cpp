#include "storage.hpp"

#include "errors.hpp"

Table* Database::find(const std::string& name) {
  for (auto& t : tables_) {
    if (t->schema.table == name) return t.get();
  }
  return nullptr;
}

void Database::create(const Schema& schema) {
  if (find(schema.table) != nullptr) {
    raise(ErrKind::Catalog, "table \"" + schema.table + "\" already exists");
  }
  auto t = std::make_unique<Table>();
  t->schema = schema;
  tables_.push_back(std::move(t));
}

size_t Table::retain(const std::vector<bool>& keep) {
  std::vector<Row> kept;
  for (size_t i = 0; i < rows.size(); i++) {
    if (keep[i]) kept.push_back(std::move(rows[i]));
  }
  size_t removed = rows.size() - kept.size();
  rows = std::move(kept);
  return removed;
}

int Schema::findColumn(const std::string& name) const {
  for (size_t i = 0; i < columns.size(); i++) {
    if (columns[i].name == name) return static_cast<int>(i);
  }
  return -1;
}

Schema newSchema(const std::string& table, const std::vector<Column>& cols) {
  for (size_t i = 0; i < cols.size(); i++) {
    for (size_t j = 0; j < i; j++) {
      if (cols[i].name == cols[j].name) {
        raise(ErrKind::Catalog, "duplicate column \"" + cols[i].name + "\"");
      }
    }
  }
  return Schema{table, cols};
}

bool acceptsValue(ColType t, const Value& v) {
  if (v.kind == ValKind::Null) return true;
  if (v.kind == ValKind::Int) return t == ColType::Int;
  return t == ColType::Text;
}
