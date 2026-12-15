#ifndef CACHE_H
#define CACHE_H

#include <stddef.h>
#include <stdint.h>

#include "clock.h"
#include "heap.h"
#include "list.h"
#include "map.h"
#include "stats.h"

#define DEFAULT_CAP_ENTRIES 8
#define DEFAULT_CAP_BYTES 256

typedef struct {
    List list;
    Map map;
    Heap heap;
    Clock clock;
    Stats stats;
    size_t cap_entries;
    int64_t cap_bytes;
    int64_t used_bytes;
} Cache;

typedef enum {
    SET_OK,
    SET_TOO_LARGE
} SetResult;

void cache_init(Cache *c);
void cache_free(Cache *c);
SetResult cache_set(Cache *c, const char *key, const char *value, int64_t ttl);
const char *cache_get(Cache *c, const char *key);
int cache_touch(Cache *c, const char *key, int64_t ttl);
int cache_del(Cache *c, const char *key);
void cache_set_capacity(Cache *c, size_t entries, int64_t bytes);
void cache_tick(Cache *c, int64_t delta);
void cache_expire_entry(Cache *c, Entry *e);
int cache_audit(const Cache *c);

#endif
