#pragma once
#include <cstdint>
#include <string>
#include <string_view>

enum class CommandKind { Blank, Bad, Cap, Tick, Set, Get, Touch, Del, Stats, Dump };

struct Command {
    CommandKind kind = CommandKind::Blank;
    std::string key;
    std::string value;
    int64_t first = 0;
    int64_t second = 0;
};

Command parse_line(std::string_view line);
bool parse_number(std::string_view text, int64_t& out);
