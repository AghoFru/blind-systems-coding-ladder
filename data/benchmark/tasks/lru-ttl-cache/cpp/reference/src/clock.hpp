#pragma once
#include <cstdint>

// Logical clock. Time only moves when the `tick` command is processed.
class Clock {
public:
    Clock();
    int64_t now() const;
    void advance(int64_t delta);
    // A ttl of zero means "never expires" and maps to deadline zero.
    int64_t deadline_for(int64_t ttl) const;
    bool is_expired(int64_t deadline) const;
    int64_t remaining(int64_t deadline) const;
    bool is_sane() const;

private:
    int64_t now_;
};
