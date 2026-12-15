#include <iostream>
#include <iterator>
#include <string>

int main() {
    std::string input((std::istreambuf_iterator<char>(std::cin)), std::istreambuf_iterator<char>());
    // Implement the regex engine described in spec.md.
    (void)input;
    return 0;
}
