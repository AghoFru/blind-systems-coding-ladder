#include <cstdio>
#include <iostream>
#include <iterator>
#include <string>

namespace {

struct Failure {
    std::string message;
};

std::string escaped(const std::string &v) {
    std::string r;
    for (char c : v) {
        switch (c) {
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n"; break;
        case '\r': r += "\\r"; break;
        case '\t': r += "\\t"; break;
        default: r += c;
        }
    }
    return r;
}

class Parser {
public:
    explicit Parser(const std::string &d) : d_(d) {}

    std::string run() {
        std::string out;
        long rec = 0, total = 0, first = -1;
        while (i_ < d_.size()) {
            rec++;
            std::string body;
            long nf = record(body);
            if (first < 0) first = nf;
            if (nf != first) {
                throw Failure{"error: record " + std::to_string(rec) + " has " +
                              std::to_string(nf) + " fields, expected " + std::to_string(first)};
            }
            total += nf;
            out += "record " + std::to_string(rec) + " (" + std::to_string(nf) + " fields)\n" + body;
        }
        return out + "summary: " + std::to_string(rec) + " records, " + std::to_string(total) +
               " fields";
    }

private:
    const std::string &d_;
    size_t i_ = 0;
    long line_ = 1, col_ = 1;

    [[noreturn]] void fail(const char *msg) const {
        throw Failure{"error: line " + std::to_string(line_) + " col " + std::to_string(col_) +
                      ": " + msg};
    }
    bool has(char c, size_t off = 0) const { return i_ + off < d_.size() && d_[i_ + off] == c; }

    std::string quoted() {
        std::string v;
        i_++, col_++;
        for (;;) {
            if (i_ >= d_.size()) fail("unterminated quoted field");
            char c = d_[i_];
            if (c == '"') {
                if (has('"', 1)) {
                    v += '"';
                    i_ += 2, col_ += 2;
                    continue;
                }
                i_++, col_++;
                break;
            }
            v += c;
            i_++;
            if (c == '\n') line_++, col_ = 1;
            else col_++;
        }
        if (i_ < d_.size() && !has(',') && !has('\n') && !(has('\r') && has('\n', 1)))
            fail("characters after closing quote");
        return v;
    }

    std::string unquoted() {
        std::string v;
        while (i_ < d_.size() && !has(',') && !has('\n') && !has('\r')) {
            if (has('"')) fail("quote in unquoted field");
            v += d_[i_++];
            col_++;
        }
        if (has('\r') && !has('\n', 1)) fail("bare carriage return");
        return v;
    }

    long record(std::string &body) {
        long nf = 0;
        for (;;) {
            std::string v = has('"') ? quoted() : unquoted();
            nf++;
            body += "  [" + std::to_string(nf) + "] " + std::to_string(v.size()) + ":" +
                    escaped(v) + "\n";
            if (has(',')) {
                i_++, col_++;
                continue;
            }
            if (i_ < d_.size()) {
                i_ += has('\r') ? 2 : 1;
                line_++, col_ = 1;
            }
            return nf;
        }
    }
};

} // namespace

int main() {
    std::string input{std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
    std::string result;
    try {
        result = Parser(input).run();
    } catch (const Failure &f) {
        result = f.message;
    }
    result += '\n';
    std::fwrite(result.data(), 1, result.size(), stdout);
    return 0;
}
