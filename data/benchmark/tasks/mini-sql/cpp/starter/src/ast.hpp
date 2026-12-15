#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "storage.hpp"

enum class ExprKind { Int, Text, Null, Column, Unary, Binary, IsNull, Agg };
enum class Op { Add, Sub, Mul, Div, Mod, Eq, Ne, Lt, Le, Gt, Ge, And, Or, Not, Neg };
enum class AggFunc { Count, Sum, Min, Max };

struct Expr;
using ExprP = std::shared_ptr<Expr>;

// A tagged expression node. Which fields are used depends on kind.
struct Expr {
  ExprKind kind = ExprKind::Int;
  int64_t intv = 0;
  std::string text;  // text literal or column name
  Op op = Op::Add;
  AggFunc agg = AggFunc::Count;
  ExprP left;  // operand of unary operators, IS NULL and aggregates
  ExprP right;
  bool negated = false;  // IS NOT NULL
  bool star = false;     // COUNT(*)
};

enum class StmtKind { Create, Insert, Select, Delete, Update };

struct SelectItem {
  ExprP expr;
  bool star = false;
  std::string alias;
};

struct OrderItem {
  ExprP expr;
  bool desc = false;
};

struct Assignment {
  std::string column;
  ExprP value;
};

// A parsed statement. limit is -1 when absent.
struct Stmt {
  StmtKind kind = StmtKind::Create;
  std::string table;
  std::vector<Column> columns;
  std::vector<std::string> insertCols;
  std::vector<std::vector<ExprP>> rows;
  std::vector<SelectItem> items;
  ExprP where;
  std::vector<ExprP> groupBy;
  std::vector<OrderItem> orderBy;
  int64_t limit = 0;
  int64_t offset = 0;
  std::vector<Assignment> sets;
};

ExprP makeExpr(ExprKind kind);
bool exprEqual(const ExprP& a, const ExprP& b);
bool containsAggregate(const ExprP& e);
