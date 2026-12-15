#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class TokKind {
    Word, Plus, Minus, Star, Slash, LParen, RParen, Comma, Colon,
    Eq, Ne, Lt, Le, Gt, Ge
};

struct Token {
    TokKind kind;
    std::string text;  // only filled for Word
};

// Returns nullopt when the text has a byte that cannot start any token.
std::optional<std::vector<Token>> tokenize(std::string_view src);
