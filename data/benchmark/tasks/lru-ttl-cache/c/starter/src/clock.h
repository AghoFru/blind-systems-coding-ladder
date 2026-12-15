#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

typedef struct {
    int64_t now;
} Clock;

void clock_init(Clock *c);
void clock_advance(Clock *c, int64_t delta);
int64_t clock_deadline(const Clock *c, int64_t ttl);
int clock_is_expired(const Clock *c, int64_t deadline);
int clock_check(const Clock *c);
int64_t clock_remaining(const Clock *c, int64_t deadline);

#endif
