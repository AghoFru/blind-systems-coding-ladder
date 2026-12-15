#include "expiry.h"

#include <stdlib.h>

/* Remove every entry whose scheduled deadline has passed. */
void expiry_reap(Cache *c) {
    for (;;) {
        const HeapItem *top = heap_peek(&c->heap);
        if (top == NULL || !clock_is_expired(&c->clock, top->deadline)) {
            return;
        }
        HeapItem item = heap_pop(&c->heap);
        Entry *e = map_get(&c->map, item.key);
        if (e != NULL && e->deadline == item.deadline) {
            cache_expire_entry(c, e);
        }
        free(item.key);
    }
}
