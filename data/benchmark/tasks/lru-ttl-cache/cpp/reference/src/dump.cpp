#include "dump.hpp"

std::string format_dump(const Cache& cache)
{
    if (cache.entry_count() == 0) {
        return "(empty)\n";
    }
    std::string out;
    for (const Entry* e = cache.list().head(); e != nullptr; e = e->next) {
        out += e->key;
        out += '=';
        out += e->value;
        out += " ttl=";
        if (e->deadline == 0) {
            out += '-';
        } else {
            out += std::to_string(cache.clock().remaining(e->deadline));
        }
        out += '\n';
    }
    return out;
}
