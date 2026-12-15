#include "parser.hpp"

#include <string>

#include "lexer.hpp"

namespace {

struct ParseError {};

std::optional<Func> func_of(const std::string& w) {
    if (w == "SUM") return Func::Sum;
    if (w == "MIN") return Func::Min;
    if (w == "MAX") return Func::Max;
    if (w == "COUNT") return Func::Count;
    if (w == "IF") return Func::If;
    return std::nullopt;
}

bool all_digits(const std::string& w) {
    for (char c : w) {
        if (c < '0' || c > '9') return false;
    }
    return !w.empty();
}

std::unique_ptr<Expr> make(ExprKind k) {
    auto e = std::make_unique<Expr>();
    e->kind = k;
    return e;
}

class Parser {
public:
    explicit Parser(std::vector<Token> toks) : toks_(std::move(toks)) {}

    std::unique_ptr<Expr> run() {
        auto e = cmp();
        if (pos_ != toks_.size()) throw ParseError{};
        return e;
    }

private:
    std::vector<Token> toks_;
    size_t pos_ = 0;

    bool at(TokKind k, size_t ahead = 0) const {
        return pos_ + ahead < toks_.size() && toks_[pos_ + ahead].kind == k;
    }
    const Token& next() {
        if (pos_ >= toks_.size()) throw ParseError{};
        return toks_[pos_++];
    }
    void expect(TokKind k) {
        if (!at(k)) throw ParseError{};
        ++pos_;
    }

    static std::unique_ptr<Expr> binary(ExprKind kind, Op op, std::unique_ptr<Expr> l,
                                        std::unique_ptr<Expr> r) {
        auto e = make(kind);
        e->op = op;
        e->kids.push_back(std::move(l));
        e->kids.push_back(std::move(r));
        return e;
    }

    std::optional<Op> cmp_op() const {
        if (pos_ >= toks_.size()) return std::nullopt;
        switch (toks_[pos_].kind) {
            case TokKind::Eq: return Op::Eq;
            case TokKind::Ne: return Op::Ne;
            case TokKind::Lt: return Op::Lt;
            case TokKind::Le: return Op::Le;
            case TokKind::Gt: return Op::Gt;
            case TokKind::Ge: return Op::Ge;
            default: return std::nullopt;
        }
    }

    // Comparison is not chainable: at most one operator.
    std::unique_ptr<Expr> cmp() {
        auto l = sum();
        if (auto op = cmp_op()) {
            ++pos_;
            return binary(ExprKind::Compare, *op, std::move(l), sum());
        }
        return l;
    }

    std::unique_ptr<Expr> sum() {
        auto l = prod();
        while (at(TokKind::Plus) || at(TokKind::Minus)) {
            Op op = next().kind == TokKind::Plus ? Op::Add : Op::Sub;
            l = binary(ExprKind::Binary, op, std::move(l), prod());
        }
        return l;
    }

    std::unique_ptr<Expr> prod() {
        auto l = unary();
        while (at(TokKind::Star) || at(TokKind::Slash)) {
            Op op = next().kind == TokKind::Star ? Op::Mul : Op::Div;
            l = binary(ExprKind::Binary, op, std::move(l), unary());
        }
        return l;
    }

    std::unique_ptr<Expr> unary() {
        if (!at(TokKind::Minus)) return primary();
        ++pos_;
        auto e = make(ExprKind::Neg);
        e->kids.push_back(unary());
        return e;
    }

    std::unique_ptr<Expr> number(const std::string& w) {
        int64_t n = 0;
        for (char c : w) {
            int d = c - '0';
            if (__builtin_mul_overflow(n, int64_t{10}, &n) || __builtin_add_overflow(n, int64_t{d}, &n)) {
                throw ParseError{};
            }
        }
        auto e = make(ExprKind::Num);
        e->num = n;
        return e;
    }

    std::unique_ptr<Expr> primary() {
        if (at(TokKind::LParen)) {
            ++pos_;
            auto e = cmp();
            expect(TokKind::RParen);
            return e;
        }
        if (!at(TokKind::Word)) throw ParseError{};
        const std::string w = next().text;
        if (all_digits(w)) return number(w);
        if (auto f = func_of(w)) return call(*f);
        if (!looks_like_ref(w)) throw ParseError{};
        auto e = make(ExprKind::Ref);
        e->ref = parse_ref(w);
        return e;
    }

    std::unique_ptr<Expr> call(Func f) {
        expect(TokKind::LParen);
        auto e = make(ExprKind::Call);
        e->func = f;
        for (;;) {
            e->kids.push_back(argument(f != Func::If));
            if (at(TokKind::Comma)) {
                ++pos_;
            } else {
                expect(TokKind::RParen);
                break;
            }
        }
        if (f == Func::If && e->kids.size() != 3) throw ParseError{};
        return e;
    }

    bool is_ref_word(size_t ahead) const {
        return at(TokKind::Word, ahead) && looks_like_ref(toks_[pos_ + ahead].text);
    }
    bool ends_arg(size_t ahead) const { return at(TokKind::Comma, ahead) || at(TokKind::RParen, ahead); }

    std::unique_ptr<Expr> range_arg(size_t corner_count) {
        auto e = make(ExprKind::Range);
        auto a = parse_ref(toks_[pos_].text);
        auto b = corner_count == 2 ? parse_ref(toks_[pos_ + 2].text) : a;
        if (a && b) e->range = make_range(*a, *b);
        pos_ += corner_count == 2 ? 3 : 1;
        return e;
    }

    // A lone reference or REF:REF is a range argument only when it fills the whole argument.
    std::unique_ptr<Expr> argument(bool allow_range) {
        if (allow_range && is_ref_word(0)) {
            if (at(TokKind::Colon, 1)) {
                if (!is_ref_word(2) || !ends_arg(3)) throw ParseError{};
                return range_arg(2);
            }
            if (ends_arg(1)) return range_arg(1);
        }
        return cmp();
    }
};

}  // namespace

std::unique_ptr<Expr> parse_formula(std::string_view src) {
    auto toks = tokenize(src);
    if (!toks) return nullptr;
    try {
        return Parser(std::move(*toks)).run();
    } catch (const ParseError&) {
        return nullptr;
    }
}
