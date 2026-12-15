#include "parser.hpp"

#include <functional>
#include <map>
#include <set>

#include "errors.hpp"

namespace {
const std::set<std::string> kReserved = {
    "select", "from", "where", "group", "by",     "order", "limit", "offset",
    "asc",    "desc", "insert", "into",  "values", "update", "set",  "delete",
    "create", "table", "and",   "or",    "not",    "is",    "null", "as"};

const std::map<std::string, AggFunc> kAggNames = {
    {"count", AggFunc::Count}, {"sum", AggFunc::Sum}, {"min", AggFunc::Min}, {"max", AggFunc::Max}};

struct OpSpec {
  const char* text;
  Op op;
  bool word;
};

// Binary operator levels from the loosest to the tightest binding. Level kNotLevel holds the
// prefix NOT and level kCmpLevel also takes IS [NOT] NULL.
const size_t kNotLevel = 2;
const size_t kCmpLevel = 3;
const std::vector<std::vector<OpSpec>> kLevels = {
    {{"or", Op::Or, true}},
    {{"and", Op::And, true}},
    {},
    {{"=", Op::Eq, false}, {"<>", Op::Ne, false}, {"<=", Op::Le, false}, {">=", Op::Ge, false},
     {"<", Op::Lt, false}, {">", Op::Gt, false}},
    {{"+", Op::Add, false}, {"-", Op::Sub, false}},
    {{"*", Op::Mul, false}, {"/", Op::Div, false}, {"%", Op::Mod, false}},
};

class Parser {
 public:
  explicit Parser(const std::vector<Token>& toks) : toks_(toks) {}
  Stmt statement();

 private:
  const std::vector<Token>& toks_;
  size_t pos_ = 0;

  [[noreturn]] void syntaxError() const;
  bool peekKeyword(const std::string& kw) const;
  bool acceptKeyword(const std::string& kw);
  void expectKeyword(const std::string& kw);
  bool peekSymbol(const std::string& sym) const;
  bool acceptSymbol(const std::string& sym);
  void expectSymbol(const std::string& sym);
  std::string expectIdent();
  int64_t expectInt();
  void commaList(const std::function<void()>& item);
  ExprP optionalWhere();
  Stmt parseCreate();
  Stmt parseInsert();
  Stmt parseSelect();
  std::vector<OrderItem> parseOrderList();
  Stmt parseDelete();
  Stmt parseUpdate();
  const OpSpec* matchOp(const std::vector<OpSpec>& specs);
  ExprP parseExpr() { return parseLevel(0); }
  ExprP parseLevel(size_t level);
  ExprP parseUnary();
  ExprP parsePrimary();
  ExprP parseNameOrCall();
};

Stmt Parser::statement() {
  Stmt st;
  if (acceptKeyword("create")) st = parseCreate();
  else if (acceptKeyword("insert")) st = parseInsert();
  else if (acceptKeyword("select")) st = parseSelect();
  else if (acceptKeyword("delete")) st = parseDelete();
  else if (acceptKeyword("update")) st = parseUpdate();
  else syntaxError();
  if (pos_ < toks_.size()) syntaxError();
  return st;
}

void Parser::syntaxError() const {
  if (pos_ < toks_.size()) raise(ErrKind::Syntax, "syntax error near '" + toks_[pos_].text + "'");
  raise(ErrKind::Syntax, "syntax error at end of statement");
}

bool Parser::peekKeyword(const std::string& kw) const {
  return pos_ < toks_.size() && toks_[pos_].kind == TokKind::Ident && toks_[pos_].text == kw;
}

bool Parser::acceptKeyword(const std::string& kw) {
  if (!peekKeyword(kw)) return false;
  pos_++;
  return true;
}

void Parser::expectKeyword(const std::string& kw) {
  if (!acceptKeyword(kw)) syntaxError();
}

bool Parser::peekSymbol(const std::string& sym) const {
  return pos_ < toks_.size() && toks_[pos_].kind == TokKind::Symbol && toks_[pos_].text == sym;
}

bool Parser::acceptSymbol(const std::string& sym) {
  if (!peekSymbol(sym)) return false;
  pos_++;
  return true;
}

void Parser::expectSymbol(const std::string& sym) {
  if (!acceptSymbol(sym)) syntaxError();
}

std::string Parser::expectIdent() {
  if (pos_ < toks_.size() && toks_[pos_].kind == TokKind::Ident && !kReserved.count(toks_[pos_].text)) {
    return toks_[pos_++].text;
  }
  syntaxError();
}

int64_t Parser::expectInt() {
  if (pos_ < toks_.size() && toks_[pos_].kind == TokKind::Int) return toks_[pos_++].intv;
  syntaxError();
}

// Calls item once, then again after every comma.
void Parser::commaList(const std::function<void()>& item) {
  do item();
  while (acceptSymbol(","));
}

// Parses WHERE <expr> when the keyword is present.
ExprP Parser::optionalWhere() {
  if (!acceptKeyword("where")) return nullptr;
  return parseExpr();
}

Stmt Parser::parseCreate() {
  Stmt st;
  st.kind = StmtKind::Create;
  expectKeyword("table");
  st.table = expectIdent();
  expectSymbol("(");
  commaList([&] {
    Column col;
    col.name = expectIdent();
    if (acceptKeyword("int") || acceptKeyword("integer")) col.type = ColType::Int;
    else if (acceptKeyword("text")) col.type = ColType::Text;
    else syntaxError();
    st.columns.push_back(col);
  });
  expectSymbol(")");
  return st;
}

Stmt Parser::parseInsert() {
  Stmt st;
  st.kind = StmtKind::Insert;
  expectKeyword("into");
  st.table = expectIdent();
  if (acceptSymbol("(")) {
    commaList([&] { st.insertCols.push_back(expectIdent()); });
    expectSymbol(")");
  }
  expectKeyword("values");
  commaList([&] {
    std::vector<ExprP> row;
    expectSymbol("(");
    commaList([&] { row.push_back(parseExpr()); });
    st.rows.push_back(row);
    expectSymbol(")");
  });
  return st;
}

Stmt Parser::parseSelect() {
  Stmt st;
  st.kind = StmtKind::Select;
  st.limit = -1;
  commaList([&] {
    SelectItem item;
    item.star = acceptSymbol("*");
    if (!item.star) {
      item.expr = parseExpr();
      if (acceptKeyword("as")) item.alias = expectIdent();
    }
    st.items.push_back(item);
  });
  expectKeyword("from");
  st.table = expectIdent();
  st.where = optionalWhere();
  if (acceptKeyword("group")) {
    expectKeyword("by");
    commaList([&] { st.groupBy.push_back(parseExpr()); });
  }
  if (acceptKeyword("order")) {
    expectKeyword("by");
    st.orderBy = parseOrderList();
  }
  if (acceptKeyword("limit")) {
    st.limit = expectInt();
    if (acceptKeyword("offset")) st.offset = expectInt();
  }
  return st;
}

std::vector<OrderItem> Parser::parseOrderList() {
  std::vector<OrderItem> list;
  bool desc = false;
  commaList([&] {
    ExprP e = parseExpr();
    if (acceptKeyword("desc")) desc = true;
    else if (acceptKeyword("asc")) desc = false;
    list.push_back({e, desc});
  });
  return list;
}

Stmt Parser::parseDelete() {
  Stmt st;
  st.kind = StmtKind::Delete;
  expectKeyword("from");
  st.table = expectIdent();
  st.where = optionalWhere();
  return st;
}

Stmt Parser::parseUpdate() {
  Stmt st;
  st.kind = StmtKind::Update;
  st.table = expectIdent();
  expectKeyword("set");
  commaList([&] {
    std::string name = expectIdent();
    expectSymbol("=");
    st.sets.push_back({name, parseExpr()});
  });
  st.where = optionalWhere();
  return st;
}

const OpSpec* Parser::matchOp(const std::vector<OpSpec>& specs) {
  for (const OpSpec& s : specs) {
    if (s.word ? acceptKeyword(s.text) : acceptSymbol(s.text)) return &s;
  }
  return nullptr;
}

ExprP Parser::parseLevel(size_t level) {
  if (level == kLevels.size()) return parseUnary();
  if (level == kNotLevel && acceptKeyword("not")) {
    auto e = makeExpr(ExprKind::Unary);
    e->op = Op::Not;
    e->left = parseLevel(level);
    return e;
  }
  ExprP left = parseLevel(level + 1);
  while (const OpSpec* spec = matchOp(kLevels[level])) {
    auto e = makeExpr(ExprKind::Binary);
    e->op = spec->op;
    e->left = left;
    e->right = parseLevel(level + 1);
    left = e;
    if (level == kCmpLevel) return left;  // comparisons do not chain
  }
  if (level == kCmpLevel && acceptKeyword("is")) {
    auto e = makeExpr(ExprKind::IsNull);
    e->negated = acceptKeyword("not");
    expectKeyword("null");
    e->left = left;
    left = e;
  }
  return left;
}

ExprP Parser::parseUnary() {
  if (acceptSymbol("-")) {
    auto e = makeExpr(ExprKind::Unary);
    e->op = Op::Neg;
    e->left = parseUnary();
    return e;
  }
  return parsePrimary();
}

ExprP Parser::parsePrimary() {
  if (pos_ >= toks_.size()) syntaxError();
  const Token tok = toks_[pos_];
  if (tok.kind == TokKind::Int) {
    pos_++;
    auto e = makeExpr(ExprKind::Int);
    e->intv = tok.intv;
    return e;
  }
  if (tok.kind == TokKind::String) {
    pos_++;
    auto e = makeExpr(ExprKind::Text);
    e->text = tok.text;
    return e;
  }
  if (acceptKeyword("null")) return makeExpr(ExprKind::Null);
  if (acceptSymbol("(")) {
    ExprP e = parseExpr();
    expectSymbol(")");
    return e;
  }
  if (tok.kind == TokKind::Ident) return parseNameOrCall();
  syntaxError();
}

// Parses a column reference or an aggregate call.
ExprP Parser::parseNameOrCall() {
  std::string name = expectIdent();
  if (!acceptSymbol("(")) {
    auto e = makeExpr(ExprKind::Column);
    e->text = name;
    return e;
  }
  auto it = kAggNames.find(name);
  if (it == kAggNames.end()) raise(ErrKind::Syntax, "unknown function \"" + name + "\"");
  auto e = makeExpr(ExprKind::Agg);
  e->agg = it->second;
  if (acceptSymbol("*")) {
    if (e->agg != AggFunc::Count) syntaxError();
    e->star = true;
  } else {
    e->left = parseExpr();
  }
  expectSymbol(")");
  return e;
}
}  // namespace

Stmt parseStatement(const std::vector<Token>& toks) { return Parser(toks).statement(); }
