#include "clock.h"

void clock_init(Clock *c) {
    c->now = 0;
}

void clock_advance(Clock *c, int64_t delta) {
    if (delta > 0) {
        c->now += delta;
    }
}

/* A ttl of zero means the entry never expires, stored as deadline zero. */
int64_t clock_deadline(const Clock *c, int64_t ttl) {
    if (ttl <= 0) {
        return 0;
    }
    return c->now + ttl;
}

int clock_is_expired(const Clock *c, int64_t deadline) {
    if (deadline == 0) {
        return 0;
    }
    return deadline <= c->now;
}

int64_t clock_remaining(const Clock *c, int64_t deadline) {
    if (deadline == 0) {
        return -1;
    }
    return deadline - c->now;
}

int clock_check(const Clock *c) {
    return c->now >= 0;
}
