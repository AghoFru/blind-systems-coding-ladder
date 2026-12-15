#include <iostream>
#include <iterator>
#include <string>

#include "commands.hpp"

int main() {
    std::ios::sync_with_stdio(false);
    std::string input{std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
    Session session;
    std::size_t start = 0;
    while (start < input.size()) {
        std::size_t end = input.find('\n', start);
        if (end == std::string::npos) {
            end = input.size();
        }
        session.run_line(std::string_view(input).substr(start, end - start), std::cout);
        start = end + 1;
    }
    std::cout.flush();
    return 0;
}
