#include "clock.hpp"

Clock::Clock() : now_(0)
{
}

int64_t Clock::now() const
{
    return now_;
}

void Clock::advance(int64_t delta)
{
    if (delta > 0) {
        now_ += delta;
    }
}

int64_t Clock::deadline_for(int64_t ttl) const
{
    if (ttl <= 0) {
        return 0;
    }
    return now_ + ttl;
}

bool Clock::is_expired(int64_t deadline) const
{
    if (deadline == 0) {
        return false;
    }
    return deadline <= now_;
}

bool Clock::is_sane() const
{
    return now_ >= 0;
}

int64_t Clock::remaining(int64_t deadline) const
{
    if (deadline == 0) {
        return -1;
    }
    return deadline - now_;
}
