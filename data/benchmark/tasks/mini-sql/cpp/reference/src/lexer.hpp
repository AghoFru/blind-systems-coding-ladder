#pragma once
#include <cstdint>
#include <string>
#include <vector>

enum class TokKind { Ident, Int, String, Symbol, Semi };

// Identifiers and keywords are lower-cased. String tokens hold the unescaped contents.
struct Token {
  TokKind kind = TokKind::Ident;
  std::string text;
  int64_t intv = 0;
};

// Appends tokens to toks. On a lexical error it throws, leaving the tokens read so far.
void tokenize(const std::string& src, std::vector<Token>& toks);
