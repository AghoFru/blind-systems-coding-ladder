#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

class Stats {
public:
    Stats();
    void record_hit();
    void record_miss();
    void record_eviction();
    void record_expiration();
    uint64_t hits() const;
    uint64_t misses() const;
    uint64_t evictions() const;
    uint64_t expirations() const;
    uint64_t lookups() const;
    std::string format(size_t entries, size_t bytes) const;

private:
    uint64_t hits_;
    uint64_t misses_;
    uint64_t evictions_;
    uint64_t expirations_;
};
