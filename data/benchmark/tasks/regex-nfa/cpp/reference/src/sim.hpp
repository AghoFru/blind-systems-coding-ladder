#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "compiler.hpp"

struct Thread {
    int pc = 0;
    std::size_t start = 0;
};

class Sim {
public:
    explicit Sim(const Prog &prog);

    // Whole-string match.
    bool full_match(std::string_view text);
    // Leftmost-longest match that starts at or after from. Returns true and sets s, e if found.
    bool search(std::string_view text, std::size_t from, std::size_t &s, std::size_t &e);
    // Number of non-overlapping leftmost-longest matches.
    std::size_t count(std::string_view text);

private:
    void new_stamp();
    void add_thread(std::vector<Thread> &list, int pc, std::size_t start, std::size_t pos,
                    std::size_t len);

    const Prog &prog_;
    std::vector<Thread> cur_;
    std::vector<Thread> next_;
    std::vector<std::uint32_t> seen_;
    std::uint32_t stamp_ = 0;
    std::vector<int> stack_;
};
