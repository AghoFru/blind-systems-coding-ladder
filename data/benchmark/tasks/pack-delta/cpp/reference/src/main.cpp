#include <cstdio>
#include <string>

#include "commands.hpp"

int main() {
    std::string input;
    char chunk[65536];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof chunk, stdin)) > 0) {
        input.append(chunk, n);
    }
    std::string out = run_script(input);
    if (!out.empty()) {
        std::fwrite(out.data(), 1, out.size(), stdout);
    }
    return 0;
}
