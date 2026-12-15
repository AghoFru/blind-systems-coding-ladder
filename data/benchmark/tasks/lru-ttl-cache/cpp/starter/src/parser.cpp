#include "parser.hpp"

#include <vector>

namespace {
const size_t kMaxDigits = 10;
const int64_t kMaxNumber = 1000000000;
const size_t kMaxKeyLen = 64;
const size_t kMaxValueLen = 256;

bool is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

std::vector<std::string_view> split_tokens(std::string_view line)
{
    std::vector<std::string_view> tokens;
    size_t i = 0;
    while (i < line.size()) {
        while (i < line.size() && is_space(line[i])) {
            i++;
        }
        size_t start = i;
        while (i < line.size() && !is_space(line[i])) {
            i++;
        }
        if (i > start) {
            tokens.push_back(line.substr(start, i - start));
        }
    }
    return tokens;
}

Command bad()
{
    Command c;
    c.kind = CommandKind::Bad;
    return c;
}

Command parse_cap(const std::vector<std::string_view>& t)
{
    Command c;
    c.kind = CommandKind::Cap;
    if (!parse_number(t[1], c.first) || !parse_number(t[2], c.second)) {
        return bad();
    }
    if (c.first < 1 || c.second < 1) {
        return bad();
    }
    return c;
}

Command parse_set(const std::vector<std::string_view>& t)
{
    Command c;
    c.kind = CommandKind::Set;
    if (t[1].size() > kMaxKeyLen || t[2].size() > kMaxValueLen) {
        return bad();
    }
    if (!parse_number(t[3], c.first)) {
        return bad();
    }
    c.key = std::string(t[1]);
    c.value = std::string(t[2]);
    return c;
}

Command parse_keyed(CommandKind kind, const std::vector<std::string_view>& t)
{
    Command c;
    c.kind = kind;
    if (t[1].size() > kMaxKeyLen) {
        return bad();
    }
    c.key = std::string(t[1]);
    if (kind == CommandKind::Touch && !parse_number(t[2], c.first)) {
        return bad();
    }
    return c;
}
}

bool parse_number(std::string_view text, int64_t& out)
{
    if (text.empty() || text.size() > kMaxDigits) {
        return false;
    }
    int64_t value = 0;
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        value = value * 10 + (ch - '0');
    }
    if (value > kMaxNumber) {
        return false;
    }
    out = value;
    return true;
}

Command parse_line(std::string_view line)
{
    std::vector<std::string_view> t = split_tokens(line);
    if (t.empty()) {
        return Command();
    }
    std::string_view name = t[0];
    size_t argc = t.size() - 1;
    if (name == "cap" && argc == 2) {
        return parse_cap(t);
    }
    if (name == "tick" && argc == 1) {
        Command c;
        c.kind = CommandKind::Tick;
        return parse_number(t[1], c.first) ? c : bad();
    }
    if (name == "set" && argc == 3) {
        return parse_set(t);
    }
    if (name == "get" && argc == 1) {
        return parse_keyed(CommandKind::Get, t);
    }
    if (name == "touch" && argc == 2) {
        return parse_keyed(CommandKind::Touch, t);
    }
    if (name == "del" && argc == 1) {
        return parse_keyed(CommandKind::Del, t);
    }
    if (name == "stats" && argc == 0) {
        Command c;
        c.kind = CommandKind::Stats;
        return c;
    }
    if (name == "dump" && argc == 0) {
        Command c;
        c.kind = CommandKind::Dump;
        return c;
    }
    return bad();
}
