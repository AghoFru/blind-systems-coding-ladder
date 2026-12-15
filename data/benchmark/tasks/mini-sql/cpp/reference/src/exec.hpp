#pragma once
#include <functional>
#include <string>
#include <vector>

#include "ast.hpp"
#include "storage.hpp"

// What executing one statement produces. Statements without rows set message. Queries set
// isQuery with columns and rows.
struct Result {
  std::string message;
  bool isQuery = false;
  std::vector<std::string> columns;
  std::vector<Row> rows;
};

Result execute(Database& db, const Stmt& st);

// Says where the sort value of one ORDER BY item comes from: an output column when out >= 0,
// otherwise the expression evaluated against the source row.
struct OrderKey {
  int out = -1;
  ExprP expr;
};

std::vector<Value> sortKeysFor(const std::vector<OrderKey>& keys, const Row& vals,
                               const std::function<Value(const ExprP&)>& eval);
