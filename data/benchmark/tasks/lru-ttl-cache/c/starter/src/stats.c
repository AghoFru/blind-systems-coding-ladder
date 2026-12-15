#include "stats.h"

#include <inttypes.h>
#include <stdio.h>

void stats_init(Stats *s) {
    s->hits = 0;
    s->misses = 0;
    s->evictions = 0;
    s->expirations = 0;
}

void stats_hit(Stats *s) {
    s->hits++;
}

void stats_miss(Stats *s) {
    s->misses++;
}

void stats_eviction(Stats *s) {
    s->evictions++;
}

void stats_expiration(Stats *s) {
    s->expirations++;
}

int stats_format(const Stats *s, size_t entries, int64_t bytes, char *buf, size_t buf_len) {
    return snprintf(buf, buf_len,
                    "hits=%" PRIu64 " misses=%" PRIu64 " evictions=%" PRIu64
                    " expirations=%" PRIu64 " entries=%zu bytes=%" PRId64,
                    s->hits, s->misses, s->evictions, s->expirations, entries, bytes);
}

uint64_t stats_lookups(const Stats *s) {
    return s->hits + s->misses;
}

/* Counters only grow, so a sum smaller than a part means a wrapped counter. */
int stats_check(const Stats *s) {
    uint64_t lookups = stats_lookups(s);
    return lookups >= s->hits && lookups >= s->misses;
}
