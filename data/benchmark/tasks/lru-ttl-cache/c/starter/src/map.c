#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUCKETS 8

uint64_t map_hash(const char *key) {
    uint64_t h = 1469598103934665603ULL;
    for (const unsigned char *p = (const unsigned char *)key; *p != '\0'; p++) {
        h ^= *p;
        h *= 1099511628211ULL;
    }
    return h;
}

static Entry **alloc_buckets(size_t n) {
    Entry **b = calloc(n, sizeof(Entry *));
    if (b == NULL) {
        fprintf(stderr, "out of memory\n");
        exit(1);
    }
    return b;
}

void map_init(Map *m) {
    m->nbuckets = INITIAL_BUCKETS;
    m->buckets = alloc_buckets(m->nbuckets);
    m->len = 0;
}

void map_free_table(Map *m) {
    free(m->buckets);
    m->buckets = NULL;
    m->nbuckets = 0;
    m->len = 0;
}

static size_t bucket_index(const Map *m, const char *key) {
    return (size_t)(map_hash(key) & (uint64_t)(m->nbuckets - 1));
}

Entry *map_get(const Map *m, const char *key) {
    for (Entry *e = m->buckets[bucket_index(m, key)]; e != NULL; e = e->chain) {
        if (strcmp(e->key, key) == 0) {
            return e;
        }
    }
    return NULL;
}

static void grow(Map *m) {
    size_t new_n = m->nbuckets * 2;
    Entry **fresh = alloc_buckets(new_n);
    for (size_t i = 0; i < m->nbuckets; i++) {
        Entry *e = m->buckets[i];
        while (e != NULL) {
            Entry *next = e->chain;
            size_t idx = (size_t)(map_hash(e->key) & (uint64_t)(new_n - 1));
            e->chain = fresh[idx];
            fresh[idx] = e;
            e = next;
        }
    }
    free(m->buckets);
    m->buckets = fresh;
    m->nbuckets = new_n;
}

/* The caller guarantees the key is not present yet. */
void map_insert(Map *m, Entry *e) {
    if ((m->len + 1) * 4 > m->nbuckets * 3) {
        grow(m);
    }
    size_t idx = bucket_index(m, e->key);
    e->chain = m->buckets[idx];
    m->buckets[idx] = e;
    m->len++;
}

Entry *map_remove(Map *m, const char *key) {
    size_t idx = bucket_index(m, key);
    Entry **link = &m->buckets[idx];
    while (*link != NULL) {
        Entry *e = *link;
        if (strcmp(e->key, key) == 0) {
            *link = e->chain;
            e->chain = NULL;
            m->len--;
            return e;
        }
        link = &e->chain;
    }
    return NULL;
}

size_t map_len(const Map *m) {
    return m->len;
}

int map_check(const Map *m) {
    size_t seen = 0;
    for (size_t i = 0; i < m->nbuckets; i++) {
        for (const Entry *e = m->buckets[i]; e != NULL; e = e->chain) {
            if (bucket_index(m, e->key) != i) {
                return 0;
            }
            seen++;
        }
    }
    return seen == m->len;
}
