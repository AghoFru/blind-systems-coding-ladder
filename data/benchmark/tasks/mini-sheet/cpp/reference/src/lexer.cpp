#include "lexer.hpp"

namespace {

bool is_word_byte(char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

std::optional<TokKind> single_kind(char c) {
    switch (c) {
        case '+': return TokKind::Plus;
        case '-': return TokKind::Minus;
        case '*': return TokKind::Star;
        case '/': return TokKind::Slash;
        case '(': return TokKind::LParen;
        case ')': return TokKind::RParen;
        case ',': return TokKind::Comma;
        case ':': return TokKind::Colon;
        case '=': return TokKind::Eq;
        case '<': return TokKind::Lt;
        case '>': return TokKind::Gt;
        default: return std::nullopt;
    }
}

// Two-byte operators must win over their one-byte prefixes.
std::optional<TokKind> double_kind(char a, char b) {
    if (a == '<' && b == '>') return TokKind::Ne;
    if (a == '<' && b == '=') return TokKind::Le;
    if (a == '>' && b == '=') return TokKind::Ge;
    return std::nullopt;
}

}  // namespace

std::optional<std::vector<Token>> tokenize(std::string_view src) {
    std::vector<Token> out;
    size_t i = 0;
    while (i < src.size()) {
        char c = src[i];
        if (c == ' ' || c == '\t') {
            ++i;
        } else if (is_word_byte(c)) {
            size_t j = i;
            while (j < src.size() && is_word_byte(src[j])) ++j;
            out.push_back({TokKind::Word, std::string(src.substr(i, j - i))});
            i = j;
        } else if (i + 1 < src.size() && double_kind(c, src[i + 1])) {
            out.push_back({*double_kind(c, src[i + 1]), ""});
            i += 2;
        } else if (auto k = single_kind(c)) {
            out.push_back({*k, ""});
            ++i;
        } else {
            return std::nullopt;
        }
    }
    return out;
}
