#ifndef HEAP_H
#define HEAP_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    int64_t deadline;
    uint64_t seq;
    char *key;
} HeapItem;

typedef struct {
    HeapItem *items;
    size_t len;
    size_t cap;
    uint64_t next_seq;
} Heap;

void heap_init(Heap *h);
void heap_free(Heap *h);
void heap_push(Heap *h, int64_t deadline, const char *key);
const HeapItem *heap_peek(const Heap *h);
HeapItem heap_pop(Heap *h);
size_t heap_len(const Heap *h);
int64_t heap_min_deadline(const Heap *h);
int heap_check(const Heap *h);

#endif
