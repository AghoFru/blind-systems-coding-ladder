#include <cstdio>
#include <iostream>
#include <iterator>
#include <string>

#include "cache.hpp"
#include "dump.hpp"
#include "expiry.hpp"
#include "parser.hpp"

namespace {
std::string execute(Cache& cache, const Command& cmd)
{
    std::string value;
    switch (cmd.kind) {
    case CommandKind::Blank:
        return "";
    case CommandKind::Bad:
        return "ERR bad command\n";
    case CommandKind::Cap:
        cache.set_capacity(static_cast<size_t>(cmd.first), static_cast<size_t>(cmd.second));
        return "OK\n";
    case CommandKind::Tick:
        cache.tick(cmd.first);
        return "OK\n";
    case CommandKind::Set:
        if (cache.set(cmd.key, cmd.value, cmd.first) == SetResult::TooLarge) {
            return "ERR too large\n";
        }
        return "OK\n";
    case CommandKind::Get:
        if (cache.get(cmd.key, value)) {
            return "VALUE " + value + "\n";
        }
        return "MISS\n";
    case CommandKind::Touch:
        return cache.touch(cmd.key, cmd.first) ? "OK\n" : "NOTFOUND\n";
    case CommandKind::Del:
        return cache.del(cmd.key) ? "OK\n" : "NOTFOUND\n";
    case CommandKind::Stats:
        reap(cache);
        return cache.stats().format(cache.entry_count(), cache.used_bytes()) + "\n";
    case CommandKind::Dump:
        reap(cache);
        return format_dump(cache);
    }
    return "";
}
}

int main()
{
    std::ios::sync_with_stdio(false);
    std::string input((std::istreambuf_iterator<char>(std::cin)),
                      std::istreambuf_iterator<char>());
    Cache cache;
    std::string output;
    size_t pos = 0;
    while (pos < input.size()) {
        size_t end = input.find('\n', pos);
        if (end == std::string::npos) {
            end = input.size();
        }
        output += execute(cache, parse_line(std::string_view(input).substr(pos, end - pos)));
        pos = end + 1;
    }
    std::fwrite(output.data(), 1, output.size(), stdout);
    if (!cache.audit()) {
        std::fputs("ERR invariant\n", stderr);
    }
    return 0;
}
