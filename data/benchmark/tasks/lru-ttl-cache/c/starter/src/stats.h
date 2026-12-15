#ifndef STATS_H
#define STATS_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t hits;
    uint64_t misses;
    uint64_t evictions;
    uint64_t expirations;
} Stats;

void stats_init(Stats *s);
void stats_hit(Stats *s);
void stats_miss(Stats *s);
void stats_eviction(Stats *s);
void stats_expiration(Stats *s);
uint64_t stats_lookups(const Stats *s);
int stats_check(const Stats *s);
int stats_format(const Stats *s, size_t entries, int64_t bytes, char *buf, size_t buf_len);

#endif
