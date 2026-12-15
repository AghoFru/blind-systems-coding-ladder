#pragma once
#include <memory>
#include <string>
#include <vector>

#include "value.hpp"

using Row = std::vector<Value>;

enum class ColType { Int, Text };

struct Column {
  std::string name;
  ColType type = ColType::Int;
};

// Describes one table.
struct Schema {
  std::string table;
  std::vector<Column> columns;
  // Returns the position of a column, or -1 when the table has no such column.
  int findColumn(const std::string& name) const;
};

// Holds the rows of one table in insertion order.
struct Table {
  Schema schema;
  std::vector<Row> rows;
  void append(Row row) { rows.push_back(std::move(row)); }
  // Keeps the rows whose flag is true and returns how many rows it removed.
  size_t retain(const std::vector<bool>& keep);
};

// The set of tables, kept in creation order.
class Database {
 public:
  Table* find(const std::string& name);
  void create(const Schema& schema);

 private:
  std::vector<std::unique_ptr<Table>> tables_;
};

Schema newSchema(const std::string& table, const std::vector<Column>& cols);
// Reports whether v may be stored in a column of type t.
bool acceptsValue(ColType t, const Value& v);
