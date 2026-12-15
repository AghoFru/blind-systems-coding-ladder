#pragma once

#include <bitset>
#include <cstddef>
#include <string_view>

using ByteSet = std::bitset<256>;

struct ReError {
    bool failed = false;
    const char *reason = "";
    std::size_t pos = 0;
};

enum class TokKind { Set, Star, Plus, Quest, Repeat, Pipe, LParen, RParen, Bol, Eol, End };

struct Token {
    TokKind kind = TokKind::End;
    std::size_t pos = 0;
    ByteSet set;
    int min = 0;
    int max = 0;  // -1 means unbounded
};

class Lexer {
public:
    explicit Lexer(std::string_view src) : src_(src) {}
    // Returns true on success. On error returns false and fills err.
    bool next(Token &t, ReError &err);

private:
    bool lex_escape(Token &t, ReError &err);
    bool lex_repeat(Token &t, ReError &err);
    bool lex_class(Token &t, ReError &err);
    bool class_endpoint(std::size_t &i, std::size_t op, int &byte, ReError &err) const;
    int read_number(std::size_t &i) const;

    std::string_view src_;
    std::size_t pos_ = 0;
};
