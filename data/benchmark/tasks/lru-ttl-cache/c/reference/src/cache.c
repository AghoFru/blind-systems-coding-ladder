#include "cache.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "expiry.h"
#include "parser.h"

static void *xmalloc(size_t n) {
    void *p = malloc(n);
    if (p == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    return p;
}

static char *dup_string(const char *s) {
    size_t n = strlen(s) + 1;
    char *copy = xmalloc(n);
    memcpy(copy, s, n);
    return copy;
}

static int64_t entry_size(const Entry *e) {
    return (int64_t)(strlen(e->key) + strlen(e->value));
}

static Entry *entry_new(const char *key, const char *value, int64_t deadline) {
    Entry *e = xmalloc(sizeof(Entry));
    e->key = dup_string(key);
    e->value = dup_string(value);
    e->deadline = deadline;
    e->prev = NULL;
    e->next = NULL;
    e->chain = NULL;
    return e;
}

static void entry_free(Entry *e) {
    free(e->key);
    free(e->value);
    free(e);
}

void cache_init(Cache *c) {
    list_init(&c->list);
    map_init(&c->map);
    heap_init(&c->heap);
    clock_init(&c->clock);
    stats_init(&c->stats);
    c->cap_entries = DEFAULT_CAP_ENTRIES;
    c->cap_bytes = DEFAULT_CAP_BYTES;
    c->used_bytes = 0;
}

void cache_free(Cache *c) {
    Entry *e = list_head(&c->list);
    while (e != NULL) {
        Entry *next = e->next;
        entry_free(e);
        e = next;
    }
    map_free_table(&c->map);
    heap_free(&c->heap);
    list_init(&c->list);
}

static void detach(Cache *c, Entry *e) {
    list_unlink(&c->list, e);
    map_remove(&c->map, e->key);
    c->used_bytes -= entry_size(e);
}

static void remove_entry(Cache *c, Entry *e) {
    detach(c, e);
    entry_free(e);
}

void cache_expire_entry(Cache *c, Entry *e) {
    remove_entry(c, e);
    stats_expiration(&c->stats);
}

static void evict_one(Cache *c) {
    Entry *victim = list_tail(&c->list);
    if (victim == NULL) {
        return;
    }
    remove_entry(c, victim);
    stats_eviction(&c->stats);
}

static void enforce_limits(Cache *c) {
    while (list_len(&c->list) > c->cap_entries || c->used_bytes > c->cap_bytes) {
        evict_one(c);
    }
}

/* Reads and writes check expiry on the key they touch, without a full sweep. */
static Entry *find_live(Cache *c, const char *key) {
    Entry *e = map_get(&c->map, key);
    if (e == NULL) {
        return NULL;
    }
    if (clock_is_expired(&c->clock, e->deadline)) {
        cache_expire_entry(c, e);
        return NULL;
    }
    return e;
}

SetResult cache_set(Cache *c, const char *key, const char *value, int64_t ttl) {
    int64_t size = (int64_t)(strlen(key) + strlen(value));
    if (size > c->cap_bytes) {
        return SET_TOO_LARGE;
    }
    expiry_reap(c);
    Entry *old = map_get(&c->map, key);
    if (old != NULL) {
        remove_entry(c, old);
    }
    int64_t deadline = clock_deadline(&c->clock, ttl);
    Entry *e = entry_new(key, value, deadline);
    map_insert(&c->map, e);
    list_push_front(&c->list, e);
    c->used_bytes += size;
    if (deadline != 0) {
        heap_push(&c->heap, deadline, key);
    }
    enforce_limits(c);
    return SET_OK;
}

const char *cache_get(Cache *c, const char *key) {
    Entry *e = find_live(c, key);
    if (e == NULL) {
        stats_miss(&c->stats);
        return NULL;
    }
    list_move_to_front(&c->list, e);
    stats_hit(&c->stats);
    return e->value;
}

int cache_touch(Cache *c, const char *key, int64_t ttl) {
    Entry *e = find_live(c, key);
    if (e == NULL) {
        return 0;
    }
    e->deadline = clock_deadline(&c->clock, ttl);
    if (e->deadline != 0) {
        heap_push(&c->heap, e->deadline, e->key);
    }
    list_move_to_front(&c->list, e);
    return 1;
}

int cache_del(Cache *c, const char *key) {
    Entry *e = find_live(c, key);
    if (e == NULL) {
        return 0;
    }
    remove_entry(c, e);
    return 1;
}

void cache_set_capacity(Cache *c, size_t entries, int64_t bytes) {
    expiry_reap(c);
    c->cap_entries = entries;
    c->cap_bytes = bytes;
    enforce_limits(c);
}

void cache_tick(Cache *c, int64_t delta) {
    clock_advance(&c->clock, delta);
}

static int audit_links(const Cache *c) {
    if (!list_check(&c->list) || !map_check(&c->map)) {
        return 0;
    }
    return list_len(&c->list) == map_len(&c->map);
}

static int audit_entries(const Cache *c) {
    int64_t total = 0;
    for (const Entry *e = list_head(&c->list); e != NULL; e = e->next) {
        if (map_get(&c->map, e->key) != e) {
            return 0;
        }
        if (e->deadline < 0 || !list_contains(&c->list, e)) {
            return 0;
        }
        if (strlen(e->key) == 0 || strlen(e->key) > MAX_KEY_LEN) {
            return 0;
        }
        total += entry_size(e);
    }
    return total == c->used_bytes;
}

static int audit_heap(const Cache *c) {
    if (!heap_check(&c->heap) || !clock_check(&c->clock) || !stats_check(&c->stats)) {
        return 0;
    }
    if (heap_len(&c->heap) > 0 && heap_min_deadline(&c->heap) <= 0) {
        return 0;
    }
    for (size_t i = 0; i < heap_len(&c->heap); i++) {
        const HeapItem *item = &c->heap.items[i];
        if (item->deadline <= 0 || item->key == NULL) {
            return 0;
        }
    }
    return 1;
}

static int audit_limits(const Cache *c) {
    if (list_len(&c->list) > c->cap_entries) {
        return 0;
    }
    return c->used_bytes <= c->cap_bytes;
}

int cache_audit(const Cache *c) {
    return audit_links(c) && audit_entries(c) && audit_heap(c) && audit_limits(c);
}
