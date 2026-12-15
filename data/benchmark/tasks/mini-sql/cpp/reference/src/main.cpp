#include <cstdio>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include "errors.hpp"
#include "exec.hpp"
#include "format.hpp"
#include "lexer.hpp"
#include "parser.hpp"

namespace {
// Cuts the token stream at semicolons. rest receives the tokens after the last semicolon.
std::vector<std::vector<Token>> splitStatements(const std::vector<Token>& toks,
                                                std::vector<Token>& rest) {
  std::vector<std::vector<Token>> stmts;
  size_t start = 0;
  for (size_t i = 0; i < toks.size(); i++) {
    if (toks[i].kind != TokKind::Semi) continue;
    if (i > start) stmts.emplace_back(toks.begin() + static_cast<long>(start), toks.begin() + static_cast<long>(i));
    start = i + 1;
  }
  rest.assign(toks.begin() + static_cast<long>(start), toks.end());
  return stmts;
}

void runStatement(Database& db, const std::vector<Token>& toks, std::string& out) {
  try {
    out += formatResult(execute(db, parseStatement(toks))) + "\n";
  } catch (const SqlError& e) {
    out += "error: " + e.msg + "\n";
  }
}
}  // namespace

int main() {
  std::string src((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
  std::string out;
  std::vector<Token> toks;
  std::string lexErr;
  try {
    tokenize(src, toks);
  } catch (const SqlError& e) {
    lexErr = e.msg;
  }
  std::vector<Token> rest;
  auto stmts = splitStatements(toks, rest);
  Database db;
  for (const auto& s : stmts) runStatement(db, s, out);
  if (!lexErr.empty()) out += "error: " + lexErr + "\n";
  else if (!rest.empty()) out += "error: incomplete statement\n";
  std::fwrite(out.data(), 1, out.size(), stdout);
  return 0;
}
