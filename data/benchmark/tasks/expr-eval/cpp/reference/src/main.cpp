#include <cstdint>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>

namespace {

enum class Ev { Ok, DivZero, Overflow };

class Parser {
public:
    explicit Parser(std::string_view s) : s_(s) {}

    std::string run() {
        skip_ws();
        if (pos_ == s_.size()) return "";
        std::int64_t v = expr();
        if (syn_col_ == 0 && peek() != -1) syntax_error();
        if (syn_col_ != 0) return "error: syntax at column " + std::to_string(syn_col_) + "\n";
        if (ev_ == Ev::DivZero) return "error: division by zero\n";
        if (ev_ == Ev::Overflow) return "error: overflow\n";
        return std::to_string(v) + "\n";
    }

private:
    std::string_view s_;
    std::size_t pos_ = 0;
    std::size_t syn_col_ = 0;  // 0 means no syntax error
    Ev ev_ = Ev::Ok;

    void syntax_error() {
        if (syn_col_ == 0) syn_col_ = pos_ + 1;
    }
    void eval_error(Ev kind) {
        if (ev_ == Ev::Ok) ev_ = kind;
    }
    void skip_ws() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t')) pos_++;
    }
    int peek() {
        skip_ws();
        return pos_ < s_.size() ? static_cast<unsigned char>(s_[pos_]) : -1;
    }

    std::int64_t number() {
        constexpr std::int64_t kMax = std::numeric_limits<std::int64_t>::max();
        std::int64_t v = 0;
        bool too_big = false;
        while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') {
            int d = s_[pos_++] - '0';
            if (too_big) continue;
            if (v > (kMax - d) / 10) too_big = true;
            else v = v * 10 + d;
        }
        if (too_big) eval_error(Ev::Overflow);
        return v;
    }

    std::int64_t unary() {
        int c = peek();
        if (c == '-' || c == '+') {
            pos_++;
            std::int64_t v = unary();
            if (c == '-' && syn_col_ == 0 && ev_ == Ev::Ok) {
                if (v == std::numeric_limits<std::int64_t>::min()) eval_error(Ev::Overflow);
                else v = -v;
            }
            return v;
        }
        if (c == '(') {
            pos_++;
            std::int64_t v = expr();
            if (syn_col_ == 0 && peek() != ')') syntax_error();
            else if (syn_col_ == 0) pos_++;
            return v;
        }
        if (c >= '0' && c <= '9') return number();
        syntax_error();
        return 0;
    }

    std::int64_t apply(int op, std::int64_t a, std::int64_t b) {
        std::int64_t r = 0;
        if (ev_ != Ev::Ok) return 0;
        bool bad = false;
        switch (op) {
        case '+': bad = __builtin_add_overflow(a, b, &r); break;
        case '-': bad = __builtin_sub_overflow(a, b, &r); break;
        case '*': bad = __builtin_mul_overflow(a, b, &r); break;
        default:
            if (b == 0) {
                eval_error(Ev::DivZero);
            } else if (b == -1) {
                if (op == '/') bad = __builtin_sub_overflow(std::int64_t{0}, a, &r);
            } else {
                r = op == '/' ? a / b : a % b;
            }
        }
        if (bad) eval_error(Ev::Overflow);
        return r;
    }

    std::int64_t term() {
        std::int64_t v = unary();
        for (;;) {
            int c = peek();
            if (syn_col_ != 0 || (c != '*' && c != '/' && c != '%')) return v;
            pos_++;
            std::int64_t rhs = unary();
            v = apply(c, v, rhs);
        }
    }

    std::int64_t expr() {
        std::int64_t v = term();
        for (;;) {
            int c = peek();
            if (syn_col_ != 0 || (c != '+' && c != '-')) return v;
            pos_++;
            std::int64_t rhs = term();
            v = apply(c, v, rhs);
        }
    }
};

}  // namespace

int main() {
    std::string in((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    std::string out;
    std::size_t start = 0;
    while (start <= in.size()) {
        std::size_t end = in.find('\n', start);
        if (end == std::string::npos) end = in.size();
        if (end > start) out += Parser(std::string_view(in).substr(start, end - start)).run();
        start = end + 1;
    }
    std::cout << out;
    return 0;
}
