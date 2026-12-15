#ifndef MAP_H
#define MAP_H

#include <stddef.h>
#include <stdint.h>

#include "list.h"

typedef struct {
    Entry **buckets;
    size_t nbuckets;
    size_t len;
} Map;

uint64_t map_hash(const char *key);
void map_init(Map *m);
void map_free_table(Map *m);
Entry *map_get(const Map *m, const char *key);
void map_insert(Map *m, Entry *e);
Entry *map_remove(Map *m, const char *key);
size_t map_len(const Map *m);
int map_check(const Map *m);

#endif
