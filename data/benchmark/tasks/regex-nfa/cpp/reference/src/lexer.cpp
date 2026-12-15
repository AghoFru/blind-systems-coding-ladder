#include "lexer.hpp"

#include <cstring>

namespace {

constexpr int kMaxRepeat = 100;
constexpr int kSaturate = 1000;

bool fail(ReError &err, const char *reason, std::size_t pos) {
    err.failed = true;
    err.reason = reason;
    err.pos = pos;
    return false;
}

bool is_class_escape(int c) { return c == 'd' || c == 'w' || c == 's'; }

void add_range(ByteSet &s, int lo, int hi) {
    for (int c = lo; c <= hi; c++) s.set(static_cast<std::size_t>(c));
}

void add_class_escape(ByteSet &s, int e) {
    if (e == 'd') {
        add_range(s, '0', '9');
    } else if (e == 'w') {
        add_range(s, '0', '9');
        add_range(s, 'a', 'z');
        add_range(s, 'A', 'Z');
        s.set('_');
    } else {
        for (const char *p = " \t\n\r\f\v"; *p; p++) s.set(static_cast<unsigned char>(*p));
    }
}

// Byte denoted by a backslash escape that names a single byte, or -1.
int escape_byte(int e) {
    if (e == 't') return '\t';
    if (e == 'n') return '\n';
    if (e != 0 && std::strchr("\\.*+?()[]{}|^$-", e) != nullptr) return e;
    return -1;
}

}  // namespace

bool Lexer::lex_escape(Token &t, ReError &err) {
    std::size_t at = pos_;
    if (at + 1 >= src_.size()) return fail(err, "trailing backslash", at);
    int e = static_cast<unsigned char>(src_[at + 1]);
    t.kind = TokKind::Set;
    if (is_class_escape(e)) {
        add_class_escape(t.set, e);
    } else {
        int b = escape_byte(e);
        if (b < 0) return fail(err, "bad escape", at);
        t.set.set(static_cast<std::size_t>(b));
    }
    pos_ = at + 2;
    return true;
}

// Reads a decimal number at i, saturating. Returns -1 if there is no digit.
int Lexer::read_number(std::size_t &i) const {
    if (i >= src_.size() || src_[i] < '0' || src_[i] > '9') return -1;
    int v = 0;
    while (i < src_.size() && src_[i] >= '0' && src_[i] <= '9') {
        v = v * 10 + (src_[i] - '0');
        if (v > kSaturate) v = kSaturate;
        i++;
    }
    return v;
}

bool Lexer::lex_repeat(Token &t, ReError &err) {
    std::size_t at = pos_;
    std::size_t i = at + 1;
    int lo = read_number(i);
    if (lo < 0) return fail(err, "bad repeat", at);
    int hi = lo;
    if (i < src_.size() && src_[i] == ',') {
        i++;
        hi = read_number(i);
    }
    if (i >= src_.size() || src_[i] != '}') return fail(err, "bad repeat", at);
    i++;
    if (lo > kMaxRepeat || hi > kMaxRepeat) return fail(err, "repeat too large", at);
    if (hi >= 0 && lo > hi) return fail(err, "bad repeat", at);
    t.kind = TokKind::Repeat;
    t.min = lo;
    t.max = hi;  // -1 when the form is {m,}
    pos_ = i;
    return true;
}

bool Lexer::class_endpoint(std::size_t &i, std::size_t op, int &byte, ReError &err) const {
    if (src_[i] != '\\') {
        byte = static_cast<unsigned char>(src_[i]);
        i++;
        return true;
    }
    if (i + 1 >= src_.size()) return fail(err, "trailing backslash", i);
    int e = static_cast<unsigned char>(src_[i + 1]);
    if (is_class_escape(e)) return fail(err, "bad range", op);
    int b = escape_byte(e);
    if (b < 0) return fail(err, "bad escape", i);
    byte = b;
    i += 2;
    return true;
}

bool Lexer::lex_class(Token &t, ReError &err) {
    std::size_t start = pos_;
    std::size_t i = start + 1;
    bool negate = false;
    if (i < src_.size() && src_[i] == '^') {
        negate = true;
        i++;
    }
    if (i < src_.size() && src_[i] == ']') return fail(err, "empty class", start);
    bool first = true;
    int prev = -1;  // previous item when it is a single byte
    for (;;) {
        if (i >= src_.size()) return fail(err, "unterminated class", start);
        int c = static_cast<unsigned char>(src_[i]);
        if (c == ']') {
            i++;
            break;
        }
        bool last = i + 1 < src_.size() && src_[i + 1] == ']';
        if (c == '-' && !first && !last) {
            std::size_t op = i;
            if (prev < 0) return fail(err, "bad range", op);
            i++;
            if (i >= src_.size()) return fail(err, "unterminated class", start);
            int hi = 0;
            if (!class_endpoint(i, op, hi, err)) return false;
            if (prev > hi) return fail(err, "bad range", op);
            add_range(t.set, prev, hi);
            prev = -1;
            continue;
        }
        first = false;
        if (c != '\\') {
            t.set.set(static_cast<std::size_t>(c));
            prev = c;
            i++;
            continue;
        }
        if (i + 1 >= src_.size()) return fail(err, "trailing backslash", i);
        int e = static_cast<unsigned char>(src_[i + 1]);
        if (is_class_escape(e)) {
            add_class_escape(t.set, e);
            prev = -1;
        } else {
            int b = escape_byte(e);
            if (b < 0) return fail(err, "bad escape", i);
            t.set.set(static_cast<std::size_t>(b));
            prev = b;
        }
        i += 2;
    }
    if (negate) t.set.flip();
    t.kind = TokKind::Set;
    pos_ = i;
    return true;
}

bool Lexer::next(Token &t, ReError &err) {
    t = Token{};
    t.pos = pos_;
    if (pos_ >= src_.size()) {
        t.kind = TokKind::End;
        return true;
    }
    int c = static_cast<unsigned char>(src_[pos_]);
    auto simple = [&](TokKind k) {
        t.kind = k;
        pos_++;
        return true;
    };
    switch (c) {
        case '*': return simple(TokKind::Star);
        case '+': return simple(TokKind::Plus);
        case '?': return simple(TokKind::Quest);
        case '|': return simple(TokKind::Pipe);
        case '(': return simple(TokKind::LParen);
        case ')': return simple(TokKind::RParen);
        case '^': return simple(TokKind::Bol);
        case '$': return simple(TokKind::Eol);
        case '{': return lex_repeat(t, err);
        case '[': return lex_class(t, err);
        case '\\': return lex_escape(t, err);
        case '.':
            t.set.set();
            t.set.reset('\n');
            return simple(TokKind::Set);
        default:
            t.set.set(static_cast<std::size_t>(c));
            return simple(TokKind::Set);
    }
}
