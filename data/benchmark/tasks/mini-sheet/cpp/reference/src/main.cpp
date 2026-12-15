#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "eval.hpp"
#include "parser.hpp"
#include "store.hpp"

namespace {

bool is_ws(char c) { return c == ' ' || c == '\t'; }

struct Word {
    size_t begin, end;
};

std::vector<Word> split_words(std::string_view line) {
    std::vector<Word> words;
    size_t i = 0;
    while (i < line.size()) {
        if (is_ws(line[i])) { ++i; continue; }
        size_t j = i;
        while (j < line.size() && !is_ws(line[j])) ++j;
        words.push_back({i, j});
        i = j;
    }
    return words;
}

// Digits with optional leading '-'. Fails when the value does not fit in int64.
// Accumulating downward lets INT64_MIN parse without a wider type.
bool parse_integer(std::string_view s, int64_t& out) {
    bool neg = !s.empty() && s[0] == '-';
    std::string_view digits = neg ? s.substr(1) : s;
    if (digits.empty()) return false;
    int64_t v = 0;
    for (char c : digits) {
        if (c < '0' || c > '9') return false;
        if (__builtin_mul_overflow(v, int64_t{10}, &v)) return false;
        if (__builtin_sub_overflow(v, int64_t{c - '0'}, &v)) return false;
    }
    if (!neg && __builtin_sub_overflow(int64_t{0}, v, &v)) return false;
    out = v;
    return true;
}

class Session {
public:
    Session() : engine_(store_) {}

    void run_line(std::string_view line) {
        auto words = split_words(line);
        if (words.empty()) return;
        auto word = [&](size_t i) { return line.substr(words[i].begin, words[i].end - words[i].begin); };
        std::string_view cmd = word(0);
        if (cmd == "set" && words.size() >= 2) {
            do_set(line, words[1], word(1));
        } else if ((cmd == "get" || cmd == "clear" || cmd == "print") && words.size() == 2) {
            do_unary(cmd, word(1));
        } else {
            out_ += "error: command\n";
        }
    }

    const std::string& output() const { return out_; }

private:
    Store store_;
    Engine engine_;
    std::string out_;

    void parse_error(std::string_view ref) {
        out_ += "error: parse ";
        out_ += ref;
        out_ += '\n';
    }

    void do_set(std::string_view line, const Word& ref_word, std::string_view ref_text) {
        auto ref = parse_ref(ref_text);
        if (!ref) { out_ += "error: ref\n"; return; }
        size_t b = ref_word.end;
        while (b < line.size() && is_ws(line[b])) ++b;
        size_t e = line.size();
        while (e > b && is_ws(line[e - 1])) --e;
        std::string_view content = line.substr(b, e - b);
        Cell cell;
        if (content.empty()) { parse_error(ref_text); return; }
        if (content[0] == '=') {
            std::shared_ptr<const Expr> expr = parse_formula(content.substr(1));
            if (!expr) { parse_error(ref_text); return; }
            cell.kind = CellKind::Formula;
            cell.deps = dependencies(*expr);
            cell.formula = std::move(expr);
        } else if (int64_t n = 0; parse_integer(content, n)) {
            cell.kind = CellKind::Int;
            cell.num = n;
        } else if (looks_numeric(content)) {
            parse_error(ref_text);  // well-formed integer that overflows
            return;
        } else {
            cell.kind = CellKind::Text;
            cell.text = std::string(content);
        }
        store_.put(*ref, std::move(cell));
    }

    static bool looks_numeric(std::string_view s) {
        if (!s.empty() && s[0] == '-') s.remove_prefix(1);
        if (s.empty()) return false;
        for (char c : s) {
            if (c < '0' || c > '9') return false;
        }
        return true;
    }

    void do_unary(std::string_view cmd, std::string_view arg) {
        if (cmd == "print") {
            auto range = parse_range(arg);
            if (!range) { out_ += "error: ref\n"; return; }
            print_range(*range);
            return;
        }
        auto ref = parse_ref(arg);
        if (!ref) { out_ += "error: ref\n"; return; }
        if (cmd == "clear") {
            store_.clear(*ref);
        } else {
            out_ += engine_.display(*ref);
            out_ += '\n';
        }
    }

    void print_range(const Range& r) {
        for (int row = r.lo.row; row <= r.hi.row; ++row) {
            for (int col = r.lo.col; col <= r.hi.col; ++col) {
                if (col != r.lo.col) out_ += '\t';
                out_ += engine_.display(CellRef{col, row});
            }
            out_ += '\n';
        }
    }
};

std::string read_all_stdin() {
    std::string data;
    char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, stdin)) > 0) data.append(buf, n);
    return data;
}

}  // namespace

int main() {
    const std::string input = read_all_stdin();
    Session session;
    size_t pos = 0;
    while (pos < input.size()) {
        size_t nl = input.find('\n', pos);
        size_t end = nl == std::string::npos ? input.size() : nl;
        std::string_view line(input.data() + pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        session.run_line(line);
        pos = end + 1;
    }
    std::fwrite(session.output().data(), 1, session.output().size(), stdout);
    return 0;
}
