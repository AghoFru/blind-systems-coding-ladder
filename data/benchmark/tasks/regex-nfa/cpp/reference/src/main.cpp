#include <cstdio>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>

#include "compiler.hpp"
#include "parser.hpp"
#include "sim.hpp"

namespace {

struct Pattern {
    Ast ast;
    Prog prog;
    std::unique_ptr<Sim> sim;
};

void pattern_load(Pattern &p, std::string_view src) {
    p.sim.reset();
    ReError err;
    if (!parse_regex(src, p.ast, err)) {
        std::printf("error: %s at %zu\n", err.reason, err.pos);
        return;
    }
    if (!compile_regex(p.ast.root, p.prog)) {
        std::printf("error: pattern too large at 0\n");
        return;
    }
    p.sim = std::make_unique<Sim>(p.prog);
}

void run_command(Pattern &p, std::string_view word, std::string_view arg) {
    if (!p.sim) return;
    if (word == "match") {
        std::puts(p.sim->full_match(arg) ? "yes" : "no");
    } else if (word == "search") {
        std::size_t s = 0;
        std::size_t e = 0;
        if (p.sim->search(arg, 0, s, e)) {
            std::printf("found %zu %zu\n", s, e);
        } else {
            std::puts("none");
        }
    } else if (word == "count") {
        std::printf("%zu\n", p.sim->count(arg));
    }
}

void handle_line(Pattern &p, std::string_view line) {
    std::size_t wlen = line.find(' ');
    if (wlen == std::string_view::npos) wlen = line.size();
    std::string_view word = line.substr(0, wlen);
    std::string_view arg = wlen < line.size() ? line.substr(wlen + 1) : std::string_view();
    if (word == "pattern") {
        pattern_load(p, arg);
    } else {
        run_command(p, word, arg);
    }
}

}  // namespace

int main() {
    std::string input((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    Pattern pat;
    std::string_view all(input);
    std::size_t start = 0;
    while (start < all.size()) {
        std::size_t end = all.find('\n', start);
        if (end == std::string_view::npos) end = all.size();
        handle_line(pat, all.substr(start, end - start));
        start = end + 1;
    }
    return 0;
}
