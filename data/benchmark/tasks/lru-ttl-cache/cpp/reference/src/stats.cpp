#include "stats.hpp"

Stats::Stats() : hits_(0), misses_(0), evictions_(0), expirations_(0)
{
}

void Stats::record_hit()
{
    hits_++;
}

void Stats::record_miss()
{
    misses_++;
}

void Stats::record_eviction()
{
    evictions_++;
}

void Stats::record_expiration()
{
    expirations_++;
}

uint64_t Stats::hits() const
{
    return hits_;
}

uint64_t Stats::misses() const
{
    return misses_;
}

uint64_t Stats::evictions() const
{
    return evictions_;
}

uint64_t Stats::expirations() const
{
    return expirations_;
}

uint64_t Stats::lookups() const
{
    return hits_ + misses_;
}

std::string Stats::format(size_t entries, size_t bytes) const
{
    std::string out;
    out += "hits=" + std::to_string(hits_);
    out += " misses=" + std::to_string(misses_);
    out += " evictions=" + std::to_string(evictions_);
    out += " expirations=" + std::to_string(expirations_);
    out += " entries=" + std::to_string(entries);
    out += " bytes=" + std::to_string(bytes);
    return out;
}
