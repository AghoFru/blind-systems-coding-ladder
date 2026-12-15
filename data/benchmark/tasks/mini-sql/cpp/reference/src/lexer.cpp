#include "lexer.hpp"

#include <cstring>

#include "errors.hpp"

namespace {
const int kMaxIntDigits = 18;

bool isLetter(char c) { return c == '_' || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

// Reads a quoted string at src[start]. A doubled quote stands for one quote character.
// Returns the index after the closing quote.
size_t lexString(const std::string& src, size_t start, std::string& out) {
  size_t i = start + 1;
  while (i < src.size()) {
    if (src[i] == '\'') {
      if (i + 1 < src.size() && src[i + 1] == '\'') {
        out += '\'';
        i += 2;
        continue;
      }
      return i + 1;
    }
    out += src[i++];
  }
  raise(ErrKind::Syntax, "unterminated string literal");
}

// Returns the width in bytes of the operator at src[i] and sets sym, or 0 if there is none.
size_t lexSymbol(const std::string& src, size_t i, std::string& sym) {
  if (i + 1 < src.size()) {
    std::string two = src.substr(i, 2);
    if (two == "<=" || two == ">=" || two == "<>") {
      sym = two;
      return 2;
    }
    if (two == "!=") {
      sym = "<>";
      return 2;
    }
  }
  if (src[i] != '\0' && std::strchr("(),*+-/%=<>", src[i]) != nullptr) {
    sym = std::string(1, src[i]);
    return 1;
  }
  return 0;
}

// Formats the offending byte as a character, so bytes above 127 become two UTF-8 bytes.
std::string charText(unsigned char c) {
  if (c < 0x80) return std::string(1, static_cast<char>(c));
  std::string s;
  s += static_cast<char>(0xC0 | (c >> 6));
  s += static_cast<char>(0x80 | (c & 0x3F));
  return s;
}
}  // namespace

void tokenize(const std::string& src, std::vector<Token>& toks) {
  size_t i = 0;
  while (i < src.size()) {
    char c = src[i];
    if (isSpace(c)) {
      i++;
    } else if (c == '-' && i + 1 < src.size() && src[i + 1] == '-') {
      while (i < src.size() && src[i] != '\n') i++;
    } else if (isLetter(c)) {
      std::string text;
      while (i < src.size() && (isLetter(src[i]) || isDigit(src[i]))) text += lower(src[i++]);
      toks.push_back({TokKind::Ident, text, 0});
    } else if (isDigit(c)) {
      size_t start = i;
      uint64_t n = 0;
      while (i < src.size() && isDigit(src[i])) {
        n = n * 10 + static_cast<uint64_t>(src[i] - '0');
        i++;
        if (i - start > static_cast<size_t>(kMaxIntDigits)) {
          raise(ErrKind::Syntax, "integer literal too large");
        }
      }
      toks.push_back({TokKind::Int, src.substr(start, i - start), static_cast<int64_t>(n)});
    } else if (c == '\'') {
      std::string text;
      i = lexString(src, i, text);
      toks.push_back({TokKind::String, text, 0});
    } else if (c == ';') {
      toks.push_back({TokKind::Semi, ";", 0});
      i++;
    } else {
      std::string sym;
      size_t width = lexSymbol(src, i, sym);
      if (width == 0) {
        raise(ErrKind::Syntax,
              "unexpected character '" + charText(static_cast<unsigned char>(c)) + "'");
      }
      toks.push_back({TokKind::Symbol, sym, 0});
      i += width;
    }
  }
}
